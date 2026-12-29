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
#ifndef SNIFFER_F_H
#define SNIFFER_F_H

#include <mutex>
#include "dsp/core/resampler.h"

/*! \brief Resample audio and store it for a data decoder.
 *  \ingroup DSP
 */
class sniffer_f
{
public:
    /*! \param rate Resampling ratio.
     *  \param buffsize Maximum number of samples to store.
     */
    sniffer_f(double rate, int buffsize) : d_rr(rate), d_buffsize(buffsize) {}

    void process(const float *in, size_t n);

    /*! \brief Fetch available samples.
     *  \param out Buffer with room for buffsize samples.
     *  \param num The number of samples returned, 0 if there are just a few.
     */
    void get_samples(float *out, unsigned int &num);

private:
    resampler<float>      d_rr;
    size_t                d_buffsize;
    std::mutex            d_mutex;      /*!< Protects d_buffer. */
    history_buffer<float> d_buffer;
    std::vector<float>    d_tmp;
};

#endif /* SNIFFER_F_H */
