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
#include "dsp/sniffer_f.h"

static const size_t MIN_SAMPLES = 1000;

void sniffer_f::process(const float *in, size_t n)
{
    d_rr.process(in, n, d_tmp);

    std::lock_guard<std::mutex> lock(d_mutex);
    d_buffer.append(d_tmp.data(), d_tmp.size());
    if (d_buffer.size() > d_buffsize)
        d_buffer.consume(d_buffer.size() - d_buffsize);
}

void sniffer_f::get_samples(float *out, unsigned int &num)
{
    std::lock_guard<std::mutex> lock(d_mutex);

    num = d_buffer.size() < MIN_SAMPLES ? 0 : (unsigned int)d_buffer.size();
    std::copy(d_buffer.data(), d_buffer.data() + num, out);
    d_buffer.consume(num);
}
