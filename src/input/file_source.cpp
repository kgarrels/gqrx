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
#include <stdexcept>
#include <thread>

#include "input/file_source.h"

static double number(const iq_source::args &a, const char *key, double def)
{
    auto it = a.find(key);
    if (it == a.end() || it->second.empty())
        return def;
    try
    {
        return std::stod(it->second);
    }
    catch (std::exception &)
    {
        throw std::runtime_error("Invalid value for '" + std::string(key) + "'");
    }
}

static bool flag(const iq_source::args &a, const char *key, bool def)
{
    auto it = a.find(key);
    if (it == a.end() || it->second.empty())
        return def;
    return it->second == "true" || it->second == "yes" || it->second == "1";
}

file_source::file_source(const args &a)
    : d_file(nullptr),
      d_rate(number(a, "rate", 0.0)),
      d_freq(number(a, "freq", 0.0)),
      d_repeat(flag(a, "repeat", true)),
      d_throttle(flag(a, "throttle", true)),
      d_count(0)
{
    if (d_rate <= 0.0)
        throw std::runtime_error("Parameter 'rate' is missing in the I/Q file arguments");

    auto it = a.find("file");
    if (it != a.end())
    {
        d_file = fopen(it->second.c_str(), "rb");
        if (!d_file)
            throw std::runtime_error("Could not open I/Q file " + it->second);
    }
}

file_source::~file_source()
{
    if (d_file)
        fclose(d_file);
}

void file_source::start()
{
    d_start = std::chrono::steady_clock::now();
    d_count = 0;
}

size_t file_source::read(cf32 *out, size_t n)
{
    size_t count = n;

    if (d_file)
    {
        std::lock_guard<std::mutex> lock(d_mutex);
        count = fread(out, sizeof(cf32), n, d_file);
        if (count == 0 && d_repeat)
        {
            rewind(d_file);
            count = fread(out, sizeof(cf32), n, d_file);
        }
    }
    else
    {
        std::fill(out, out + n, cf32());
    }

    if (count == 0)
        // stay alive at the end of the file, the user may seek back
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    else if (d_throttle)
        throttle(count);
    return count;
}

void file_source::throttle(size_t n)
{
    using namespace std::chrono;

    d_count += n;
    auto due = d_start + duration_cast<steady_clock::duration>(
                             duration<double>((double)d_count / d_rate));
    auto now = steady_clock::now();
    if (due > now)
    {
        std::this_thread::sleep_until(due);
    }
    else if (now - due > milliseconds(200))
    {
        // do not try to catch up after a pause
        d_start = now;
        d_count = 0;
    }
}

bool file_source::seek(long sample)
{
    std::lock_guard<std::mutex> lock(d_mutex);
    if (!d_file)
        return false;
#ifdef _WIN32
    return _fseeki64(d_file, (int64_t)sample * (int64_t)sizeof(cf32), SEEK_SET) == 0;
#else
    return fseeko(d_file, (off_t)sample * (off_t)sizeof(cf32), SEEK_SET) == 0;
#endif
}
