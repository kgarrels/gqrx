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
#include <iostream>
#include <stdexcept>

#include "interfaces/iq_recorder.h"

static const size_t MAX_QUEUED = 64 * 1024 * 1024;  // samples, 512 MB

iq_recorder::iq_recorder(const std::string &filename)
    : d_file(fopen(filename.c_str(), "wb")),
      d_queued(0),
      d_stop(false),
      d_warned(false)
{
    if (!d_file)
        throw std::runtime_error("can't create file");
    d_thread = std::thread(&iq_recorder::run, this);
}

iq_recorder::~iq_recorder()
{
    {
        std::lock_guard<std::mutex> lock(d_mutex);
        d_stop = true;
    }
    d_cond.notify_one();
    d_thread.join();
    fclose(d_file);
}

void iq_recorder::write(const cf32 *in, size_t n)
{
    {
        std::lock_guard<std::mutex> lock(d_mutex);
        if (d_queued + n > MAX_QUEUED)
        {
            if (!d_warned)
                std::cerr << "I/Q recorder: disk is too slow, losing samples" << std::endl;
            d_warned = true;
            return;
        }
        d_queue.emplace_back(in, in + n);
        d_queued += n;
    }
    d_cond.notify_one();
}

void iq_recorder::run()
{
    std::unique_lock<std::mutex> lock(d_mutex);

    while (true)
    {
        d_cond.wait(lock, [this] { return d_stop || !d_queue.empty(); });
        if (d_queue.empty())
            return;

        std::vector<cf32> buf = std::move(d_queue.front());
        d_queue.pop_front();
        lock.unlock();
        bool ok = fwrite(buf.data(), sizeof(cf32), buf.size(), d_file) == buf.size();
        lock.lock();
        d_queued -= buf.size();
        if (!ok && !d_warned)
        {
            std::cerr << "I/Q recorder: error writing to file" << std::endl;
            d_warned = true;
        }
    }
}
