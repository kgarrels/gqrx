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
#ifndef RX_DEMOD_FM_H
#define RX_DEMOD_FM_H

#include <vector>
#include "dsp/core/firdes.h"
#include "dsp/core/iir_filter.h"

/*! \brief Configure a filter for FM de-emphasis.
 *  \param tau Time constant in seconds, 0 to disable.
 */
void set_fm_deemph(iir1 &filter, double rate, double tau);

/*! \brief FM demodulator.
 *  \ingroup DSP
 *
 * The output is 1.0 at the maximum deviation.
 */
class rx_demod_fm
{
public:
    rx_demod_fm(float quad_rate, float max_dev, double tau);

    void set_max_dev(float max_dev);
    void set_tau(double tau);
    void process(const cf32 *in, size_t n, std::vector<float> &out);

private:
    float d_quad_rate;
    float d_gain;
    bool  d_use_deemph;
    iir1  d_deemph;
    cf32  d_last;
    std::vector<cf32> d_tmp;
};

#endif // RX_DEMOD_FM_H
