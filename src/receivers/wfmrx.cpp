/* -*- c++ -*- */
/*
 * Gqrx SDR: Software defined radio receiver powered by GNU Radio and Qt
 *           https://gqrx.dk/
 *
 * Copyright 2012 Alexandru Csete OZ9AEC.
 * FM stereo implementation by Alex Grinkov a.grinkov(at)gmail.com.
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
#include <cmath>
#include "receivers/wfmrx.h"

#define PREF_QUAD_RATE   240e3f // Nominal channel spacing is 200 kHz

wfmrx::wfmrx(float quad_rate, float audio_rate)
    : receiver_base_cf("WFMRX"),
      d_quad_rate(quad_rate),
      d_audio_rate(audio_rate),
      d_demod(WFMRX_DEMOD_MONO),
      iq_resamp((double)PREF_QUAD_RATE / (double)quad_rate),
      filter((double)PREF_QUAD_RATE, -80000.0, 80000.0, 20000.0),
      meter((double)PREF_QUAD_RATE),
      sql(-150.0, 0.001),
      demod_fm(PREF_QUAD_RATE, 75000.0, 0.0),
      stereo(new stereo_demod(PREF_QUAD_RATE, audio_rate, false)),
      rds((double)PREF_QUAD_RATE),
      rds_enabled(false)
{
}

void wfmrx::process(const cf32 *in, size_t n, std::vector<float> &left,
                    std::vector<float> &right)
{
    iq_resamp.process(in, n, d_iq);
    filter.process(d_iq.data(), d_iq.size(), d_filtered);

    size_t len = d_filtered.size();
    left.clear();
    right.clear();
    if (len == 0)
        return;

    meter.process(d_filtered.data(), len);
    sql.process(d_filtered.data(), len);
    demod_fm.process(d_filtered.data(), len, d_mpx);
    if (rds_enabled)
        rds.process(d_mpx.data(), len);
    stereo->process(d_mpx.data(), len, left, right);
}

void wfmrx::set_quad_rate(float quad_rate)
{
    if (std::abs(d_quad_rate-quad_rate) > 0.5f)
    {
        d_quad_rate = quad_rate;
        iq_resamp.set_rate((double)PREF_QUAD_RATE / (double)d_quad_rate);
    }
}

void wfmrx::set_filter(double low, double high, double tw)
{
    filter.set_param(low, high, tw);
}

float wfmrx::get_signal_level()
{
    return meter.get_level_db();
}

void wfmrx::set_sql_level(double level_db)
{
    sql.set_threshold(level_db);
}

void wfmrx::set_sql_alpha(double alpha)
{
    sql.set_alpha(alpha);
}

void wfmrx::set_demod(int demod)
{
    /* check if new demodulator selection is valid */
    if ((demod < WFMRX_DEMOD_MONO) || (demod >= WFMRX_DEMOD_NUM) || demod == d_demod)
        return;

    d_demod = (wfmrx_demod)demod;
    stereo.reset(new stereo_demod(PREF_QUAD_RATE, d_audio_rate,
                                  d_demod != WFMRX_DEMOD_MONO,
                                  d_demod == WFMRX_DEMOD_STEREO_UKW));
}

void wfmrx::set_fm_maxdev(float maxdev_hz)
{
    demod_fm.set_max_dev(maxdev_hz);
}

void wfmrx::set_fm_deemph(double tau)
{
    demod_fm.set_tau(tau);
}

void wfmrx::get_rds_data(std::string &outbuff, int &num)
{
    rds.get_message(outbuff, num);
}

void wfmrx::start_rds_decoder()
{
    rds_enabled = true;
}

void wfmrx::stop_rds_decoder()
{
    rds_enabled = false;
}

void wfmrx::reset_rds_parser()
{
    rds.reset_parser();
}

bool wfmrx::is_rds_decoder_active()
{
    return rds_enabled;
}
