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
#include <stdexcept>
#include "dsp/rx_rds.h"

#define RDS_CARRIER 57000.0
#define RDS_DECIM   10
#define RDS_RATE    19000.0     // sample rate with RDS_SPS samples per symbol
#define RDS_SPS     rds_symbol_sync::SAMPLES_PER_SYMBOL

/* Low-pass filter moved to the RDS subcarrier */
static std::vector<cf32> xlate_taps(double rate)
{
    return firdes::shift_taps(firdes::low_pass(1.0, rate, 7500, 5000),
                              2.0 * M_PI * RDS_CARRIER / rate);
}

/* Root raised cosine filter for Manchester coded symbols */
static std::vector<float> matched_taps()
{
    std::vector<float> rrc = firdes::rrc_full_rolloff(RDS_SPS / 2, 151);
    std::vector<float> taps(rrc.size() - 8);
    for (size_t i = 0; i < taps.size(); i++)
        taps[i] = rrc[i] - rrc[i + 8];
    return taps;
}

rx_rds::rx_rds(double sample_rate)
    : d_xlate(RDS_DECIM, xlate_taps(sample_rate)),
      d_phase(1.0f, 0.0f),
      d_phase_inc(std::polar(1.0, -2.0 * M_PI * RDS_CARRIER / sample_rate * RDS_DECIM)),
      d_rsmp(RDS_RATE * RDS_DECIM / sample_rate),
      d_matched(1, matched_taps()),
      d_parser([this](long type, const std::string &text) {
          std::lock_guard<std::mutex> lock(d_mutex);
          d_messages.emplace((int)type, text);
          // nobody is listening
          if (d_messages.size() > 1000)
              d_messages.pop();
      }),
      d_decoder([this](const unsigned char *group) { d_parser.parse(group); })
{
}

void rx_rds::process(const float *in, size_t n)
{
    d_xlate.process(in, n, d_base);
    if (d_base.empty())
        return;
    volk_32fc_s32fc_x2_rotator2_32fc(d_base.data(), d_base.data(), &d_phase_inc,
                                     &d_phase, d_base.size());
    d_rsmp.process(d_base.data(), d_base.size(), d_resampled);
    d_matched.process(d_resampled.data(), d_resampled.size(), d_filtered);
    d_sync.process(d_filtered.data(), d_filtered.size(), d_bits);
    d_decoder.process(d_bits.data(), (int)d_bits.size());
}

void rx_rds::get_message(std::string &out, int &type)
{
    std::lock_guard<std::mutex> lock(d_mutex);

    if (d_messages.empty())
    {
        type = -1;
        return;
    }
    type = d_messages.front().first;
    out = d_messages.front().second;
    d_messages.pop();
}
