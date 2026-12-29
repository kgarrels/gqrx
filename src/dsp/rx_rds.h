/* -*- c++ -*- */
/*
 * Gqrx SDR: Software defined radio receiver powered by GNU Radio and Qt
 *           https://gqrx.dk/
 *
 * Copyright 2015 Alexandru Csete OZ9AEC.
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
#ifndef RX_RDS_H
#define RX_RDS_H

#include <mutex>
#include <queue>
#include <string>
#include <utility>

#include "dsp/core/resampler.h"
#include "dsp/rds/decoder.h"
#include "dsp/rds/parser.h"
#include "dsp/rds/symbol_sync.h"

/*! \brief RDS receiver, from the FM multiplex signal to text messages.
 *  \ingroup DSP
 */
class rx_rds
{
public:
    explicit rx_rds(double sample_rate);

    void process(const float *in, size_t n);
    void reset_parser() { d_parser.reset(); }

    /*! \brief Get the next message; the type is -1 if there is none. */
    void get_message(std::string &out, int &type);

private:
    fir_filter<float, cf32, cf32> d_xlate;
    cf32 d_phase, d_phase_inc;
    resampler<cf32> d_rsmp;
    fir_filter<cf32, float, cf32> d_matched;

    rds_symbol_sync d_sync;

    std::vector<cf32> d_base, d_resampled, d_filtered;
    std::vector<unsigned char> d_bits;

    std::mutex d_mutex;         /*!< Protects d_messages. */
    std::queue<std::pair<int, std::string>> d_messages;

    gr::rds::parser  d_parser;
    gr::rds::decoder d_decoder;
};

#endif // RX_RDS_H
