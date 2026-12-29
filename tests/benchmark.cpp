/* Measure the CPU time used by the signal processing for one second of input */
#include <chrono>

#include "applications/gqrx/receiver.h"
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
    return 0;
}
