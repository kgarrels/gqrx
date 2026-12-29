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
#ifndef DSP_CORE_FIR_FILTER_H
#define DSP_CORE_FIR_FILTER_H

#include <volk/volk.h>

#include "dsp/core/buffers.h"
#include "dsp/core/firdes.h"

/* Dot products of samples and filter taps for all combinations of types */
inline void dot_prod(cf32 *out, const cf32 *in, const float *taps, size_t n)
{
    volk_32fc_32f_dot_prod_32fc(out, in, taps, n);
}
inline void dot_prod(cf32 *out, const cf32 *in, const cf32 *taps, size_t n)
{
    volk_32fc_x2_dot_prod_32fc(out, in, taps, n);
}
inline void dot_prod(float *out, const float *in, const float *taps, size_t n)
{
    volk_32f_x2_dot_prod_32f(out, in, taps, n);
}
inline void dot_prod(cf32 *out, const float *in, const cf32 *taps, size_t n)
{
    volk_32fc_32f_dot_prod_32fc(out, taps, in, n);
}

/** Decimating FIR filter, computed in the time domain. */
template <class IN, class TAP, class OUT> class fir_filter
{
public:
    explicit fir_filter(int decim = 1, const std::vector<TAP> &taps = {TAP(1)})
        : d_decim(decim)
    {
        set_taps(taps);
    }

    void set_taps(const std::vector<TAP> &taps)
    {
        size_t old = d_taps.empty() ? 1 : d_taps.size();
        d_taps.assign(taps.rbegin(), taps.rend());
        if (d_taps.size() > old)
            d_hist.pad(d_taps.size() - old);
        else
            d_hist.consume(old - d_taps.size());
    }

    void process(const IN *in, size_t n, std::vector<OUT> &out)
    {
        size_t len = d_taps.size();
        d_hist.append(in, n);
        size_t count = d_hist.size() >= len ? (d_hist.size() - len) / d_decim + 1 : 0;
        out.resize(count);
        const IN *p = d_hist.data();
        for (size_t i = 0; i < count; i++)
            dot_prod(&out[i], p + i * d_decim, d_taps.data(), len);
        d_hist.consume(count * d_decim);
    }

private:
    size_t d_decim;
    std::vector<TAP> d_taps;    // time reversed
    history_buffer<IN> d_hist;
};

#endif // DSP_CORE_FIR_FILTER_H
