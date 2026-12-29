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
#include "dsp/rx_agc_xx.h"

rx_agc_cc::rx_agc_cc(double sample_rate, bool agc_on, int threshold,
                     int manual_gain, int slope, int decay, bool use_hang)
    : d_sample_rate(sample_rate),
      d_agc_on(agc_on),
      d_threshold(threshold),
      d_manual_gain(manual_gain),
      d_slope(slope),
      d_decay(decay),
      d_use_hang(use_hang)
{
    update();
}

void rx_agc_cc::update()
{
    d_agc.SetParameters(d_agc_on, d_use_hang, d_threshold, d_manual_gain,
                        d_slope, d_decay, (float)d_sample_rate);
}

void rx_agc_cc::set_agc_on(bool agc_on)
{
    d_agc_on = agc_on;
    update();
}

void rx_agc_cc::set_threshold(int threshold)
{
    if (threshold >= -160 && threshold <= 0)
        d_threshold = threshold;
    update();
}

void rx_agc_cc::set_manual_gain(int gain)
{
    if (gain >= 0 && gain <= 100)
        d_manual_gain = gain;
    update();
}

void rx_agc_cc::set_slope(int slope)
{
    if (slope >= 0 && slope <= 10)
        d_slope = slope;
    update();
}

void rx_agc_cc::set_decay(int decay)
{
    if (decay >= 20 && decay <= 5000)
        d_decay = decay;
    update();
}

void rx_agc_cc::set_use_hang(bool use_hang)
{
    d_use_hang = use_hang;
    update();
}
