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
#ifndef DSP_CORE_FFT_FILTER_H
#define DSP_CORE_FFT_FILTER_H

#include <memory>
#include <vector>

#include "dsp/core/buffers.h"
#include "dsp/core/fft.h"
#include "dsp/core/firdes.h"

/** Complex FIR filter using overlap-save fast convolution.
 *
 * The cost hardly depends on the number of taps, which matters for narrow
 * channel filters. Short filters are computed in the time domain.
 */
class fft_filter
{
public:
    void set_taps(const std::vector<cf32> &taps);
    void process(const cf32 *in, size_t n, std::vector<cf32> &out);

private:
    /** Longest filter computed in the time domain. */
    static constexpr size_t MAX_DIRECT_TAPS = 64;
    /** Most output samples per FFT; limits the added latency. */
    static constexpr size_t MAX_HOP = 4096;

    bool use_fft() const { return d_ntaps > MAX_DIRECT_TAPS; }
    void keep_history(size_t old_ntaps);
    void choose_fft_size();
    void compute_response(const std::vector<cf32> &taps);
    void process_direct(std::vector<cf32> &out);
    void process_fft(std::vector<cf32> &out);

    size_t d_ntaps = 1;
    std::vector<cf32> d_reversed_taps{cf32(1.0f, 0.0f)};

    size_t d_fft_size = 0;
    size_t d_hop = 0;                       // output samples per FFT
    std::vector<cf32> d_response;           // scaled FFT of the taps
    std::unique_ptr<fft_c2c> d_forward, d_inverse;

    // the last (d_ntaps - 1) samples, followed by samples not filtered yet
    history_buffer<cf32> d_input;
};

#endif // DSP_CORE_FFT_FILTER_H
