/* -*- c++ -*- */
/*
 * Gqrx SDR: Software defined radio receiver powered by GNU Radio and Qt
 *           https://gqrx.dk/
 *
 * Copyright 2011 Alexandru Csete OZ9AEC.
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
#include <volk/volk.h>
#include "dsp/rx_demod_fm.h"

void set_fm_deemph(iir1 &filter, double rate, double tau)
{
    if (tau <= 1.0e-9)
    {
        filter.set_coef(1.0, 0.0, 0.0);
        return;
    }

    // bilinear transformation of H(s) = w_ca / (s + w_ca)
    double k = std::tan(1.0 / (tau * 2.0 * rate));
    double b0 = k / (1.0 + k);
    filter.set_coef(b0, b0, (1.0 - k) / (1.0 + k));
}

rx_demod_fm::rx_demod_fm(float quad_rate, float max_dev, double tau)
    : d_quad_rate(quad_rate),
      d_gain(quad_rate / (2 * (float)M_PI * max_dev))
{
    set_tau(tau);
}

void rx_demod_fm::set_max_dev(float max_dev)
{
    if (max_dev >= 500.0f && max_dev <= d_quad_rate / 2.0f)
        d_gain = d_quad_rate / (2 * (float)M_PI * max_dev);
}

void rx_demod_fm::set_tau(double tau)
{
    d_use_deemph = tau > 1.0e-9;
    set_fm_deemph(d_deemph, (double)d_quad_rate, tau);
}

void rx_demod_fm::process(const cf32 *in, size_t n, std::vector<float> &out)
{
    out.resize(n);
    if (n == 0)
        return;

    d_tmp.resize(n);
    d_tmp[0] = in[0] * std::conj(d_last);
    if (n > 1)
        volk_32fc_x2_multiply_conjugate_32fc(&d_tmp[1], in + 1, in, n - 1);
    d_last = in[n - 1];

    volk_32fc_s32f_atan2_32f(out.data(), d_tmp.data(), 1.0f / d_gain, n);
    if (d_use_deemph)
        d_deemph.process(out.data(), n);
}
