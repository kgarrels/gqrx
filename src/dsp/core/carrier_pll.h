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
#ifndef DSP_CORE_CARRIER_PLL_H
#define DSP_CORE_CARRIER_PLL_H

#include <algorithm>
#include <cmath>

#include "dsp/core/firdes.h"

/** Second order carrier tracking PLL. Frequencies are in radians per sample. */
class carrier_pll
{
public:
    carrier_pll(float loop_bw, float min_freq, float max_freq)
        : d_min(min_freq), d_max(max_freq), d_freq((min_freq + max_freq) / 2)
    {
        set_bandwidth(loop_bw);
    }

    void set_bandwidth(float bw)
    {
        const float damping = std::sqrt(0.5f);
        float denom = 1.0f + 2.0f * damping * bw + bw * bw;
        d_alpha = 4.0f * damping * bw / denom;
        d_beta = 4.0f * bw * bw / denom;
    }

    float phase() const { return d_phase; }

    /** Update the loop with a new sample. */
    void advance(cf32 in)
    {
        float err = wrap(std::atan2(in.imag(), in.real()) - d_phase);
        d_freq = std::min(std::max(d_freq + d_beta * err, d_min), d_max);
        d_phase = wrap(d_phase + d_freq + d_alpha * err);
    }

private:
    static float wrap(float x)
    {
        const float pi = (float)M_PI;
        while (x > pi)
            x -= 2.0f * pi;
        while (x < -pi)
            x += 2.0f * pi;
        return x;
    }

    float d_min, d_max;
    float d_alpha = 0.0f, d_beta = 0.0f;
    float d_phase = 0.0f, d_freq;
};

#endif // DSP_CORE_CARRIER_PLL_H
