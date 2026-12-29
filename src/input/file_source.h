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
#ifndef FILE_SOURCE_H
#define FILE_SOURCE_H

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <mutex>

#include "input/iq_source.h"

/** Plays raw files with 32 bit floating point I/Q samples.
 *
 * Arguments: file, rate, freq, repeat and throttle. Generates silence if there
 * is no file argument.
 */
class file_source : public iq_source
{
public:
    explicit file_source(const args &a);
    ~file_source();

    void   start();
    void   stop() {}
    size_t read(cf32 *out, size_t n);
    double get_sample_rate() const { return d_rate; }
    double get_center_freq() const { return d_freq; }
    bool   seek(long sample);

private:
    void throttle(size_t n);

    std::mutex d_mutex;     // protects d_file
    FILE  *d_file;
    double d_rate;
    double d_freq;
    bool   d_repeat;
    bool   d_throttle;

    std::chrono::steady_clock::time_point d_start;
    uint64_t d_count;       // samples since d_start
};

#endif // FILE_SOURCE_H
