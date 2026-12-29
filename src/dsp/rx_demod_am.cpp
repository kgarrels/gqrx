/* -*- c++ -*- */
/*
 * Gqrx SDR: Software defined radio receiver powered by GNU Radio and Qt
 *           https://gqrx.dk/
 *
 * Copyright 2011 Alexandru Csete OZ9AEC.
 * Copyright 2013 Vesa Solonen OH2JCP.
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
#include "dsp/rx_demod_am.h"

#define PLL_FMAX 5000.0f

rx_demod_am::rx_demod_am(bool dcr)
    : d_dcr_enabled(dcr)
{
    d_dcr.set_coef(1.0, -1.0, 0.999);
}

void rx_demod_am::process(const cf32 *in, size_t n, std::vector<float> &out)
{
    out.resize(n);
    volk_32fc_magnitude_32f(out.data(), in, n);
    if (d_dcr_enabled)
        d_dcr.process(out.data(), n);
}

rx_demod_amsync::rx_demod_amsync(float quad_rate, bool dcr, float pll_bw)
    : d_dcr_enabled(dcr),
      d_pll(pll_bw, -2 * (float)M_PI * PLL_FMAX / quad_rate,
            2 * (float)M_PI * PLL_FMAX / quad_rate)
{
    d_dcr.set_coef(1.0, -1.0, 0.999);
}

void rx_demod_amsync::process(const cf32 *in, size_t n, std::vector<float> &out)
{
    out.resize(n);
    for (size_t i = 0; i < n; i++)
    {
        float ph = d_pll.phase();
        // real part of the signal rotated by the carrier phase
        out[i] = in[i].real() * std::cos(ph) + in[i].imag() * std::sin(ph);
        d_pll.advance(in[i]);
    }
    if (d_dcr_enabled)
        d_dcr.process(out.data(), n);
}
