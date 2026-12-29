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
#ifndef CORRECT_IQ_CC_H
#define CORRECT_IQ_CC_H

#include "dsp/core/firdes.h"

/*! \brief Remove the DC offset by subtracting a slow moving average.
 *  \ingroup DSP
 */
class dc_corr_cc
{
public:
    dc_corr_cc(double sample_rate, double tau) : d_tau(tau) { set_sample_rate(sample_rate); }

    void set_sample_rate(double sample_rate);
    void process(cf32 *buf, size_t n);

private:
    double d_tau;       /*!< Time constant in seconds. */
    double d_alpha;     /*!< 1-tap IIR coefficient for one block. */
    std::complex<double> d_avg;
};

/*! \brief Blind I/Q gain and phase correction (Moseley and Slump, 2006).
 *  \ingroup DSP
 */
class iq_balance_cc
{
public:
    void set_sample_rate(double sample_rate) { d_rate = sample_rate; }
    void reset();
    void process(cf32 *buf, size_t n);

private:
    double d_rate = 96000.0;
    double d_theta1 = 0.0, d_theta2 = 0.0, d_theta3 = 0.0;
    bool   d_valid = false;
};

/*! \brief Swap I and Q. */
void iq_swap(cf32 *buf, size_t n);

#endif /* CORRECT_IQ_CC_H */
