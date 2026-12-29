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
#include <mutex>
#include "dsp/core/fft.h"

/* Only fftwf_execute() is thread safe in FFTW */
static std::mutex planner_mutex;

/* Measuring large transforms would block the GUI for too long */
static unsigned int planner_flags(int size)
{
    return size <= 16384 ? FFTW_MEASURE : FFTW_ESTIMATE;
}

fft_c2c::fft_c2c(int size, bool forward)
{
    std::lock_guard<std::mutex> lock(planner_mutex);
    d_in = fftwf_alloc_complex(size);
    d_out = fftwf_alloc_complex(size);
    d_plan = fftwf_plan_dft_1d(size, d_in, d_out,
                               forward ? FFTW_FORWARD : FFTW_BACKWARD,
                               planner_flags(size));
}

fft_c2c::~fft_c2c()
{
    std::lock_guard<std::mutex> lock(planner_mutex);
    fftwf_destroy_plan(d_plan);
    fftwf_free(d_in);
    fftwf_free(d_out);
}

fft_r2c::fft_r2c(int size)
{
    std::lock_guard<std::mutex> lock(planner_mutex);
    d_in = fftwf_alloc_real(size);
    d_out = fftwf_alloc_complex(size / 2 + 1);
    d_plan = fftwf_plan_dft_r2c_1d(size, d_in, d_out, planner_flags(size));
}

fft_r2c::~fft_r2c()
{
    std::lock_guard<std::mutex> lock(planner_mutex);
    fftwf_destroy_plan(d_plan);
    fftwf_free(d_in);
    fftwf_free(d_out);
}
