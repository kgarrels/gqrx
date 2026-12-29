/* -*- c++ -*- */
/*
 * Gqrx SDR: Software defined radio receiver
 *           https://gqrx.dk/
 *
 * Gqrx is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3, or (at your option)
 * any later version.
 *
 * Gqrx is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Gqrx; see the file COPYING.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street,
 * Boston, MA 02110-1301, USA.
 */
#include <cmath>
#include <initializer_list>
#include <stdexcept>
#include "dsp/core/firdes.h"

namespace firdes {

static std::vector<float> cos_window(int ntaps, std::initializer_list<double> coef)
{
    std::vector<float> w(ntaps, 1.0f);
    if (ntaps < 2)
        return w;

    for (int n = 0; n < ntaps; n++)
    {
        double sum = 0.0, sign = 1.0;
        int k = 0;
        for (double c : coef)
        {
            sum += sign * c * std::cos(2.0 * M_PI * k * n / (ntaps - 1));
            sign = -sign;
            k++;
        }
        w[n] = (float)sum;
    }
    return w;
}

/* Modified Bessel function of the first kind, order 0 */
static double bessel_i0(double x)
{
    double sum = 1.0, term = 1.0;
    for (int k = 1; term > 1e-12 * sum; k++)
    {
        term *= (x / (2.0 * k)) * (x / (2.0 * k));
        sum += term;
    }
    return sum;
}

std::vector<float> window(win_type type, int ntaps, double beta)
{
    switch (type)
    {
    case WIN_HANN:
        return cos_window(ntaps, {0.5, 0.5});
    case WIN_BLACKMAN:
        return cos_window(ntaps, {0.42, 0.5, 0.08});
    case WIN_RECTANGULAR:
        return std::vector<float>(ntaps, 1.0f);
    case WIN_BLACKMAN_HARRIS:
        return cos_window(ntaps, {0.35875, 0.48829, 0.14128, 0.01168});
    case WIN_FLATTOP:
        return cos_window(ntaps, {1.0 / 4.63867, 1.93 / 4.63867, 1.29 / 4.63867,
                                  0.388 / 4.63867, 0.028 / 4.63867});
    case WIN_KAISER:
    {
        std::vector<float> w(ntaps, 1.0f);
        for (int n = 0; n < ntaps && ntaps > 1; n++)
        {
            double t = 2.0 * n / (ntaps - 1) - 1.0;
            w[n] = (float)(bessel_i0(beta * std::sqrt(1.0 - t * t)) / bessel_i0(beta));
        }
        return w;
    }
    case WIN_BARTLETT:
    {
        std::vector<float> w(ntaps, 1.0f);
        for (int n = 0; n < ntaps && ntaps > 1; n++)
            w[n] = (float)(1.0 - std::abs(2.0 * n / (ntaps - 1) - 1.0));
        return w;
    }
    case WIN_HAMMING:
    default:
        return cos_window(ntaps, {0.54, 0.46});
    }
}

/* Stop band attenuation in dB, used to estimate the filter length */
static double attenuation(win_type type)
{
    switch (type)
    {
    case WIN_HANN:              return 44;
    case WIN_BLACKMAN:          return 74;
    case WIN_RECTANGULAR:       return 21;
    case WIN_KAISER:            return 6.76 / 0.1102 + 8.7;
    case WIN_BLACKMAN_HARRIS:   return 92;
    case WIN_BARTLETT:          return 27;
    case WIN_FLATTOP:           return 93;
    case WIN_HAMMING:
    default:                    return 53;
    }
}

std::vector<float> low_pass(double gain, double rate, double cutoff,
                            double trans_width, win_type win)
{
    if (rate <= 0.0 || cutoff <= 0.0 || cutoff > rate / 2.0 || trans_width <= 0.0)
        throw std::out_of_range("firdes: invalid filter parameters");

    int ntaps = (int)(attenuation(win) * rate / (22.0 * trans_width)) | 1;
    int mid = (ntaps - 1) / 2;
    std::vector<float> w = window(win, ntaps);
    std::vector<double> h(ntaps);
    double w0 = 2.0 * M_PI * cutoff / rate;
    double sum = 0.0;

    for (int i = 0; i < ntaps; i++)
    {
        int n = i - mid;
        h[i] = (n == 0 ? w0 / M_PI : std::sin(n * w0) / (n * M_PI)) * (double)w[i];
        sum += h[i];
    }

    std::vector<float> taps(ntaps);
    for (int i = 0; i < ntaps; i++)
        taps[i] = (float)(h[i] * gain / sum);
    return taps;
}

std::vector<cf32> complex_band_pass(double gain, double rate, double low,
                                    double high, double trans_width, win_type win)
{
    std::vector<float> lp = low_pass(gain, rate, (high - low) / 2.0, trans_width, win);
    std::vector<cf32> taps(lp.size());
    double w0 = M_PI * (high + low) / rate;
    int mid = ((int)lp.size() - 1) / 2;

    for (int i = 0; i < (int)lp.size(); i++)
    {
        double ph = w0 * (i - mid);
        taps[i] = cf32((float)((double)lp[i] * std::cos(ph)),
                       (float)((double)lp[i] * std::sin(ph)));
    }
    return taps;
}

std::vector<cf32> shift_taps(const std::vector<float> &taps, double frequency)
{
    std::vector<cf32> shifted(taps.size());

    for (size_t i = 0; i < taps.size(); i++)
        shifted[i] = taps[i] * cf32(std::polar(1.0, frequency * (double)i));
    return shifted;
}

std::vector<float> rrc_full_rolloff(double sps, int ntaps)
{
    std::vector<float> taps(ntaps);
    double sum = 0.0;

    for (int i = 0; i < ntaps; i++)
    {
        double t = (i - ntaps / 2) / sps;
        double den = 16.0 * t * t - 1.0;
        double v = std::abs(den) < 1e-6 ? -1.0
                                        : 4.0 * std::cos(2.0 * M_PI * t) / (den * M_PI);
        taps[i] = (float)v;
        sum += v;
    }
    for (auto &t : taps)
        t = (float)((double)t / sum);
    return taps;
}

} // namespace firdes
