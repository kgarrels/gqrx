/* -*- c++ -*- */
/*
 * Gqrx SDR: Software defined radio receiver powered by GNU Radio and Qt
 *           https://gqrx.dk/
 *
 * Copyright 2011-2016 Alexandru Csete OZ9AEC.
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
#include "receivers/nbrx.h"

// NB: Remember to adjust filter ranges in MainWindow
#define  PREF_QUAD_RATE  48000.f

nbrx::nbrx(float quad_rate, float audio_rate)
    : receiver_base_cf("NBRX"),
      d_quad_rate(quad_rate),
      d_demod(NBRX_DEMOD_FM),
      iq_resamp((double)PREF_QUAD_RATE / (double)quad_rate),
      nb((double)PREF_QUAD_RATE, 3.3, 2.5),
      filter((double)PREF_QUAD_RATE, -5000.0, 5000.0, 1000.0),
      meter((double)PREF_QUAD_RATE),
      sql(-150.0, 0.001),
      agc((double)PREF_QUAD_RATE, true, -100, 0, 0, 500, false),
      demod_fm(PREF_QUAD_RATE, 5000.0, 75.0e-6),
      demod_am(true),
      demod_amsync(PREF_QUAD_RATE, true, 0.001),
      audio_rr0((double)audio_rate / (double)PREF_QUAD_RATE),
      audio_rr1((double)audio_rate / (double)PREF_QUAD_RATE)
{
}

void nbrx::process(const cf32 *in, size_t n, std::vector<float> &left,
                   std::vector<float> &right)
{
    iq_resamp.process(in, n, d_iq);
    nb.process(d_iq.data(), d_iq.size());
    filter.process(d_iq.data(), d_iq.size(), d_filtered);

    size_t len = d_filtered.size();
    cf32 *buf = d_filtered.data();
    left.clear();
    right.clear();
    if (len == 0)
        return;

    meter.process(buf, len);
    sql.process(buf, len);
    d_iq.resize(len);
    agc.process(buf, len, d_iq.data());
    buf = d_iq.data();

    switch (d_demod)
    {
    case NBRX_DEMOD_NONE:
        d_audio0.resize(len);
        d_audio1.resize(len);
        volk_32fc_deinterleave_32f_x2(d_audio0.data(), d_audio1.data(), buf, len);
        audio_rr0.process(d_audio0.data(), len, left);
        audio_rr1.process(d_audio1.data(), len, right);
        return;

    case NBRX_DEMOD_SSB:
        d_audio0.resize(len);
        volk_32fc_deinterleave_real_32f(d_audio0.data(), buf, len);
        break;

    case NBRX_DEMOD_AM:
        demod_am.process(buf, len, d_audio0);
        break;

    case NBRX_DEMOD_AMSYNC:
        demod_amsync.process(buf, len, d_audio0);
        break;

    case NBRX_DEMOD_FM:
    default:
        demod_fm.process(buf, len, d_audio0);
        break;
    }

    audio_rr0.process(d_audio0.data(), len, left);
    right = left;
}

void nbrx::set_quad_rate(float quad_rate)
{
    if (std::abs(d_quad_rate-quad_rate) > 0.5f)
    {
        d_quad_rate = quad_rate;
        iq_resamp.set_rate((double)PREF_QUAD_RATE / (double)d_quad_rate);
    }
}

void nbrx::set_filter(double low, double high, double tw)
{
    filter.set_param(low, high, tw);
}

void nbrx::set_cw_offset(double offset)
{
    filter.set_cw_offset(offset);
}

float nbrx::get_signal_level()
{
    return meter.get_level_db();
}

void nbrx::set_nb_on(int nbid, bool on)
{
    if (nbid == 1)
        nb.set_nb1_on(on);
    else if (nbid == 2)
        nb.set_nb2_on(on);
}

void nbrx::set_nb_threshold(int nbid, float threshold)
{
    if (nbid == 1)
        nb.set_threshold1(threshold);
    else if (nbid == 2)
        nb.set_threshold2(threshold);
}

void nbrx::set_sql_level(double level_db)
{
    sql.set_threshold(level_db);
}

void nbrx::set_sql_alpha(double alpha)
{
    sql.set_alpha(alpha);
}

void nbrx::set_agc_on(bool agc_on)
{
    agc.set_agc_on(agc_on);
}

void nbrx::set_agc_hang(bool use_hang)
{
    agc.set_use_hang(use_hang);
}

void nbrx::set_agc_threshold(int threshold)
{
    agc.set_threshold(threshold);
}

void nbrx::set_agc_slope(int slope)
{
    agc.set_slope(slope);
}

void nbrx::set_agc_decay(int decay_ms)
{
    agc.set_decay(decay_ms);
}

void nbrx::set_agc_manual_gain(int gain)
{
    agc.set_manual_gain(gain);
}

void nbrx::set_demod(int rx_demod)
{
    if ((rx_demod < NBRX_DEMOD_NONE) || (rx_demod >= NBRX_DEMOD_NUM))
        return;

    d_demod = (nbrx_demod)rx_demod;
}

void nbrx::set_fm_maxdev(float maxdev_hz)
{
    demod_fm.set_max_dev(maxdev_hz);
}

void nbrx::set_fm_deemph(double tau)
{
    demod_fm.set_tau(tau);
}

void nbrx::set_am_dcr(bool enabled)
{
    demod_am.set_dcr(enabled);
}

void nbrx::set_amsync_dcr(bool enabled)
{
    demod_amsync.set_dcr(enabled);
}

void nbrx::set_amsync_pll_bw(float pll_bw)
{
    demod_amsync.set_pll_bw(pll_bw);
}
