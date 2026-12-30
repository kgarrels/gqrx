/* Measure the CPU time used by the signal processing for one second of input */
#include <chrono>

#include "applications/gqrx/receiver.h"
#include "dsp/spectrum_average.h"
#include "receivers/nbrx.h"
#include "receivers/wfmrx.h"
#include "signals.h"

static void measure(const char *name, double rate, receiver_base_cf &rx)
{
    const double seconds = 3.0;
    std::mt19937 rng(1);
    std::normal_distribution<float> noise(0.0f, 0.1f);
    std::vector<cf32> block((size_t)(rate / 100));
    for (auto &s : block)
        s = cf32(noise(rng), noise(rng));

    int decim = std::max(1, (int)(rate / 1e6));
    downconverter_cc ddc(decim, 100e3, rate);
    rx.set_quad_rate((float)(rate / decim));
    rx_fft_c fft(8192, firdes::WIN_HANN);
    std::vector<cf32> quad;
    std::vector<float> left, right;

    auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < seconds * 100; i++)
    {
        fft.process(block.data(), block.size());
        ddc.process(block.data(), block.size(), quad);
        rx.process(quad.data(), quad.size(), left, right);
    }
    std::chrono::duration<double> used = std::chrono::steady_clock::now() - start;
    std::cout << name << " at " << rate / 1e6 << " Msps: "
              << 100.0 * used.count() / seconds << "% of one core" << std::endl;
}

/** The noise blanker in front of the FFT runs at the full input rate. */
static void measure_noise_blanker(int nbid, double rate)
{
    const double seconds = 3.0;
    std::mt19937 rng(1);
    std::normal_distribution<float> noise(0.0f, 0.1f);
    std::vector<cf32> block((size_t)(rate / 100)), buf;
    for (auto &s : block)
        s = cf32(noise(rng), noise(rng));
    rx_nb_cc nb(rate, 10.0f, 8.0f);
    nb.set_nb1_on(nbid == 1);
    nb.set_nb2_on(nbid == 2);

    auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < seconds * 100; i++)
    {
        buf.assign(block.begin(), block.end());
        nb.process(buf.data(), buf.size());
    }
    std::chrono::duration<double> used = std::chrono::steady_clock::now() - start;
    std::cout << "FFT noise blanker " << nbid << " at " << rate / 1e6 << " Msps: "
              << 100.0 * used.count() / seconds << "% of one core" << std::endl;
}

/** Averaging of the spectrum in the plotter. */
static void measure_average(size_t size)
{
    const int fps = 25, frames = 3 * fps;
    std::mt19937 rng(1);
    std::uniform_real_distribution<float> level(1e-12f, 1e-6f);
    std::vector<float> avg(size), in(size), tmp(size);
    for (size_t i = 0; i < size; i++)
    {
        avg[i] = level(rng);
        in[i] = level(rng);
    }

    auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < frames; i++)
        average_spectrum(avg.data(), in.data(), tmp.data(), 0.3f, size);
    std::chrono::duration<double> used = std::chrono::steady_clock::now() - start;
    std::cout << "Spectrum average, " << size << " bins at " << fps << " fps: "
              << 100.0 * used.count() * fps / frames << "% of one core" << std::endl;
}

int main()
{
    for (double rate : {2.4e6, 10e6, 20e6})
    {
        nbrx nfm(1e6f, 48000);
        measure("NFM", rate, nfm);

        nbrx cw(1e6f, 48000);
        cw.set_demod(nbrx::NBRX_DEMOD_SSB);
        cw.set_filter(-100, 100, 20);
        measure("CW, 200 Hz sharp", rate, cw);

        wfmrx wfm(1e6f, 48000);
        wfm.set_demod(wfmrx::WFMRX_DEMOD_STEREO);
        wfm.start_rds_decoder();
        measure("WFM stereo with RDS", rate, wfm);
    }

    for (double rate : {2.4e6, 10e6, 20e6})
        for (int nbid : {1, 2})
            measure_noise_blanker(nbid, rate);
    for (size_t size : {(size_t)65536, (size_t)1 << 20})
        measure_average(size);
    return 0;
}
