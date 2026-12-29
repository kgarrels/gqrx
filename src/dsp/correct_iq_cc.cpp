/* -*- c++ -*- */
/*
 * Gqrx SDR: Software defined radio receiver powered by GNU Radio and Qt
 *           https://gqrx.dk/
 *
 * Copyright 2012-2013 Alexandru Csete OZ9AEC.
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
#include <algorithm>
#include <cmath>
#include "dsp/correct_iq_cc.h"

/* The average moves so slowly that updating it per block is enough */
static const size_t DC_BLOCK = 64;

void dc_corr_cc::set_sample_rate(double sample_rate)
{
    d_alpha = 1.0 - std::exp(-(double)DC_BLOCK / (d_tau * sample_rate));
}

void dc_corr_cc::process(cf32 *buf, size_t n)
{
    float *p = reinterpret_cast<float *>(buf);

    for (size_t pos = 0; pos < n; pos += DC_BLOCK, p += 2 * DC_BLOCK)
    {
        size_t len = std::min(DC_BLOCK, n - pos);
        float sum_i = 0.0f, sum_q = 0.0f;

        for (size_t i = 0; i < len; i++)
        {
            sum_i += p[2 * i];
            sum_q += p[2 * i + 1];
        }

        std::complex<double> mean((double)sum_i / (double)len, (double)sum_q / (double)len);
        d_avg += d_alpha * (double)len / (double)DC_BLOCK * (mean - d_avg);

        float dc_i = (float)d_avg.real(), dc_q = (float)d_avg.imag();
        for (size_t i = 0; i < len; i++)
        {
            p[2 * i] -= dc_i;
            p[2 * i + 1] -= dc_q;
        }
    }
}

void iq_balance_cc::reset()
{
    d_valid = false;
}

void iq_balance_cc::process(cf32 *buf, size_t n)
{
    float *p = reinterpret_cast<float *>(buf);
    float t1 = 0.0f, t2 = 0.0f, t3 = 0.0f;

    if (n == 0)
        return;

    for (size_t i = 0; i < n; i++)
    {
        float re = p[2 * i], im = p[2 * i + 1];
        t1 -= std::copysign(1.0f, re) * im;
        t2 += std::fabs(re);
        t3 += std::fabs(im);
    }

    // average the estimates over about one second
    double a = d_valid ? std::min(1.0, (double)n / d_rate) : 1.0;
    d_theta1 += a * ((double)t1 / (double)n - d_theta1);
    d_theta2 += a * ((double)t2 / (double)n - d_theta2);
    d_theta3 += a * ((double)t3 / (double)n - d_theta3);
    d_valid = d_theta2 > 0.0;

    double g2 = d_theta3 * d_theta3 - d_theta1 * d_theta1;
    if (!d_valid || g2 <= 0.0)
        return;

    float c1 = (float)(d_theta1 / d_theta2);
    float c2 = (float)(std::sqrt(g2) / d_theta2);
    for (size_t i = 0; i < n; i++)
    {
        p[2 * i + 1] += c1 * p[2 * i];
        p[2 * i] *= c2;
    }
}

void iq_swap(cf32 *buf, size_t n)
{
    float *p = reinterpret_cast<float *>(buf);

    for (size_t i = 0; i < n; i++)
        std::swap(p[2 * i], p[2 * i + 1]);
}
