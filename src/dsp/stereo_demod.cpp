/* -*- c++ -*- */
/*
 * Gqrx SDR: Software defined radio receiver powered by GNU Radio and Qt
 *           https://gqrx.dk/
 *
 * Copyright 2012 Alexandru Csete OZ9AEC.
 * FM stereo implementation by Alex Grinkov a.grinkov(at)gmail.com.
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
#include "dsp/rx_demod_fm.h"
#include "dsp/stereo_demod.h"

stereo_demod::audio_filter::audio_filter(double quad_rate, double audio_rate,
                                         double cutoff, double gain)
{
    double decim = std::round(quad_rate / audio_rate);
    std::vector<float> taps = firdes::low_pass(gain, quad_rate, cutoff, 2e3);

    if (decim * audio_rate == quad_rate)
    {
        // the low-pass filter is good enough for decimating directly
        lpf = std::make_unique<fir_filter<float, float, float>>((int)decim, taps);
    }
    else
    {
        lpf = std::make_unique<fir_filter<float, float, float>>(1, taps);
        rr = std::make_unique<resampler<float>>(audio_rate / quad_rate);
    }
}

void stereo_demod::audio_filter::process(const float *in, size_t n, std::vector<float> &out)
{
    if (rr)
    {
        lpf->process(in, n, tmp);
        rr->process(tmp.data(), tmp.size(), out);
    }
    else
    {
        lpf->process(in, n, out);
    }
}

static std::vector<cf32> tone_taps(double rate, bool oirt)
{
    return oirt ? firdes::complex_band_pass(1.0, rate, 31200., 31300., 5000.)
                : firdes::complex_band_pass(1.0, rate, 18980., 19020., 5000.);
}

stereo_demod::stereo_demod(float quad_rate, float audio_rate, bool stereo, bool oirt)
    : d_stereo(stereo),
      d_oirt(oirt),
      d_sum((double)quad_rate, (double)audio_rate, oirt ? 15e3 : 17e3, 1.0),
      d_diff((double)quad_rate, (double)audio_rate, oirt ? 15e3 : 17e3, -2.1),
      d_tone(1, tone_taps((double)quad_rate, oirt)),
      d_pll(0.0002f, 2 * (float)M_PI * (oirt ? 31200 : 18980) / quad_rate,
            2 * (float)M_PI * (oirt ? 31300 : 19020) / quad_rate)
{
    set_fm_deemph(d_deemph_l, (double)audio_rate, 50.0e-6);
    set_fm_deemph(d_deemph_r, (double)audio_rate, 50.0e-6);
    d_delay.pad((tone_taps((double)quad_rate, oirt).size() - 1) / 2);
}

void stereo_demod::process(const float *in, size_t n, std::vector<float> &left,
                           std::vector<float> &right)
{
    if (!d_stereo)
    {
        d_sum.process(in, n, left);
        d_deemph_l.process(left.data(), left.size());
        right = left;
        return;
    }

    d_tone.process(in, n, d_pilot);
    d_delay.append(in, n);
    const float *delayed = d_delay.data();

    d_mixed.resize(n);
    for (size_t i = 0; i < n; i++)
    {
        // regenerate the suppressed subcarrier from the pilot tone
        float ph = d_pll.phase();
        d_mixed[i] = delayed[i] * std::sin(d_oirt ? ph : 2 * ph);
        d_pll.advance(d_pilot[i]);
    }

    d_sum.process(delayed, n, left);
    d_diff.process(d_mixed.data(), n, right);
    d_delay.consume(n);

    for (size_t i = 0; i < left.size(); i++)
    {
        float sum = left[i], diff = right[i];
        left[i] = sum + diff;
        right[i] = sum - diff;
    }
    d_deemph_l.process(left.data(), left.size());
    d_deemph_r.process(right.data(), right.size());
}
