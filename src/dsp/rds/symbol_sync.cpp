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
#include <algorithm>
#include <cmath>

#include "dsp/rds/symbol_sync.h"

/* Loop gains. For each loop, the first one corrects the phase and the second one
 * the frequency. */
static const float CARRIER_ALPHA = 0.16f;
static const float CARRIER_BETA = 0.007f;
static const float TIMING_ALPHA = 0.04f;
static const float TIMING_BETA = 0.0004f;
static const float GAIN_RATE = 0.03f;

/* Limits */
static const float MAX_CARRIER_FREQ = 0.05f;    // radians per symbol
static const double MAX_PERIOD_ERROR = 0.1;     // samples
static const float MAX_GAIN = 1e6f;

static float limit(float x, float max)
{
    return std::min(std::max(x, -max), max);
}

void rds_symbol_sync::process(const cf32 *in, size_t n, std::vector<unsigned char> &bits)
{
    bits.clear();
    d_input.append(in, n);

    while ((size_t)d_pos + 1 < d_input.size())
    {
        cf32 sample = next_sample();

        if (d_at_symbol)
        {
            bool symbol = process_symbol(sample);
            bits.push_back(symbol != d_last_symbol);
            d_last_symbol = symbol;
        }
        else
        {
            d_transition = sample.real();
        }
        d_at_symbol = !d_at_symbol;
        d_pos += d_half_period;
    }

    size_t used = std::min((size_t)d_pos, d_input.size());
    d_input.consume(used);
    d_pos -= (double)used;
}

/** Interpolate the input at d_pos and correct its gain and carrier phase. */
cf32 rds_symbol_sync::next_sample() const
{
    size_t idx = (size_t)d_pos;
    float frac = (float)(d_pos - (double)idx);
    cf32 a = d_input.data()[idx];
    cf32 b = d_input.data()[idx + 1];

    return (a + (b - a) * frac) * std::polar(d_gain, -d_phase);
}

/** Decide the value of a symbol and use it to update all loops. */
bool rds_symbol_sync::process_symbol(cf32 symbol)
{
    bool value = symbol.real() > 0.0f;
    float decision = value ? 1.0f : -1.0f;
    float last_decision = d_last_symbol ? 1.0f : -1.0f;

    update_gain(std::abs(symbol));

    // without a phase error, the imaginary part is zero
    update_carrier(limit(decision * symbol.imag(), 1.0f));

    // if the symbol has changed, the signal should cross zero in between
    update_timing(limit((last_decision - decision) * d_transition, 1.0f));

    return value;
}

void rds_symbol_sync::update_gain(float magnitude)
{
    float error = 1.0f - std::min(magnitude, 2.0f);
    d_gain = std::min(d_gain * (1.0f + GAIN_RATE * error), MAX_GAIN);
}

void rds_symbol_sync::update_carrier(float error)
{
    d_freq = limit(d_freq + CARRIER_BETA * error, MAX_CARRIER_FREQ);
    d_phase = std::remainder(d_phase + d_freq + CARRIER_ALPHA * error, 2.0f * (float)M_PI);
}

void rds_symbol_sync::update_timing(float error)
{
    d_period += (double)(TIMING_BETA * error) * SAMPLES_PER_SYMBOL;
    d_period = std::min(std::max(d_period, SAMPLES_PER_SYMBOL - MAX_PERIOD_ERROR),
                        SAMPLES_PER_SYMBOL + MAX_PERIOD_ERROR);
    d_half_period = (d_period + (double)(TIMING_ALPHA * error) * SAMPLES_PER_SYMBOL) / 2.0;
}
