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
#include "dsp/downconverter.h"

#define LPF_CUTOFF 120e3

downconverter_cc::downconverter_cc(unsigned int decim, double center_freq, double samp_rate)
    : d_center_freq(center_freq),
      d_phase(1.0f, 0.0f)
{
    set_decim_and_samp_rate(decim, samp_rate);
}

void downconverter_cc::set_decim_and_samp_rate(unsigned int decim, double samp_rate)
{
    d_samp_rate = samp_rate;
    d_decim = decim;
    d_filt = fir_filter<cf32, cf32, cf32>((int)decim);
    if (d_decim > 1)
        d_proto_taps = firdes::low_pass(1.0, d_samp_rate, LPF_CUTOFF,
                                        d_samp_rate / d_decim - 2 * LPF_CUTOFF,
                                        firdes::WIN_BLACKMAN_HARRIS);
    update_taps();
}

void downconverter_cc::set_center_freq(double center_freq)
{
    d_center_freq = center_freq;
    update_taps();
}

void downconverter_cc::update_taps()
{
    double w = 2.0 * M_PI * d_center_freq / d_samp_rate;

    d_phase_inc = cf32(std::polar(1.0, -w * d_decim));
    if (d_decim > 1)
        d_filt.set_taps(firdes::shift_taps(d_proto_taps, w));
}

void downconverter_cc::process(const cf32 *in, size_t n, std::vector<cf32> &out)
{
    if (d_decim > 1)
    {
        d_filt.process(in, n, out);
        in = out.data();
        n = out.size();
    }
    else
    {
        out.resize(n);
    }
    if (n > 0)
        volk_32fc_s32fc_x2_rotator2_32fc(out.data(), in, &d_phase_inc, &d_phase, n);
}
