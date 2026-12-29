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
#ifndef STEREO_DEMOD_H
#define STEREO_DEMOD_H

#include "dsp/core/carrier_pll.h"
#include "dsp/core/iir_filter.h"
#include "dsp/core/resampler.h"

/*! \brief FM stereo demodulator.
 *  \ingroup DSP
 *
 * Turns the FM multiplex signal into left and right audio, including
 * de-emphasis. Supports the pilot tone system and OIRT (polar) stereo.
 */
class stereo_demod
{
public:
    stereo_demod(float quad_rate, float audio_rate, bool stereo, bool oirt = false);

    void process(const float *in, size_t n, std::vector<float> &left,
                 std::vector<float> &right);

private:
    /*! Low-pass filter and conversion to the audio rate. */
    struct audio_filter
    {
        audio_filter(double quad_rate, double audio_rate, double cutoff, double gain);
        void process(const float *in, size_t n, std::vector<float> &out);

        std::unique_ptr<fir_filter<float, float, float>> lpf;
        std::unique_ptr<resampler<float>> rr;
        std::vector<float> tmp;
    };

    bool d_stereo;
    bool d_oirt;
    audio_filter d_sum;
    audio_filter d_diff;
    fir_filter<float, cf32, cf32> d_tone;   /*!< Pilot tone filter. */
    carrier_pll d_pll;
    history_buffer<float> d_delay;          /*!< Matches the pilot tone filter. */
    iir1 d_deemph_l;
    iir1 d_deemph_r;

    std::vector<cf32>  d_pilot;
    std::vector<float> d_mixed;
};

#endif // STEREO_DEMOD_H
