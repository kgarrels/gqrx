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
#ifndef WFMRX_H
#define WFMRX_H

#include "receivers/receiver_base.h"
#include "dsp/core/resampler.h"
#include "dsp/rx_filter.h"
#include "dsp/rx_meter.h"
#include "dsp/rx_demod_fm.h"
#include "dsp/rx_rds.h"
#include "dsp/stereo_demod.h"

/*! \brief Wide band FM receiver.
 *  \ingroup RX
 *
 * This block provides receiver for broadcast FM transmissions.
 */
class wfmrx : public receiver_base_cf
{

public:
    /*! \brief Available demodulators. */
    enum wfmrx_demod {
        WFMRX_DEMOD_MONO       = 0,  /*!< Mono. */
        WFMRX_DEMOD_STEREO     = 1,  /*!< FM stereo. */
        WFMRX_DEMOD_STEREO_UKW = 2,  /*!< UKW stereo. */
        WFMRX_DEMOD_NUM        = 3   /*!< Included for convenience. */
    };
    wfmrx(float quad_rate, float audio_rate);

    void process(const cf32 *in, size_t n, std::vector<float> &left,
                 std::vector<float> &right);

    void set_quad_rate(float quad_rate);

    void set_filter(double low, double high, double tw);
    void set_cw_offset(double offset) { (void)offset; }

    float get_signal_level();

    /* Noise blanker */
    bool has_nb() { return false; }

    /* Squelch parameter */
    bool has_sql() { return true; }
    void set_sql_level(double level_db);
    void set_sql_alpha(double alpha);

    /* AGC */
    bool has_agc() { return false; }

    void set_demod(int demod);

    /* FM parameters */
    bool has_fm() {return true; }
    void set_fm_maxdev(float maxdev_hz);
    void set_fm_deemph(double tau);

    void get_rds_data(std::string &outbuff, int &num);
    void start_rds_decoder();
    void stop_rds_decoder();
    void reset_rds_parser();
    bool is_rds_decoder_active();

private:
    float           d_quad_rate;    /*!< Input sample rate. */
    float           d_audio_rate;   /*!< Audio output rate. */
    wfmrx_demod     d_demod;        /*!< Current demodulator. */

    resampler<cf32> iq_resamp;      /*!< Baseband resampler. */
    rx_filter       filter;         /*!< Non-translating bandpass filter.*/
    rx_meter_c      meter;          /*!< Signal strength. */
    rx_squelch_cc   sql;            /*!< Squelch. */
    rx_demod_fm     demod_fm;       /*!< FM demodulator. */
    std::unique_ptr<stereo_demod> stereo;   /*!< Stereo or mono decoder. */

    rx_rds          rds;            /*!< RDS decoder */
    bool            rds_enabled;

    std::vector<cf32>  d_iq;
    std::vector<cf32>  d_filtered;
    std::vector<float> d_mpx;
};

#endif // WFMRX_H
