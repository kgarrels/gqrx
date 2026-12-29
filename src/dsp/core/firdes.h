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
#ifndef DSP_CORE_FIRDES_H
#define DSP_CORE_FIRDES_H

#include <complex>
#include <vector>

typedef std::complex<float> cf32;

/** Window functions and windowed-sinc FIR design. */
namespace firdes {

/** Window types. The numbering is used by the FFT dock and saved settings. */
enum win_type {
    WIN_HAMMING = 0,
    WIN_HANN = 1,
    WIN_BLACKMAN = 2,
    WIN_RECTANGULAR = 3,
    WIN_KAISER = 4,
    WIN_BLACKMAN_HARRIS = 5,
    WIN_BARTLETT = 6,
    WIN_FLATTOP = 7
};

std::vector<float> window(win_type type, int ntaps, double beta = 6.76);

/** Low-pass filter with the given gain at DC. The number of taps is odd. */
std::vector<float> low_pass(double gain, double rate, double cutoff,
                            double trans_width, win_type win = WIN_HAMMING);

/** Band-pass filter with complex taps; low and high can be negative. */
std::vector<cf32> complex_band_pass(double gain, double rate, double low,
                                    double high, double trans_width,
                                    win_type win = WIN_HAMMING);

/** Move the pass band of a filter up by a frequency in radians per sample. */
std::vector<cf32> shift_taps(const std::vector<float> &taps, double frequency);

/** Root raised cosine with 100% excess bandwidth and unity gain at DC. */
std::vector<float> rrc_full_rolloff(double samples_per_symbol, int ntaps);

} // namespace firdes

#endif // DSP_CORE_FIRDES_H
