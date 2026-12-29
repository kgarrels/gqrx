/* Tests of the complete receiver, playing an I/Q file */
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <thread>

#include "applications/gqrx/receiver.h"
#include "signals.h"

static const double RATE = 2.4e6;
static const double OFFSET = 300000;    // where the station is

static void wait(int ms)
{
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

static size_t file_size(const std::string &name)
{
    FILE *f = fopen(name.c_str(), "rb");
    if (!f)
        return 0;
    fseek(f, 0, SEEK_END);
    size_t size = (size_t)ftell(f);
    fclose(f);
    return size;
}

/** Record audio for a second and measure the tone in it. */
static tone_result record(receiver &rx, const std::string &name)
{
    rx.start_audio_recording(name);
    wait(1000);
    rx.stop_audio_recording();
    std::vector<float> l, r;
    wav_reader(name, 48000).read(l, r, (file_size(name) - 44) / 4);
    return measure_tone(l, 1000, 48000, 0.1);
}

int main()
{
    std::string base = temp_name();
    std::string iq_name = base + " it's.raw", wav_name = base + ".wav", rec_name = base + ".rec";

    // NFM with exactly 200 periods so that the file can be repeated
    auto audio = generate<double>(0.2, RATE, [](double t) { return sine(1000, t); });
    auto iq = modulate_fm(audio, 2500, RATE, OFFSET);
    FILE *f = fopen(iq_name.c_str(), "wb");
    fwrite(iq.data(), sizeof(cf32), iq.size(), f);
    fclose(f);

    {
        receiver rx("", "null");
        rx.set_input_device("file=" + receiver::escape_filename(iq_name) + ",rate=2.4e6,freq=100e6");
        check("input rate", rx.get_input_rate(), RATE, RATE);
        check("frequency", rx.get_rf_freq(), 100e6, 100e6);
        rx.set_fm_deemph(0);
        rx.set_filter(-8000, 8000, receiver::FILTER_SHAPE_NORMAL);
        rx.set_filter_offset(OFFSET);
        rx.start();
        wait(300);

        std::cout << "Spectrum" << std::endl;
        std::vector<float> fft(rx.iq_fft_size());
        check("FFT is available", rx.get_iq_fft_data(fft.data()) == 0);
        size_t peak = (size_t)(std::max_element(fft.begin(), fft.end()) - fft.begin());
        double hz = ((double)peak / (double)fft.size() - 0.5) * RATE;
        check("frequency of the peak", hz, OFFSET - 4000, OFFSET + 4000);
        check("signal level", (double)rx.get_signal_pwr(), -6.3, -5.7);

        std::cout << "Audio" << std::endl;
        tone_result r = record(rx, wav_name);
        check("amplitude", r.amplitude, 0.24, 0.26);    // recorded with -6 dB
        check("SNR", r.snr, 40, 200);

        std::cout << "Input decimation while running" << std::endl;
        rx.set_input_decim(2);
        wait(200);
        r = record(rx, wav_name);
        check("amplitude", r.amplitude, 0.24, 0.26);
        check("SNR", r.snr, 40, 200);

        std::cout << "I/Q recording" << std::endl;
        check("start", rx.start_iq_recording(rec_name) == receiver::STATUS_OK);
        wait(500);
        check("stop", rx.stop_iq_recording() == receiver::STATUS_OK);
        check("recorded seconds", (double)(file_size(rec_name) / sizeof(cf32)) / 1.2e6, 0.4, 0.65);

        std::cout << "Changing all settings quickly" << std::endl;
        for (int i = 0; i < 200; i++)
        {
            rx.set_demod((receiver::rx_demod)(i % 9));
            rx.set_filter(-1000 - 50 * (i % 80), 1000 + 50 * (i % 80), receiver::FILTER_SHAPE_SHARP);
            rx.set_filter_offset(1000 * i);
            rx.set_iq_fft_size(1024 << (i % 5));
            rx.set_input_decim(1 << (i % 4));
            fft.resize(rx.iq_fft_size());
            rx.get_iq_fft_data(fft.data());
            rx.get_signal_pwr();
            if (i % 20 == 0)
            {
                rx.stop();
                rx.start();
            }
        }
        rx.set_input_decim(1);
        rx.set_demod(receiver::RX_DEMOD_NFM);
        rx.set_fm_deemph(0);
        rx.set_fm_maxdev(5000);
        rx.set_filter(-5000, 5000, receiver::FILTER_SHAPE_NORMAL);
        rx.set_filter_offset(OFFSET);
        wait(300);
        check("still works", record(rx, wav_name).amplitude, 0.24, 0.26);

        bool failed = false;
        try
        {
            rx.set_input_device("file=/does/not/exist,rate=1e6");
        }
        catch (std::runtime_error &)
        {
            failed = true;
        }
        check("missing file is reported", failed);
    }

    for (auto &name : {iq_name, wav_name, rec_name})
        std::remove(name.c_str());
    return failures ? 1 : 0;
}
