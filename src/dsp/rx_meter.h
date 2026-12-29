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
#ifndef RX_METER_H
#define RX_METER_H

#include <cmath>
#include "dsp/core/buffers.h"
#include "dsp/core/firdes.h"

/*! \brief Measure the average signal power over 100 ms.
 *  \ingroup DSP
 */
class rx_meter_c
{
public:
    explicit rx_meter_c(double quad_rate) : d_buffer((size_t)(quad_rate * 0.100)) {}

    void process(const cf32 *in, size_t n) { d_buffer.write(in, n); }

    /*! \brief Get the current signal level in dBFS. */
    float get_level_db() const;

private:
    latest_buffer<cf32> d_buffer;
};

/*! \brief Mute the signal while its average power is below a threshold.
 *  \ingroup DSP
 */
class rx_squelch_cc
{
public:
    rx_squelch_cc(double level_db, double alpha) : d_alpha((float)alpha) { set_threshold(level_db); }

    void set_threshold(double level_db) { d_threshold = (float)std::pow(10.0, level_db / 10.0); }
    void set_alpha(double alpha) { d_alpha = (float)alpha; }
    void process(cf32 *buf, size_t n);

private:
    float d_threshold;
    float d_alpha;
    float d_power = 0.0f;
};

#endif /* RX_METER_H */
