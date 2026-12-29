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
#ifndef WAV_FILE_H
#define WAV_FILE_H

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

/*! \brief Write stereo WAV files with 16 bit samples. */
class wav_writer
{
public:
    /*! Throws std::runtime_error if the file can not be created. */
    wav_writer(const std::string &filename, unsigned int rate);
    ~wav_writer();
    wav_writer(const wav_writer &) = delete;
    wav_writer &operator=(const wav_writer &) = delete;

    void write(const float *left, const float *right, size_t n, float gain);

private:
    void write_header();

    FILE        *d_file;
    unsigned int d_rate;
    uint64_t     d_bytes;       /*!< Size of the audio data. */
    std::vector<uint8_t> d_buf;
};

/*! \brief Read stereo WAV files with 16 bit or floating point samples. */
class wav_reader
{
public:
    /*! Throws std::runtime_error if the file can not be used. */
    wav_reader(const std::string &filename, unsigned int rate);
    ~wav_reader();
    wav_reader(const wav_reader &) = delete;
    wav_reader &operator=(const wav_reader &) = delete;

    /*! \brief Read n samples, adding silence after the end of the file. */
    void read(std::vector<float> &left, std::vector<float> &right, size_t n);

private:
    void open(const std::string &filename, unsigned int rate);

    FILE    *d_file;
    bool     d_float;
    uint64_t d_remaining;       /*!< Number of samples left. */
    std::vector<uint8_t> d_buf;
};

#endif // WAV_FILE_H
