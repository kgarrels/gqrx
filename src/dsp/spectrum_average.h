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
#ifndef SPECTRUM_AVERAGE_H
#define SPECTRUM_AVERAGE_H

#include <cmath>
#include <cstddef>
#include <volk/volk.h>

/** Average power spectra so that attack and decay look symmetric in dB.
 *
 * Calculates avg = avg * (in / avg)^a. VOLK has no fast power function for all
 * CPUs, therefore the power is calculated using logarithms.
 *
 * \param avg  The average; all values must be greater than 0.
 * \param in   The latest spectrum; all values must be greater than 0.
 * \param tmp  Scratch buffer for n values.
 * \param a    Weight of the latest spectrum, from 0 to 1.
 */
inline void average_spectrum(float *avg, const float *in, float *tmp, float a, size_t n)
{
    unsigned int num = (unsigned int)n;
    volk_32f_x2_divide_32f(tmp, in, avg, num);
    volk_32f_log2_32f(tmp, tmp, num);
    volk_32f_s32f_multiply_32f(tmp, tmp, a * (float)M_LN2, num);
    volk_32f_exp_32f(tmp, tmp, num);
    volk_32f_x2_multiply_32f(avg, avg, tmp, num);
}

#endif // SPECTRUM_AVERAGE_H
