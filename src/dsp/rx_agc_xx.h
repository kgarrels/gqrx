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
#ifndef RX_AGC_XX_H
#define RX_AGC_XX_H

#include "dsp/agc_impl.h"

/*! \brief Experimental AGC block for analog voice modes (AM, SSB, CW).
 *  \ingroup DSP
 *
 * This block performs automatic gain control, see CAgc for the parameters.
 */
class rx_agc_cc
{
public:
    rx_agc_cc(double sample_rate, bool agc_on, int threshold, int manual_gain,
              int slope, int decay, bool use_hang);

    void set_agc_on(bool agc_on);
    void set_threshold(int threshold);      /*!< AGC knee, -160 to 0 dB. */
    void set_manual_gain(int gain);         /*!< Used if AGC is off, 0 to 100 dB. */
    void set_slope(int slope);              /*!< Output drop at the knee, 0 to 10 dB. */
    void set_decay(int decay);              /*!< Decay time, 20 to 5000 ms. */
    void set_use_hang(bool use_hang);

    void process(const std::complex<float> *in, size_t n, std::complex<float> *out)
    {
        d_agc.ProcessData((int)n, in, out);
    }

private:
    void update();

    CAgc    d_agc;
    double  d_sample_rate;
    bool    d_agc_on;
    int     d_threshold;
    int     d_manual_gain;
    int     d_slope;
    int     d_decay;
    bool    d_use_hang;
};

#endif /* RX_AGC_XX_H */
