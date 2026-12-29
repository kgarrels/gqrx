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
#ifndef RX_FILTER_H
#define RX_FILTER_H

#include "dsp/core/fft_filter.h"

#define RX_FILTER_MIN_WIDTH 100  /*! Minimum width of filter */

/*! \brief Complex band-pass filter with complex taps.
 *  \ingroup DSP
 */
class rx_filter
{
public:
    rx_filter(double sample_rate, double low, double high, double trans_width);

    void set_param(double low, double high, double trans_width);
    void set_cw_offset(double offset);
    void process(const cf32 *in, size_t n, std::vector<cf32> &out) { d_bpf.process(in, n, out); }

private:
    fft_filter d_bpf;

    double d_sample_rate;
    double d_low;
    double d_high;
    double d_trans_width;
    double d_cw_offset;
};

#endif // RX_FILTER_H
