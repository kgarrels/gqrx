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
#ifndef DSP_CORE_RESAMPLER_H
#define DSP_CORE_RESAMPLER_H

#include <cmath>
#include <memory>
#include <vector>

#include "dsp/core/fir_filter.h"

/** Resampler for arbitrary rates.
 *
 * Uses a plain decimating FIR filter if the input rate is a multiple of the
 * output rate. Otherwise it uses a polyphase filter bank: PHASES versions of the
 * same low-pass filter, each delayed by a fraction of a sample. The two filters
 * nearest to the wanted output time are used, and their results interpolated.
 *
 * When decimating, the filter also removes everything that would alias.
 */
template <class T> class resampler
{
public:
    /** \param rate Output rate divided by input rate. */
    explicit resampler(double rate) { set_rate(rate); }

    void set_rate(double rate)
    {
        double bandwidth = std::min(rate, 1.0);
        double cutoff = 0.4 * bandwidth;
        double trans_width = 0.2 * bandwidth;

        d_step = 1.0 / rate;
        d_pos = 0.0;
        d_input = history_buffer<T>();
        d_decimator.reset();

        if (is_integer_decimation())
            d_decimator = std::make_unique<fir_filter<T, float, T>>(
                (int)std::round(d_step), firdes::low_pass(1.0, 1.0, cutoff, trans_width));
        else
            make_filter_bank(firdes::low_pass(PHASES, PHASES, cutoff, trans_width));
    }

    /** Change the rate slightly without interrupting the signal.
     *
     * Only has an effect if the initial rate is not an integer decimation.
     */
    void adjust_rate(double rate) { d_step = 1.0 / rate; }

    void process(const T *in, size_t n, std::vector<T> &out)
    {
        if (d_decimator)
        {
            d_decimator->process(in, n, out);
            return;
        }

        out.clear();
        d_input.append(in, n);
        while ((size_t)d_pos + d_len <= d_input.size())
        {
            out.push_back(interpolate(d_pos));
            d_pos += d_step;
        }

        size_t used = std::min((size_t)d_pos, d_input.size());
        d_input.consume(used);
        d_pos -= (double)used;
    }

private:
    static constexpr size_t PHASES = 32;

    bool is_integer_decimation() const
    {
        double decim = std::round(d_step);
        return decim >= 2.0 && std::abs(d_step / decim - 1.0) < 1e-9;
    }

    /** Distribute the taps of a filter for PHASES times the input rate. */
    void make_filter_bank(const std::vector<float> &taps)
    {
        // one extra filter, delayed by a full sample, simplifies interpolation
        d_len = (taps.size() + PHASES - 1) / PHASES + 1;
        d_bank.assign(PHASES + 1, std::vector<float>(d_len, 0.0f));
        for (size_t phase = 0; phase <= PHASES; phase++)
            for (size_t i = 0; i * PHASES + phase < taps.size(); i++)
                d_bank[phase][d_len - 1 - i] = taps[i * PHASES + phase];
        d_input.pad(d_len - 1);
    }

    /** Calculate the signal at a position between two samples. */
    T interpolate(double pos) const
    {
        size_t sample = (size_t)pos;
        double phase = (pos - (double)sample) * PHASES;
        size_t idx = (size_t)phase;
        float frac = (float)(phase - (double)idx);

        T a, b;
        dot_prod(&a, d_input.data() + sample, d_bank[idx].data(), d_len);
        dot_prod(&b, d_input.data() + sample, d_bank[idx + 1].data(), d_len);
        return a + (b - a) * frac;
    }

    double d_step = 1.0;    // input samples per output sample
    double d_pos = 0.0;     // position of the next output sample in d_input
    size_t d_len = 1;       // taps per filter in the bank
    std::vector<std::vector<float>> d_bank;     // time reversed taps
    history_buffer<T> d_input;
    std::unique_ptr<fir_filter<T, float, T>> d_decimator;
};

#endif // DSP_CORE_RESAMPLER_H
