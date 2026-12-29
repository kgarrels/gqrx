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
#ifndef IQ_RECORDER_H
#define IQ_RECORDER_H

#include <condition_variable>
#include <cstdio>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "dsp/core/firdes.h"

/*! \brief Write I/Q samples to a file.
 *
 * Uses its own thread so that a slow disk does not disturb the receiver.
 */
class iq_recorder
{
public:
    /*! Throws std::runtime_error if the file can not be created. */
    explicit iq_recorder(const std::string &filename);
    ~iq_recorder();

    void write(const cf32 *in, size_t n);

private:
    void run();

    FILE *d_file;
    std::mutex d_mutex;
    std::condition_variable d_cond;
    std::deque<std::vector<cf32>> d_queue;
    size_t d_queued;        /*!< Number of samples in d_queue. */
    bool   d_stop;
    bool   d_warned;
    std::thread d_thread;
};

#endif // IQ_RECORDER_H
