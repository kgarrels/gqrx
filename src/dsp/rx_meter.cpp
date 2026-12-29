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
#include "dsp/rx_meter.h"

float rx_meter_c::get_level_db() const
{
    if (d_buffer.count() < d_buffer.size())
        return 0;

    float sum = 0;
    d_buffer.read_latest(d_buffer.size(), [&sum](const cf32 *data, size_t, size_t n) {
        const float *p = reinterpret_cast<const float *>(data);
        float part = 0;
        volk_32f_x2_dot_prod_32f(&part, p, p, 2 * n);
        sum += part;
    });
    return 10.f * log10f(sum / (float)d_buffer.size() + 1.0e-20f);
}

void rx_squelch_cc::process(cf32 *buf, size_t n)
{
    for (size_t i = 0; i < n; i++)
    {
        d_power += d_alpha * (std::norm(buf[i]) - d_power);
        if (d_power < d_threshold)
            buf[i] = cf32();
    }
}
