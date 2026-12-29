/* -*- c++ -*- */
/*
 * Gqrx SDR: Software defined radio receiver powered by GNU Radio and Qt
 *           https://gqrx.dk/
 *
 * Copyright 2011-2013 Alexandru Csete OZ9AEC.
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
#include <algorithm>
#include <cmath>
#include <volk/volk.h>
#include "dsp/rx_fft.h"

static std::unique_ptr<fft_c2c> make_fft(const fft_c2c *, int size)
{
    return std::make_unique<fft_c2c>(size, true);
}

static std::unique_ptr<fft_r2c> make_fft(const fft_r2c *, int size)
{
    return std::make_unique<fft_r2c>(size);
}

static void apply_window(cf32 *out, const cf32 *in, const float *window, size_t n)
{
    volk_32fc_32f_multiply_32fc(out, in, window, n);
}

static void apply_window(float *out, const float *in, const float *window, size_t n)
{
    volk_32f_x2_multiply_32f(out, in, window, n);
}

static void shifted_power(float *out, fft_c2c &fft, size_t size)
{
    size_t half = size / 2;
    volk_32fc_magnitude_squared_32f(out, fft.out() + half, size - half);
    volk_32fc_magnitude_squared_32f(out + half, fft.out(), half);
}

static void shifted_power(float *out, fft_r2c &fft, size_t size)
{
    size_t half = size / 2;
    // the spectrum of a real signal is symmetric
    for (size_t i = 0; i < half; i++)
        out[half + i] = std::norm(fft.out()[i]);
    out[0] = std::norm(fft.out()[half]);
    for (size_t i = 1; i < half; i++)
        out[half - i] = out[half + i];
}

template <class T, class FFT>
rx_fft<T, FFT>::rx_fft(unsigned int fftsize, int wintype)
    : d_fftsize(fftsize),
      d_wintype(wintype),
      d_normalize_energy(false),
      d_fft(make_fft((const FFT *)nullptr, (int)fftsize)),
      d_buffer(fftsize)
{
    update_window();
}

template <class T, class FFT>
void rx_fft<T, FFT>::process(const T *in, size_t n)
{
    std::lock_guard<std::mutex> lock(d_mutex);
    d_buffer.write(in, n);
}

template <class T, class FFT>
int rx_fft<T, FFT>::get_fft_data(float *fftPoints)
{
    {
        std::lock_guard<std::mutex> lock(d_mutex);
        if (d_buffer.count() < d_fftsize)
            return -1;
        d_buffer.read_latest(d_fftsize, [this](const T *data, size_t offset, size_t n) {
            apply_window(d_fft->in() + offset, data, &d_window[offset], n);
        });
    }

    d_fft->execute();
    shifted_power(fftPoints, *d_fft, d_fftsize);
    return 0;
}

template <class T, class FFT>
void rx_fft<T, FFT>::set_fft_size(unsigned int fftsize)
{
    if (fftsize == d_fftsize || fftsize < 2 || fftsize > MAX_FFT_SIZE)
        return;

    d_fft = make_fft((const FFT *)nullptr, (int)fftsize);
    d_fftsize = fftsize;
    update_window();

    std::lock_guard<std::mutex> lock(d_mutex);
    d_buffer.resize(fftsize);
}

template <class T, class FFT>
void rx_fft<T, FFT>::set_window_type(int wintype, bool normalize_energy)
{
    if (wintype < firdes::WIN_HAMMING || wintype > firdes::WIN_FLATTOP)
        wintype = firdes::WIN_HAMMING;

    if (wintype != d_wintype || normalize_energy != d_normalize_energy)
    {
        d_wintype = wintype;
        d_normalize_energy = normalize_energy;
        update_window();
    }
}

template <class T, class FFT>
void rx_fft<T, FFT>::reset()
{
    std::lock_guard<std::mutex> lock(d_mutex);
    d_buffer.clear();
}

template <class T, class FFT>
void rx_fft<T, FFT>::update_window()
{
    d_window = firdes::window((firdes::win_type)d_wintype, (int)d_fftsize);

    // Normalize using average of window for amplitude, or RMS for energy
    double sum = 0.0;
    for (float v : d_window)
        sum += (double)(d_normalize_energy ? v * v : v);
    double factor = sum / d_fftsize;
    if (d_normalize_energy)
        factor = std::sqrt(factor);
    for (float &v : d_window)
        v = (float)((double)v / factor);
}

template class rx_fft<cf32, fft_c2c>;
template class rx_fft<float, fft_r2c>;
