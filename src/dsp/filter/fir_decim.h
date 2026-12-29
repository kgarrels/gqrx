/* -*- c++ -*- */
/*
 * Gqrx SDR: Software defined radio receiver powered by GNU Radio and Qt
 *           https://gqrx.dk/
 *
 * Copyright 2016 Alexandru Csete OZ9AEC.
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
#ifndef FIR_DECIM_H
#define FIR_DECIM_H

#include "dsp/core/fir_filter.h"

/*! \brief Input decimator using one or more optimized FIR stages.
 *  \ingroup DSP
 *
 * Throws std::range_error if the decimation is not a power of two up to 512.
 */
class fir_decim_cc
{
public:
    explicit fir_decim_cc(unsigned int decim);

    void process(const cf32 *in, size_t n, std::vector<cf32> &out);

private:
    std::vector<fir_filter<cf32, float, cf32>> d_stages;
    std::vector<cf32> d_tmp;
};

#endif // FIR_DECIM_H
