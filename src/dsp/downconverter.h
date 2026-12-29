/* -*- c++ -*- */
/*
 * Gqrx SDR: Software defined radio receiver powered by GNU Radio and Qt
 *           https://gqrx.dk/
 *
 * Copyright 2020 Clayton Smith VE3IRR.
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
#ifndef DOWNCONVERTER_H
#define DOWNCONVERTER_H

#include "dsp/core/fir_filter.h"

/*! \brief Shift a channel to zero frequency and decimate.
 *  \ingroup DSP
 *
 * When decimating, the frequency shift is folded into the filter taps so that
 * all work is done at the output rate.
 */
class downconverter_cc
{
public:
    downconverter_cc(unsigned int decim, double center_freq, double samp_rate);

    void set_decim_and_samp_rate(unsigned int decim, double samp_rate);
    void set_center_freq(double center_freq);
    void process(const cf32 *in, size_t n, std::vector<cf32> &out);

private:
    void update_taps();

    unsigned int d_decim;
    double d_center_freq;
    double d_samp_rate;
    cf32   d_phase;
    cf32   d_phase_inc;
    std::vector<float> d_proto_taps;
    fir_filter<cf32, cf32, cf32> d_filt;
};

#endif // DOWNCONVERTER_H
