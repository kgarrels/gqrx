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
#include <volk/volk.h>

#include "dsp/core/fft_filter.h"
#include "dsp/core/fir_filter.h"

void fft_filter::set_taps(const std::vector<cf32> &taps)
{
    size_t old_ntaps = d_ntaps;

    d_ntaps = taps.size();
    d_reversed_taps.assign(taps.rbegin(), taps.rend());
    keep_history(old_ntaps);
    if (use_fft())
    {
        choose_fft_size();
        compute_response(taps);
    }
}

/** Adjust the amount of history so that the signal continues smoothly. */
void fft_filter::keep_history(size_t old_ntaps)
{
    if (d_ntaps > old_ntaps)
        d_input.pad(d_ntaps - old_ntaps);
    else
        d_input.consume(old_ntaps - d_ntaps);
}

void fft_filter::choose_fft_size()
{
    // a hop as long as the filter is a good balance of speed and latency
    size_t wanted_hop = std::min(std::max(d_ntaps, (size_t)256), MAX_HOP);
    size_t size = 512;
    while (size < d_ntaps - 1 + wanted_hop)
        size *= 2;

    d_hop = std::min(size - d_ntaps + 1, MAX_HOP);
    if (size != d_fft_size)
    {
        d_fft_size = size;
        d_forward = std::make_unique<fft_c2c>((int)size, true);
        d_inverse = std::make_unique<fft_c2c>((int)size, false);
    }
}

void fft_filter::compute_response(const std::vector<cf32> &taps)
{
    cf32 *in = d_forward->in();
    std::copy(taps.begin(), taps.end(), in);
    std::fill(in + taps.size(), in + d_fft_size, cf32());
    d_forward->execute();

    // include the scale factor missing in the inverse FFT
    d_response.assign(d_forward->out(), d_forward->out() + d_fft_size);
    for (auto &r : d_response)
        r /= (float)d_fft_size;
}

void fft_filter::process(const cf32 *in, size_t n, std::vector<cf32> &out)
{
    d_input.append(in, n);
    if (use_fft())
        process_fft(out);
    else
        process_direct(out);
}

void fft_filter::process_direct(std::vector<cf32> &out)
{
    out.resize(d_input.size() - (d_ntaps - 1));
    for (size_t i = 0; i < out.size(); i++)
        dot_prod(&out[i], d_input.data() + i, d_reversed_taps.data(), d_ntaps);
    d_input.consume(out.size());
}

void fft_filter::process_fft(std::vector<cf32> &out)
{
    size_t history = d_ntaps - 1;
    size_t block = history + d_hop;

    out.clear();
    while (d_input.size() >= block)
    {
        std::copy(d_input.data(), d_input.data() + block, d_forward->in());
        std::fill(d_forward->in() + block, d_forward->in() + d_fft_size, cf32());
        d_forward->execute();
        volk_32fc_x2_multiply_32fc(d_inverse->in(), d_forward->out(),
                                   d_response.data(), d_fft_size);
        d_inverse->execute();

        // the first samples are wrong because the convolution is circular
        out.insert(out.end(), d_inverse->out() + history, d_inverse->out() + block);
        d_input.consume(d_hop);
    }
}
