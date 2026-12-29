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
#ifndef DSP_CORE_FFT_H
#define DSP_CORE_FFT_H

#include <complex>
#include <cstddef>
#include <fftw3.h>

/** Complex FFT with its own aligned buffers. The output is not normalized. */
class fft_c2c
{
public:
    fft_c2c(int size, bool forward);
    ~fft_c2c();
    fft_c2c(const fft_c2c &) = delete;
    fft_c2c &operator=(const fft_c2c &) = delete;

    std::complex<float> *in() { return reinterpret_cast<std::complex<float> *>(d_in); }
    std::complex<float> *out() { return reinterpret_cast<std::complex<float> *>(d_out); }
    void execute() { fftwf_execute(d_plan); }

private:
    fftwf_complex *d_in;
    fftwf_complex *d_out;
    fftwf_plan d_plan;
};

/** Forward FFT of real data; the output has size / 2 + 1 bins. */
class fft_r2c
{
public:
    explicit fft_r2c(int size);
    ~fft_r2c();
    fft_r2c(const fft_r2c &) = delete;
    fft_r2c &operator=(const fft_r2c &) = delete;

    float *in() { return d_in; }
    std::complex<float> *out() { return reinterpret_cast<std::complex<float> *>(d_out); }
    void execute() { fftwf_execute(d_plan); }

private:
    float *d_in;
    fftwf_complex *d_out;
    fftwf_plan d_plan;
};

#endif // DSP_CORE_FFT_H
