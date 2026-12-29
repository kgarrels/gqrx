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
#include <algorithm>
#include "dsp/rx_filter.h"

rx_filter::rx_filter(double sample_rate, double low, double high, double trans_width)
    : d_sample_rate(sample_rate),
      d_cw_offset(0)
{
    set_param(low, high, trans_width);
}

void rx_filter::set_param(double low, double high, double trans_width)
{
    d_trans_width = trans_width;
    d_low  = std::max(low, -0.95 * d_sample_rate / 2.0);
    d_high = std::min(high, 0.95 * d_sample_rate / 2.0);

    d_bpf.set_taps(firdes::complex_band_pass(1.0, d_sample_rate,
                                             d_low + d_cw_offset,
                                             d_high + d_cw_offset,
                                             d_trans_width));
}

void rx_filter::set_cw_offset(double offset)
{
    if (offset != d_cw_offset)
    {
        d_cw_offset = offset;
        set_param(d_low, d_high, d_trans_width);
    }
}
