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
#ifndef SAMPLE_QUEUE_H
#define SAMPLE_QUEUE_H

#include <algorithm>
#include <condition_variable>
#include <mutex>
#include <vector>

#include "dsp/core/firdes.h"

/** Circular buffer between the input thread and the DSP thread. */
class sample_queue
{
public:
    void open(size_t size)
    {
        std::lock_guard<std::mutex> lock(d_mutex);
        d_buf.resize(size);
        d_pos = d_count = 0;
        d_open = true;
    }

    /** Wake up both threads and make all calls return 0. */
    void close()
    {
        {
            std::lock_guard<std::mutex> lock(d_mutex);
            d_open = false;
        }
        d_cond.notify_all();
    }

    /** Add samples.
     *  \param wait Whether to wait for free space or to drop samples.
     *  \return The number of samples added.
     */
    size_t write(const cf32 *in, size_t n, bool wait)
    {
        size_t done = 0;
        std::unique_lock<std::mutex> lock(d_mutex);
        while (done < n)
        {
            if (wait)
                d_cond.wait(lock, [this] { return !d_open || d_count < d_buf.size(); });
            size_t len = std::min(n - done, d_buf.size() - d_count);
            if (!d_open || len == 0)
                break;
            size_t pos = (d_pos + d_count) % d_buf.size();
            size_t first = std::min(len, d_buf.size() - pos);
            std::copy(in + done, in + done + first, d_buf.begin() + pos);
            std::copy(in + done + first, in + done + len, d_buf.begin());
            d_count += len;
            done += len;
            d_cond.notify_all();
        }
        return done;
    }

    /** Wait for n samples. \return n, or 0 if the queue has been closed. */
    size_t read(cf32 *out, size_t n)
    {
        std::unique_lock<std::mutex> lock(d_mutex);
        d_cond.wait(lock, [this, n] { return !d_open || d_count >= n; });
        if (!d_open)
            return 0;
        size_t first = std::min(n, d_buf.size() - d_pos);
        std::copy(d_buf.begin() + d_pos, d_buf.begin() + d_pos + first, out);
        std::copy(d_buf.begin(), d_buf.begin() + (n - first), out + first);
        d_pos = (d_pos + n) % d_buf.size();
        d_count -= n;
        lock.unlock();
        d_cond.notify_all();
        return n;
    }

private:
    std::mutex d_mutex;
    std::condition_variable d_cond;
    std::vector<cf32> d_buf;
    size_t d_pos = 0;
    size_t d_count = 0;
    bool   d_open = false;
};

#endif // SAMPLE_QUEUE_H
