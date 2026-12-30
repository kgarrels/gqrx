/* -*- c++ -*- */
/*
 * Gqrx SDR: Software defined radio receiver powered by GNU Radio and Qt
 *           https://gqrx.dk/
 *
 * Copyright 2011-2012 Alexandru Csete OZ9AEC.
 * Copyright 2004-2008 by Frank Brickle, AB2KT and Bob McGwier, N4HY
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
#include <volk/volk.h>
#include "dsp/rx_noise_blanker_cc.h"

/*! \brief Create noise blanker object.
 */
rx_nb_cc::rx_nb_cc(double sample_rate, float thld1, float thld2)
    : d_nb1_on(false),
      d_nb2_on(false),
      d_sample_rate(sample_rate),
      d_thld_nb1(thld1),
      d_thld_nb2(thld2),
      d_avgmag_nb1(1.0),
      d_avgmag_nb2(1.0),
      d_hangtime(0)
{

}

/*! \brief Process samples in place. */
void rx_nb_cc::process(cf32 *buf, size_t n)
{
    if (d_nb1_on)
        process_nb1(buf, (int)n);
    if (d_nb2_on)
        process_nb2(buf, (int)n);
}

/*! \brief Perform noise blanker 1 processing.
 *  \param buf The data buffer holding cf32 samples.
 *  \param num The number of samples in the buffer.
 *
 * Noise blanker 1 is the first noise blanker in the processing chain.
 * It is intended to reduce the effect of impulse type noise.
 *
 * FIXME: Needs different constants for higher sample rates?
 */
void rx_nb_cc::process_nb1(cf32 *buf, int num)
{
    // local copies, so that the compiler can keep them in registers
    float avgmag = d_avgmag_nb1;
    cf32 delay1 = d_delay[0], delay2 = d_delay[1];
    int hangtime = d_hangtime;

    d_mag.resize(num);
    volk_32fc_magnitude_32f(d_mag.data(), buf, num);

    for (int i = 0; i < num; i++)
    {
        float cmag = d_mag[i];
        cf32 in = buf[i];
        avgmag = 0.999f*avgmag + 0.001f*cmag;

        if ((hangtime == 0) && (cmag > (d_thld_nb1*avgmag)))
            hangtime = 7;

        if (hangtime > 0)
        {
            buf[i] = cf32();
            hangtime--;
        }
        else
        {
            buf[i] = delay2;
        }

        delay2 = delay1;
        delay1 = in;
    }

    d_avgmag_nb1 = avgmag;
    d_delay[0] = delay1;
    d_delay[1] = delay2;
    d_hangtime = hangtime;
}

/*! \brief Perform noise blanker 2 processing.
 *  \param buf The data buffer holding cf32 samples.
 *  \param num The number of samples in the buffer.
 *
 * Noise blanker 2 is the second noise blanker in the processing chain.
 * It is intended to reduce non-pulse type noise (i.e. longer time constants).
 *
 * FIXME: Needs different constants for higher sample rates?
 */
void rx_nb_cc::process_nb2(cf32 *buf, int num)
{
    // local copies, so that the compiler can keep them in registers
    float avgmag = d_avgmag_nb2;
    cf32 avgsig = d_avgsig;

    d_mag.resize(num);
    volk_32fc_magnitude_32f(d_mag.data(), buf, num);

    for (int i = 0; i < num; i++)
    {
        float cmag = d_mag[i];
        avgmag = 0.999f*avgmag + 0.001f*cmag;

        if (cmag > d_thld_nb2*avgmag)
            buf[i] = avgsig;

        // after blanking, so that pulses do not change the average
        avgsig = 0.99f*avgsig + 0.01f*buf[i];
    }

    d_avgmag_nb2 = avgmag;
    d_avgsig = avgsig;
}

void rx_nb_cc::set_threshold1(float threshold)
{
    if ((threshold >= 1.0f) && (threshold <= 20.0f))
        d_thld_nb1 = threshold;
}

void rx_nb_cc::set_threshold2(float threshold)
{
    if ((threshold >= 0.0f) && (threshold <= 15.0f))
        d_thld_nb2 = threshold;
}
