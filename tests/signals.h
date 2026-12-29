/* Helpers for tests: checking results, creating and measuring signals */
#ifndef SIGNALS_H
#define SIGNALS_H

#include <cmath>
#include <complex>
#include <filesystem>
#include <functional>
#include <iostream>
#include <random>
#include <string>
#include <vector>

#include "dsp/core/firdes.h"

static int failures = 0;

/** Print a value and check that it is between low and high. */
inline void check(const char *what, double value, double low, double high)
{
    bool ok = value >= low && value <= high;
    std::cout << (ok ? "  ok    " : "  FAIL  ") << what << ": " << value;
    if (!ok)
    {
        std::cout << "  (expected " << low << " to " << high << ")";
        failures++;
    }
    std::cout << std::endl;
}

inline void check(const char *what, bool ok)
{
    std::cout << (ok ? "  ok    " : "  FAIL  ") << what << std::endl;
    if (!ok)
        failures++;
}

/** Name for a temporary file; the program running the test deletes it. */
inline std::string temp_name()
{
    auto unique = std::to_string(std::random_device()());
    return (std::filesystem::temp_directory_path() / ("gqrx_test_" + unique)).string();
}

inline std::complex<double> to_complex(float x) { return (double)x; }
inline std::complex<double> to_complex(cf32 x) { return std::complex<double>(x); }

/** Result of measuring a sine wave. */
struct tone_result
{
    double amplitude;
    double snr;     // dB, everything except the tone and DC counts as noise
};

/** Measure a tone, ignoring the start of the signal where filters settle. */
template <class T>
tone_result measure_tone(const std::vector<T> &x, double freq, double rate, double skip = 0.3)
{
    size_t start = (size_t)((double)x.size() * skip);
    double n = (double)(x.size() - start);
    std::complex<double> dc, pos, neg;

    for (size_t i = start; i < x.size(); i++)
    {
        std::complex<double> s = to_complex(x[i]);
        std::complex<double> lo = std::polar(1.0, -2.0 * M_PI * freq * (double)i / rate);
        dc += s / n;
        pos += s * lo / n;
        neg += s * std::conj(lo) / n;
    }

    // a real tone has two components, a complex one has only the first
    bool real = std::is_same<T, float>::value;
    double noise = 0.0;
    for (size_t i = start; i < x.size(); i++)
    {
        std::complex<double> lo = std::polar(1.0, 2.0 * M_PI * freq * (double)i / rate);
        std::complex<double> fit = dc + pos * lo + (real ? neg * std::conj(lo) : 0.0);
        noise += std::norm(to_complex(x[i]) - fit) / n;
    }
    double amplitude = std::abs(pos) * (real ? 2.0 : 1.0);
    double power = real ? amplitude * amplitude / 2.0 : amplitude * amplitude;
    return {amplitude, 10.0 * std::log10(power / (noise + 1e-20))};
}

/** Create a signal from a function of time in seconds. */
template <class T>
std::vector<T> generate(double seconds, double rate, std::function<T(double)> f)
{
    std::vector<T> x((size_t)(seconds * rate));
    for (size_t i = 0; i < x.size(); i++)
        x[i] = f((double)i / rate);
    return x;
}

/** Frequency modulate a signal, optionally shifted from the center. */
inline std::vector<cf32> modulate_fm(const std::vector<double> &audio, double deviation,
                                     double rate, double offset = 0.0)
{
    std::vector<cf32> x(audio.size());
    double phase = 0.0;
    for (size_t i = 0; i < x.size(); i++)
    {
        phase = std::remainder(phase + 2.0 * M_PI * (offset + deviation * audio[i]) / rate, 2.0 * M_PI);
        x[i] = cf32(std::polar(0.5, phase));
    }
    return x;
}

inline double sine(double freq, double t)
{
    return std::sin(2.0 * M_PI * freq * t);
}

#endif // SIGNALS_H
