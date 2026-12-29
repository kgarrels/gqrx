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
#include <cmath>
#include <cstring>
#include <stdexcept>

#include "interfaces/wav_file.h"

static const size_t HEADER_SIZE = 44;
static const size_t FRAME_SIZE = 4;     // two 16 bit samples

static void put(uint8_t *p, uint32_t value, int bytes)
{
    for (int i = 0; i < bytes; i++)
        p[i] = (uint8_t)(value >> (8 * i));
}

static uint32_t get(const uint8_t *p, int bytes)
{
    uint32_t value = 0;
    for (int i = 0; i < bytes; i++)
        value |= (uint32_t)p[i] << (8 * i);
    return value;
}

wav_writer::wav_writer(const std::string &filename, unsigned int rate)
    : d_file(fopen(filename.c_str(), "wb")),
      d_rate(rate),
      d_bytes(0)
{
    if (!d_file)
        throw std::runtime_error("can't create file");
    write_header();
}

wav_writer::~wav_writer()
{
    rewind(d_file);
    write_header();
    fclose(d_file);
}

void wav_writer::write_header()
{
    uint8_t h[HEADER_SIZE];
    uint32_t size = (uint32_t)std::min(d_bytes, (uint64_t)(UINT32_MAX - HEADER_SIZE));

    memcpy(h, "RIFF....WAVEfmt ", 16);
    put(h + 4, size + HEADER_SIZE - 8, 4);
    put(h + 16, 16, 4);
    put(h + 20, 1, 2);                      // PCM
    put(h + 22, 2, 2);                      // channels
    put(h + 24, d_rate, 4);
    put(h + 28, d_rate * FRAME_SIZE, 4);
    put(h + 32, FRAME_SIZE, 2);
    put(h + 34, 16, 2);                     // bits per sample
    memcpy(h + 36, "data", 4);
    put(h + 40, size, 4);
    fwrite(h, 1, HEADER_SIZE, d_file);
}

void wav_writer::write(const float *left, const float *right, size_t n, float gain)
{
    d_buf.resize(n * FRAME_SIZE);
    for (size_t i = 0; i < n; i++)
    {
        float s[2] = {left[i], right[i]};
        for (int c = 0; c < 2; c++)
        {
            float v = std::min(std::max(s[c] * gain * 32767.0f, -32768.0f), 32767.0f);
            put(&d_buf[i * FRAME_SIZE + 2 * c], (uint32_t)std::lrint(v), 2);
        }
    }
    d_bytes += FRAME_SIZE * fwrite(d_buf.data(), FRAME_SIZE, n, d_file);
}

wav_reader::wav_reader(const std::string &filename, unsigned int rate)
    : d_file(fopen(filename.c_str(), "rb")),
      d_float(false),
      d_remaining(0)
{
    if (!d_file)
        throw std::runtime_error("can't open file");
    try
    {
        open(filename, rate);
    }
    catch (...)
    {
        fclose(d_file);
        throw;
    }
}

wav_reader::~wav_reader()
{
    fclose(d_file);
}

void wav_reader::open(const std::string &filename, unsigned int rate)
{
    uint8_t h[40];
    bool have_format = false;

    if (fread(h, 1, 12, d_file) != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4))
        throw std::runtime_error("not a WAV file");

    while (fread(h, 1, 8, d_file) == 8)
    {
        uint32_t size = get(h + 4, 4);

        if (!memcmp(h, "data", 4))
        {
            if (!have_format)
                break;
            d_remaining = size / (d_float ? 8 : 4);
            return;
        }

        uint32_t skip = size + (size & 1);
        if (!memcmp(h, "fmt ", 4) && size >= 16)
        {
            size_t len = std::min((size_t)size, sizeof(h));
            if (fread(h, 1, len, d_file) != len)
                break;
            skip -= (uint32_t)len;

            uint32_t format = get(h, 2), bits = get(h + 14, 2);
            if (format == 0xFFFE && len >= 26)
                format = get(h + 24, 2);    // extensible format
            d_float = format == 3 && bits == 32;
            if (!d_float && !(format == 1 && bits == 16))
                throw std::runtime_error("unsupported sample format");
            if (get(h + 2, 2) != 2)
                throw std::runtime_error("only stereo files are supported");
            if (get(h + 4, 4) != rate)
                throw std::runtime_error("unsupported sample rate");
            have_format = true;
        }
        if (fseek(d_file, (long)skip, SEEK_CUR) != 0)
            break;
    }
    throw std::runtime_error("no audio found");
}

void wav_reader::read(std::vector<float> &left, std::vector<float> &right, size_t n)
{
    size_t frame = d_float ? 8 : 4;
    size_t count = (size_t)std::min((uint64_t)n, d_remaining);

    d_buf.resize(n * frame);
    count = fread(d_buf.data(), frame, count, d_file);
    d_remaining = count == 0 ? 0 : d_remaining - count;

    left.assign(n, 0.0f);
    right.assign(n, 0.0f);
    for (size_t i = 0; i < count; i++)
    {
        const uint8_t *p = &d_buf[i * frame];
        if (d_float)
        {
            uint32_t l = get(p, 4), r = get(p + 4, 4);
            memcpy(&left[i], &l, 4);
            memcpy(&right[i], &r, 4);
        }
        else
        {
            left[i] = (float)(int16_t)get(p, 2) / 32767.0f;
            right[i] = (float)(int16_t)get(p + 2, 2) / 32767.0f;
        }
    }
}
