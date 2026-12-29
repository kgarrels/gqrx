/* -*- c++ -*- */
/*
 * Gqrx SDR: Software defined radio receiver powered by GNU Radio and Qt
 *           https://gqrx.dk/
 *
 * Copyright 2011 Alexandru Csete OZ9AEC.
 * Copyright 2013 Vesa Solonen OH2JCP.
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
#ifndef RX_DEMOD_AM_H
#define RX_DEMOD_AM_H

#include "dsp/core/carrier_pll.h"
#include "dsp/core/iir_filter.h"

/*! \brief AM envelope demodulator.
 *  \ingroup DSP
 */
class rx_demod_am
{
public:
    explicit rx_demod_am(bool dcr);

    void set_dcr(bool dcr) { d_dcr_enabled = dcr; }
    void process(const cf32 *in, size_t n, std::vector<float> &out);

private:
    bool d_dcr_enabled;     /*!< DC removal */
    iir1 d_dcr;
};

/*! \brief Synchronous AM demodulator.
 *  \ingroup DSP
 */
class rx_demod_amsync
{
public:
    rx_demod_amsync(float quad_rate, bool dcr, float pll_bw);

    void set_dcr(bool dcr) { d_dcr_enabled = dcr; }
    void set_pll_bw(float pll_bw) { d_pll.set_bandwidth(pll_bw); }
    void process(const cf32 *in, size_t n, std::vector<float> &out);

private:
    bool d_dcr_enabled;     /*!< DC removal */
    iir1 d_dcr;
    carrier_pll d_pll;
};

#endif // RX_DEMOD_AM_H
