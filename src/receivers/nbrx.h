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
#ifndef NBRX_H
#define NBRX_H

#include "receivers/receiver_base.h"
#include "dsp/core/resampler.h"
#include "dsp/rx_noise_blanker_cc.h"
#include "dsp/rx_filter.h"
#include "dsp/rx_meter.h"
#include "dsp/rx_agc_xx.h"
#include "dsp/rx_demod_fm.h"
#include "dsp/rx_demod_am.h"

/*! \brief Narrow band analog receiver
 *  \ingroup RX
 *
 * This block provides receiver for AM, narrow band FM and SSB modes.
 */
class nbrx : public receiver_base_cf
{
public:
    /*! \brief Available demodulators. */
    enum nbrx_demod {
        NBRX_DEMOD_NONE = 0,  /*!< No demod. Raw I/Q to audio. */
        NBRX_DEMOD_AM   = 1,  /*!< Amplitude modulation. */
        NBRX_DEMOD_FM   = 2,  /*!< Frequency modulation. */
        NBRX_DEMOD_SSB  = 3,  /*!< Single Side Band. */
        NBRX_DEMOD_AMSYNC = 4, /*!< Amplitude modulation (synchronous demod). */
        NBRX_DEMOD_NUM  = 5   /*!< Included for convenience. */
    };

public:
    nbrx(float quad_rate, float audio_rate);

    void process(const cf32 *in, size_t n, std::vector<float> &left,
                 std::vector<float> &right);

    void set_quad_rate(float quad_rate);

    void set_filter(double low, double high, double tw);
    void set_cw_offset(double offset);

    float get_signal_level();

    /* Noise blanker */
    bool has_nb() { return true; }
    void set_nb_on(int nbid, bool on);
    void set_nb_threshold(int nbid, float threshold);

    /* Squelch parameter */
    bool has_sql() { return true; }
    void set_sql_level(double level_db);
    void set_sql_alpha(double alpha);

    /* AGC */
    bool has_agc() { return true; }
    void set_agc_on(bool agc_on);
    void set_agc_hang(bool use_hang);
    void set_agc_threshold(int threshold);
    void set_agc_slope(int slope);
    void set_agc_decay(int decay_ms);
    void set_agc_manual_gain(int gain);

    void set_demod(int demod);

    /* FM parameters */
    bool has_fm() { return true; }
    void set_fm_maxdev(float maxdev_hz);
    void set_fm_deemph(double tau);

    /* AM parameters */
    bool has_am() { return true; }
    void set_am_dcr(bool enabled);

    /* AM-Sync parameters */
    bool has_amsync() { return true; }
    void set_amsync_dcr(bool enabled);
    void set_amsync_pll_bw(float pll_bw);

private:
    float           d_quad_rate;    /*!< Input sample rate. */
    nbrx_demod      d_demod;        /*!< Current demodulator. */

    resampler<cf32> iq_resamp;      /*!< Baseband resampler. */
    rx_nb_cc        nb;             /*!< Noise blanker. */
    rx_filter       filter;         /*!< Non-translating bandpass filter.*/
    rx_meter_c      meter;          /*!< Signal strength. */
    rx_squelch_cc   sql;            /*!< Squelch. */
    rx_agc_cc       agc;            /*!< Receiver AGC. */
    rx_demod_fm     demod_fm;       /*!< FM demodulator. */
    rx_demod_am     demod_am;       /*!< AM demodulator. */
    rx_demod_amsync demod_amsync;   /*!< AM-Sync demodulator. */
    resampler<float> audio_rr0;     /*!< Audio resampler. */
    resampler<float> audio_rr1;     /*!< Audio resampler. */

    std::vector<cf32>  d_iq;
    std::vector<cf32>  d_filtered;
    std::vector<float> d_audio0;
    std::vector<float> d_audio1;
};

#endif // NBRX_H
