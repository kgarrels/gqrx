/* Tests of all demodulators using synthetic signals */
#include <map>

#include "receivers/nbrx.h"
#include "receivers/wfmrx.h"
#include "signals.h"

static const double RATE = 1.2e6;
static const double AUDIO_RATE = 48000;

struct audio
{
    std::vector<float> left, right;
};

static audio run(receiver_base_cf &rx, const std::vector<cf32> &in)
{
    audio out;
    std::vector<float> l, r;
    for (size_t pos = 0; pos < in.size(); pos += 12000)
    {
        rx.process(&in[pos], std::min((size_t)12000, in.size() - pos), l, r);
        out.left.insert(out.left.end(), l.begin(), l.end());
        out.right.insert(out.right.end(), r.begin(), r.end());
    }
    return out;
}

static void test_nfm()
{
    std::cout << "Narrow FM" << std::endl;
    nbrx rx(RATE, AUDIO_RATE);
    rx.set_demod(nbrx::NBRX_DEMOD_FM);
    rx.set_fm_deemph(0.0);
    rx.set_filter(-8000, 8000, 3200);
    auto audio_in = generate<double>(1.0, RATE, [](double t) { return sine(1000, t); });
    auto out = run(rx, modulate_fm(audio_in, 2500, RATE));
    tone_result r = measure_tone(out.left, 1000, AUDIO_RATE);
    check("amplitude", r.amplitude, 0.49, 0.51);
    check("SNR", r.snr, 45, 200);
    check("signal level", (double)rx.get_signal_level(), -6.2, -5.8);

    rx.set_sql_level(0);
    out = run(rx, modulate_fm(audio_in, 2500, RATE));
    check("muted by squelch", measure_tone(out.left, 1000, AUDIO_RATE).amplitude, 0, 1e-6);
}

static void test_am()
{
    auto signal = generate<cf32>(1.0, RATE, [](double t) {
        // carrier 50 Hz off frequency
        return cf32(std::polar(0.3 * (1.0 + 0.5 * sine(1000, t)), 2.0 * M_PI * 50 * t));
    });
    for (int mode : {nbrx::NBRX_DEMOD_AM, nbrx::NBRX_DEMOD_AMSYNC})
    {
        std::cout << (mode == nbrx::NBRX_DEMOD_AM ? "AM" : "AM sync") << std::endl;
        nbrx rx(RATE, AUDIO_RATE);
        rx.set_demod(mode);
        rx.set_amsync_pll_bw(0.01f);
        rx.set_agc_on(false);
        rx.set_agc_manual_gain(0);
        tone_result r = measure_tone(run(rx, signal).left, 1000, AUDIO_RATE);
        check("amplitude", r.amplitude, 0.145, 0.155);
        check("SNR", r.snr, 35, 200);
    }
}

static void test_ssb()
{
    std::cout << "SSB, upper side band" << std::endl;
    nbrx rx(RATE, AUDIO_RATE);
    rx.set_demod(nbrx::NBRX_DEMOD_SSB);
    rx.set_filter(100, 2800, 270);
    rx.set_agc_on(false);
    auto out = run(rx, generate<cf32>(1.0, RATE, [](double t) {
        return cf32(std::polar(0.5, 2.0 * M_PI * 1000 * t) + std::polar(0.5, -2.0 * M_PI * 1500 * t));
    }));
    tone_result r = measure_tone(out.left, 1000, AUDIO_RATE);
    check("amplitude", r.amplitude, 0.49, 0.51);
    check("SNR including the other side band", r.snr, 45, 200);

    std::cout << "SSB with AGC" << std::endl;
    rx.set_agc_on(true);
    out = run(rx, generate<cf32>(2.0, RATE, [](double t) {
        return cf32(std::polar(0.001, 2.0 * M_PI * 1000 * t));
    }));
    check("weak signal is amplified", measure_tone(out.left, 1000, AUDIO_RATE, 0.8).amplitude, 0.5, 0.8);

    std::cout << "CW with a very narrow filter" << std::endl;
    rx.set_agc_on(false);
    rx.set_filter(-50, 50, 10);
    rx.set_cw_offset(700);
    out = run(rx, generate<cf32>(3.0, RATE, [](double t) {
        return cf32(std::polar(0.5, 2.0 * M_PI * 700 * t) + std::polar(0.5, 2.0 * M_PI * 800 * t));
    }));
    r = measure_tone(out.left, 700, AUDIO_RATE, 0.5);
    check("amplitude", r.amplitude, 0.49, 0.51);
    check("SNR including a signal 100 Hz away", r.snr, 45, 200);
}

static void test_raw()
{
    std::cout << "Raw I/Q" << std::endl;
    nbrx rx(RATE, AUDIO_RATE);
    rx.set_demod(nbrx::NBRX_DEMOD_NONE);
    rx.set_agc_on(false);
    auto out = run(rx, generate<cf32>(0.5, RATE, [](double t) {
        return cf32(std::polar(0.5, 2.0 * M_PI * 1000 * t));
    }));
    std::vector<cf32> iq(out.left.size());
    for (size_t i = 0; i < iq.size(); i++)
        iq[i] = cf32(out.left[i], out.right[i]);
    tone_result r = measure_tone(iq, 1000, AUDIO_RATE);
    check("amplitude", r.amplitude, 0.49, 0.51);
    check("SNR", r.snr, 45, 200);
}

/** The signal modulating an FM station: 1 kHz left, 2.5 kHz right. */
static double stereo_multiplex(double t)
{
    double l = 0.4 * sine(1000, t), r = 0.4 * sine(2500, t);
    return (l + r) / 2 + (l - r) / 2 * sine(38000, t) + 0.09 * sine(19000, t);
}

static void test_wfm()
{
    auto signal = modulate_fm(generate<double>(3.0, RATE, stereo_multiplex), 75000, RATE);

    std::cout << "Wide FM, mono" << std::endl;
    wfmrx rx(RATE, AUDIO_RATE);
    audio out = run(rx, signal);
    // the 50 us de-emphasis reduces 1 kHz by 0.41 dB
    check("amplitude", measure_tone(out.left, 1000, AUDIO_RATE).amplitude, 0.185, 0.196);
    check("both channels are the same", out.left == out.right);

    std::cout << "Wide FM, stereo" << std::endl;
    rx.set_demod(wfmrx::WFMRX_DEMOD_STEREO);
    out = run(rx, signal);
    double left = measure_tone(out.left, 1000, AUDIO_RATE, 0.6).amplitude;
    double leak = measure_tone(out.right, 1000, AUDIO_RATE, 0.6).amplitude;
    check("left amplitude", left, 0.36, 0.42);
    check("separation of left in dB", 20 * std::log10(left / leak), 25, 200);
    double right = measure_tone(out.right, 2500, AUDIO_RATE, 0.6).amplitude;
    leak = measure_tone(out.left, 2500, AUDIO_RATE, 0.6).amplitude;
    check("separation of right in dB", 20 * std::log10(right / leak), 25, 200);
}

/** Encodes RDS groups, following the standard and not using the decoder. */
class rds_encoder
{
public:
    explicit rds_encoder(const std::string &station)
    {
        for (unsigned int segment = 0; segment < 4; segment++)
        {
            add_block(0xD3C2, 0x0FC);                   // PI
            add_block((10 << 5) | segment, 0x198);      // group 0A, PTY 10
            add_block(0xE0CD, 0x168);
            add_block(((unsigned int)station[2 * segment] << 8) |
                      (unsigned int)station[2 * segment + 1], 0x1B4);
        }
        // differential coding; repeated twice the value ends where it started
        size_t len = d_bits.size();
        bool last = false;
        for (size_t i = 0; i < 2 * len; i++)
            d_symbols.push_back(last = last != d_bits[i % len]);
    }

    /** Manchester coded symbols with root raised cosine shape. */
    double operator()(double t) const
    {
        double pos = t * 2375.0;    // in halves of a symbol
        double sum = 0.0;
        for (long k = (long)(pos / 2) - 4; k <= (long)(pos / 2) + 4; k++)
        {
            if (k < 0)
                continue;
            double a = d_symbols[(size_t)k % d_symbols.size()] ? 1.0 : -1.0;
            sum += a * (pulse(pos - 2.0 * (double)k) - pulse(pos - 2.0 * (double)k - 1.0));
        }
        return sum;
    }

private:
    static double pulse(double t)
    {
        double den = 1.0 - 16.0 * t * t;
        return std::abs(den) < 1e-6 ? M_PI / 4 : std::cos(2.0 * M_PI * t) / den;
    }

    void add_block(unsigned int data, unsigned int offset)
    {
        // checkword: remainder of the division by x^10+x^8+x^7+x^5+x^4+x^3+1
        unsigned int rem = data << 10;
        for (int bit = 25; bit >= 10; bit--)
            if (rem & (1u << bit))
                rem ^= 0x5B9u << (bit - 10);
        unsigned int block = (data << 10) | (rem ^ offset);
        for (int bit = 25; bit >= 0; bit--)
            d_bits.push_back((block >> bit) & 1);
    }

    std::vector<bool> d_bits, d_symbols;
};

static void test_rds()
{
    std::cout << "RDS" << std::endl;
    rds_encoder rds("TEST FM1");
    std::mt19937 rng(1);
    std::normal_distribution<double> noise(0.0, 0.05);
    // transmitter is off by 30 ppm and the signal is a bit noisy
    auto mpx = generate<double>(4.0, RATE, [&](double t) {
        t *= 1.00003;
        return stereo_multiplex(t) + 0.04 * rds(t) * std::cos(2.0 * M_PI * 57000 * t + 1.0);
    });
    auto signal = modulate_fm(mpx, 75000, RATE);
    for (auto &s : signal)
        s += cf32((float)noise(rng), (float)noise(rng));

    wfmrx rx(RATE, AUDIO_RATE);
    rx.start_rds_decoder();
    run(rx, signal);

    std::map<int, std::string> messages;
    std::string text;
    int type = 0, count = 0;
    while (rx.get_rds_data(text, type), type >= 0)
    {
        messages[type] = text;
        count += type == 0;
    }
    std::cout << "  station: " << messages[1] << ", PI: " << messages[0] << std::endl;
    check("station name", messages[1] == "TEST FM1");
    check("PI code", messages[0] == "D3C2");
    // 11.4 groups per second are sent
    check("number of groups received", count, 35, 46);
}

int main()
{
    test_nfm();
    test_am();
    test_ssb();
    test_raw();
    test_wfm();
    test_rds();
    return failures ? 1 : 0;
}
