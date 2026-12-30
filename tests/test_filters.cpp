/* Tests of filters, resamplers and file formats */
#include <cstdio>
#include <stdexcept>

#include "dsp/core/fft_filter.h"
#include "dsp/core/resampler.h"
#include "dsp/correct_iq_cc.h"
#include "dsp/downconverter.h"
#include "dsp/filter/fir_decim.h"
#include "dsp/rx_noise_blanker_cc.h"
#include "dsp/spectrum_average.h"
#include "input/iq_source.h"
#include "interfaces/wav_file.h"
#include "signals.h"

/** Call process() with blocks of changing size and collect the output. */
template <class F, class IN, class OUT>
void process_blocks(F &filter, const std::vector<IN> &in, std::vector<OUT> &out)
{
    std::vector<OUT> part;
    size_t pos = 0, block = 1;
    while (pos < in.size())
    {
        size_t n = std::min(block, in.size() - pos);
        filter.process(&in[pos], n, part);
        out.insert(out.end(), part.begin(), part.end());
        pos += n;
        block = block * 7 % 4099 + 1;
    }
}

static std::vector<cf32> complex_tone(double freq, double rate, double seconds)
{
    return generate<cf32>(seconds, rate, [=](double t) {
        return cf32(std::polar(1.0, 2.0 * M_PI * freq * t));
    });
}

static void test_fft_filter()
{
    std::cout << "FFT filter compared to direct convolution" << std::endl;
    std::mt19937 rng(1);
    std::normal_distribution<float> noise;
    std::vector<cf32> in(30000);
    for (auto &x : in)
        x = cf32(noise(rng), noise(rng));

    for (double trans_width : {20000.0, 2000.0, 100.0})
    {
        auto taps = firdes::complex_band_pass(1.0, 96000, -3000, 5000, trans_width);
        fft_filter filter;
        filter.set_taps(taps);
        std::vector<cf32> out;
        process_blocks(filter, in, out);

        double error = 0.0;
        for (size_t i = 0; i < out.size(); i += 17)
        {
            std::complex<double> sum;
            for (size_t k = 0; k < taps.size() && k <= i; k++)
                sum += std::complex<double>(taps[k]) * std::complex<double>(in[i - k]);
            error = std::max(error, std::abs(sum - std::complex<double>(out[i])));
        }
        std::cout << "  " << taps.size() << " taps" << std::endl;
        check("largest error", error, 0.0, 1e-5);
        check("samples not delivered yet", (double)(in.size() - out.size()), 0, 4096);
    }
}

static void test_resampler()
{
    std::cout << "Resampler" << std::endl;
    for (double in_rate : {96000.0, 240000.0, 1200000.0, 1024000.0, 48000.0})
    {
        std::vector<cf32> out;
        resampler<cf32> rs(96000.0 / in_rate);
        process_blocks(rs, complex_tone(5000, in_rate, 0.2), out);
        tone_result r = measure_tone(out, 5000, 96000);
        std::cout << "  from " << in_rate << std::endl;
        check("amplitude", r.amplitude, 0.99, 1.01);
        check("SNR", r.snr, 55, 200);
        check("length", (double)out.size(), 0.2 * 96000 - 200, 0.2 * 96000 + 200);
    }

    std::vector<cf32> out;
    resampler<cf32> rs(96000.0 / 1024000.0);
    process_blocks(rs, complex_tone(100000, 1024000, 0.2), out);
    check("alias amplitude", measure_tone(out, 4000, 96000).amplitude, 0.0, 0.002);
}

static void test_downconverter()
{
    std::cout << "Downconverter" << std::endl;
    for (int decim : {1, 2, 10})
    {
        double rate = 1.2e6 * decim;
        downconverter_cc ddc(decim, 0.0, rate);
        ddc.set_center_freq(-300000);
        std::vector<cf32> out;
        process_blocks(ddc, complex_tone(-290000, rate, 0.05), out);
        tone_result r = measure_tone(out, 10000, 1.2e6);
        std::cout << "  decimation " << decim << std::endl;
        check("amplitude", r.amplitude, 0.99, 1.01);
        check("SNR", r.snr, 60, 200);
    }
}

static void test_input_decimator()
{
    std::cout << "Input decimator" << std::endl;
    for (int decim : {2, 4, 8, 16, 32, 64, 128, 256, 512})
    {
        fir_decim_cc filter(decim);
        std::vector<cf32> out;
        double seconds = 2000.0 / 96000;
        process_blocks(filter, complex_tone(12000, 96000.0 * decim, seconds), out);
        tone_result r = measure_tone(out, 12000, 96000);
        std::cout << "  decimation " << decim << std::endl;
        // the coefficients of these filters have up to 0.45 dB pass band ripple
        check("amplitude", r.amplitude, 0.94, 1.06);
        check("SNR", r.snr, 60, 200);
    }
    bool refused = false;
    try
    {
        fir_decim_cc filter(3);
    }
    catch (std::range_error &)
    {
        refused = true;
    }
    check("decimation 3 is refused", refused);
}

static void test_iq_correction()
{
    std::cout << "I/Q correction" << std::endl;
    // a frequency not related to the sample rate, so that all phases occur
    const double freq = 7013.7;
    // a tone with 1 dB gain error and 5 degrees phase error
    auto x = generate<cf32>(3.0, 96000, [=](double t) {
        double w = 2.0 * M_PI * freq * t;
        return cf32((float)(1.12 * std::cos(w)), (float)std::sin(w + 0.087));
    });
    check("image before", measure_tone(x, -freq, 96000).amplitude, 0.05, 0.2);
    iq_balance_cc balance;
    balance.set_sample_rate(96000);
    for (size_t i = 0; i + 960 <= x.size(); i += 960)
        balance.process(&x[i], 960);
    check("image after", measure_tone(x, -freq, 96000).amplitude, 0.0, 0.002);

    auto y = generate<cf32>(8.0, 96000, [=](double t) {
        return cf32(0.1f, -0.2f) + cf32(std::polar(0.5, 2.0 * M_PI * freq * t));
    });
    dc_corr_cc dc(96000, 1.0);
    for (size_t i = 0; i < y.size(); i += 1000)
        dc.process(&y[i], std::min((size_t)1000, y.size() - i));
    check("DC after", measure_tone(y, 0, 96000, 0.9).amplitude, 0.0, 0.001);
    check("signal after", measure_tone(y, freq, 96000, 0.9).amplitude, 0.499, 0.501);
}

static void test_noise_blanker()
{
    std::cout << "Noise blanker" << std::endl;
    auto x = complex_tone(500, 96000, 1.0);
    for (size_t i = 5000; i < x.size(); i += 1000)
        x[i] = cf32(100.0f, 0.0f);
    rx_nb_cc nb(96000, 10.0f, 8.0f);
    nb.process(x.data(), x.size());
    check("unchanged when off", std::abs(x[5000]), 100.0, 100.0);
    nb.set_nb2_on(true);
    nb.process(x.data(), x.size());
    float peak = 0.0f;
    for (auto &s : x)
        peak = std::max(peak, std::abs(s));
    check("highest pulse", (double)peak, 0.0, 1.1);
    check("signal after", measure_tone(x, 500, 96000).amplitude, 0.98, 1.01);

    x = complex_tone(500, 96000, 1.0);
    for (size_t i = 5000; i < x.size(); i += 1000)
        x[i] = cf32(100.0f, 0.0f);
    rx_nb_cc nb1(96000, 10.0f, 8.0f);
    nb1.set_nb1_on(true);
    // blocks of changing size must not disturb the delay line
    for (size_t pos = 0, block = 1; pos < x.size(); block = block * 7 % 4099 + 1)
    {
        size_t n = std::min(block, x.size() - pos);
        nb1.process(&x[pos], n);
        pos += n;
    }
    peak = 0.0f;
    for (auto &s : x)
        peak = std::max(peak, std::abs(s));
    check("highest pulse, NB1", (double)peak, 0.0, 1.1);
    check("signal after, NB1", measure_tone(x, 500, 96000).amplitude, 0.98, 1.01);
}

static void test_spectrum_average()
{
    std::cout << "Spectrum average compared to pow()" << std::endl;
    std::mt19937 rng(1);
    std::uniform_real_distribution<double> level(-200.0, 60.0);
    const size_t size = 4099;

    for (double a : {0.001, 0.3, 0.99})
    {
        std::vector<float> avg(size), in(size), tmp(size);
        std::vector<double> expected(size);
        for (size_t i = 0; i < size; i++)
        {
            avg[i] = (float)std::pow(10.0, level(rng) / 10.0);
            expected[i] = (double)avg[i];
        }
        for (int frame = 0; frame < 200; frame++)
        {
            for (size_t i = 0; i < size; i++)
            {
                in[i] = (float)std::pow(10.0, level(rng) / 10.0);
                expected[i] *= std::pow((double)in[i] / expected[i], (double)(float)a);
            }
            average_spectrum(avg.data(), in.data(), tmp.data(), (float)a, size);
        }
        double error = 0.0;
        for (size_t i = 0; i < size; i++)
            error = std::max(error, std::abs(10.0 * std::log10((double)avg[i] / expected[i])));
        check("largest error in dB", error, 0.0, 0.01);
    }
}

static void test_wav_file()
{
    std::cout << "WAV file" << std::endl;
    std::string name = temp_name() + ".wav";
    std::vector<float> l = {0.0f, 0.5f, -0.5f, 2.0f}, r = {1.0f, -1.0f, 0.25f, -2.0f};
    {
        wav_writer writer(name, 48000);
        writer.write(l.data(), r.data(), l.size(), 0.5f);
    }
    {
        wav_reader reader(name, 48000);
        std::vector<float> left, right;
        reader.read(left, right, 6);
        check("left", (double)left[1], 0.2499, 0.2501);
        check("right", (double)right[1], -0.5001, -0.4999);
        check("clipped", (double)left[3], 0.9999, 1.0001);
        check("silence after the end", (double)left[5], 0.0, 0.0);
    }
    bool refused = false;
    try
    {
        wav_reader reader(name, 44100);
    }
    catch (std::runtime_error &)
    {
        refused = true;
    }
    check("wrong rate is refused", refused);
    std::remove(name.c_str());
}

static void test_device_strings()
{
    std::cout << "Device strings" << std::endl;
    auto a = iq_source::parse_args("rtl=0,bias=1");
    check("simple", a.size() == 2 && a["rtl"] == "0" && a["bias"] == "1");
    a = iq_source::parse_args(R"(file='\'/tmp/it\\\'s a, b.raw\'',rate=96000)");
    check("quoted twice", a["file"] == "/tmp/it's a, b.raw" && a["rate"] == "96000");
    a = iq_source::parse_args("driver=rtlsdr, label=Generic RTL2832U :: 01, serial=01");
    check("written by SoapySDR", a["driver"] == "rtlsdr" && a["serial"] == "01" &&
                                 a["label"] == "Generic RTL2832U :: 01");
    a = iq_source::parse_args(R"('soapy=0,driver=x,name=\'a b\'')");
    check("completely quoted", a["driver"] == "x" && a["name"] == "a b");
}

int main()
{
    test_fft_filter();
    test_resampler();
    test_downconverter();
    test_input_decimator();
    test_iq_correction();
    test_noise_blanker();
    test_spectrum_average();
    test_wav_file();
    test_device_strings();
    return failures ? 1 : 0;
}
