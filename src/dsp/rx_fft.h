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
#ifndef RX_FFT_H
#define RX_FFT_H

#include <memory>
#include <mutex>
#include "dsp/core/buffers.h"
#include "dsp/core/fft.h"
#include "dsp/core/firdes.h"

#define MAX_FFT_SIZE (1024 * 1024 * 4)

/*! \brief Collect samples and compute their spectrum on request.
 *  \ingroup DSP
 *
 * The receiver thread only stores samples. The FFT is computed by the thread
 * calling get_fft_data(), normally the GUI, using the latest samples.
 */
template <class T, class FFT> class rx_fft
{
public:
    rx_fft(unsigned int fftsize, int wintype);

    void process(const T *in, size_t n);

    /*! \brief Get the squared magnitudes with zero frequency in the middle.
     *  \param fftPoints Buffer with room for fft_size() values.
     *  \return 0 if successful, -1 if there are not enough samples yet.
     */
    int  get_fft_data(float *fftPoints);

    void set_window_type(int wintype, bool normalize_energy);
    void set_fft_size(unsigned int fftsize);
    unsigned int fft_size() const { return d_fftsize; }

    /*! \brief Forget old samples, e.g. because the sample rate has changed. */
    void reset();

private:
    void update_window();

    unsigned int d_fftsize;
    int          d_wintype;
    bool         d_normalize_energy;
    std::unique_ptr<FFT> d_fft;
    std::vector<float>   d_window;

    std::mutex       d_mutex;   /*!< Protects d_buffer. */
    latest_buffer<T> d_buffer;
};

typedef rx_fft<cf32, fft_c2c>  rx_fft_c;    /*!< FFT of the received spectrum. */
typedef rx_fft<float, fft_r2c> rx_fft_f;    /*!< FFT of the audio. */

#endif /* RX_FFT_H */
