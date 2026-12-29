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
#ifndef DSP_CORE_BUFFERS_H
#define DSP_CORE_BUFFERS_H

#include <algorithm>
#include <cstddef>
#include <vector>

/** Input samples kept between calls so that filters can see their history. */
template <class T> class history_buffer
{
public:
    void append(const T *in, size_t n)
    {
        if (d_len + n > d_buf.size())
            d_buf.resize(d_len + n);
        std::copy(in, in + n, d_buf.begin() + d_len);
        d_len += n;
    }

    /** Remove samples from the front. */
    void consume(size_t n)
    {
        n = std::min(n, d_len);
        std::copy(d_buf.begin() + n, d_buf.begin() + d_len, d_buf.begin());
        d_len -= n;
    }

    /** Insert zeros at the front. */
    void pad(size_t n)
    {
        d_buf.insert(d_buf.begin(), n, T());
        d_len += n;
    }

    const T *data() const { return d_buf.data(); }
    size_t size() const { return d_len; }

private:
    std::vector<T> d_buf;
    size_t d_len = 0;
};

/** Circular buffer that keeps the latest samples. Not thread safe. */
template <class T> class latest_buffer
{
public:
    explicit latest_buffer(size_t size) : d_buf(size) {}

    void resize(size_t size)
    {
        d_buf.assign(size, T());
        d_pos = d_count = 0;
    }

    void write(const T *in, size_t n)
    {
        size_t size = d_buf.size();
        if (n > size)
        {
            in += n - size;
            n = size;
        }
        size_t first = std::min(n, size - d_pos);
        std::copy(in, in + first, d_buf.begin() + d_pos);
        std::copy(in + first, in + n, d_buf.begin());
        d_pos = (d_pos + n) % size;
        d_count = std::min(d_count + n, size);
    }

    /** Call f(data, offset, count) on the latest n samples, in one or two parts. */
    template <class F> void read_latest(size_t n, F f) const
    {
        size_t size = d_buf.size();
        size_t start = (d_pos + size - n) % size;
        size_t first = std::min(n, size - start);
        f(&d_buf[start], (size_t)0, first);
        if (first < n)
            f(&d_buf[0], first, n - first);
    }

    size_t count() const { return d_count; }
    size_t size() const { return d_buf.size(); }
    void clear() { d_count = 0; }

private:
    std::vector<T> d_buf;
    size_t d_pos = 0;
    size_t d_count = 0;
};

#endif // DSP_CORE_BUFFERS_H
