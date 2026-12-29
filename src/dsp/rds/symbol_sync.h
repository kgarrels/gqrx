/* -*- c++ -*- */
/*
 * Gqrx SDR: Software defined radio receiver
 *           https://gqrx.dk/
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
#ifndef RDS_SYMBOL_SYNC_H
#define RDS_SYMBOL_SYNC_H

#include <vector>

#include "dsp/core/buffers.h"
#include "dsp/core/firdes.h"

/** Recovers RDS bits from a filtered baseband signal.
 *
 * The signal is BPSK with about 16 samples per symbol. It is evaluated twice per
 * symbol: in the middle of a symbol to get its value, and between two symbols
 * to check the timing.
 */
class rds_symbol_sync
{
public:
    static constexpr double SAMPLES_PER_SYMBOL = 16.0;

    /** Replaces bits by the new differentially decoded bits, one per byte. */
    void process(const cf32 *in, size_t n, std::vector<unsigned char> &bits);

private:
    cf32 next_sample() const;
    bool process_symbol(cf32 symbol);
    void update_gain(float magnitude);
    void update_carrier(float error);
    void update_timing(float error);

    history_buffer<cf32> d_input;
    double d_pos = 0.0;             // where to evaluate d_input next
    bool   d_at_symbol = false;     // whether d_pos is in the middle of a symbol

    float  d_gain = 1.0f;           // makes the average magnitude 1
    float  d_phase = 0.0f;          // carrier phase
    float  d_freq = 0.0f;           // carrier frequency, radians per symbol
    double d_period = SAMPLES_PER_SYMBOL;           // average symbol period
    double d_half_period = SAMPLES_PER_SYMBOL / 2;  // including phase correction

    float  d_transition = 0.0f;     // value between the last two symbols
    bool   d_last_symbol = false;
};

#endif // RDS_SYMBOL_SYNC_H
