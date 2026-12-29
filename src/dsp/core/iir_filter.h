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
#ifndef DSP_CORE_IIR_FILTER_H
#define DSP_CORE_IIR_FILTER_H

#include <cstddef>

/** First order IIR filter: y[n] = b0*x[n] + b1*x[n-1] + a1*y[n-1] */
class iir1
{
public:
    void set_coef(double b0, double b1, double a1)
    {
        d_b0 = b0;
        d_b1 = b1;
        d_a1 = a1;
    }

    void process(float *buf, size_t n)
    {
        for (size_t i = 0; i < n; i++)
        {
            double x = (double)buf[i];
            double y = d_b0 * x + d_b1 * d_x1 + d_a1 * d_y1;
            d_x1 = x;
            d_y1 = y;
            buf[i] = (float)y;
        }
    }

private:
    double d_b0 = 1.0, d_b1 = 0.0, d_a1 = 0.0;
    double d_x1 = 0.0, d_y1 = 0.0;
};

#endif // DSP_CORE_IIR_FILTER_H
