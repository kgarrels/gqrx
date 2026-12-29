/* -*- c++ -*- */
/*
 * Gqrx SDR: Software defined radio receiver powered by GNU Radio and Qt
 *           https://gqrx.dk/
 *
 * Copyright 2016 Alexandru Csete OZ9AEC.
 * Copyright 2017 Youssef Touil.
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
#include <stdexcept>

#include "dsp/filter/fir_decim.h"
#include "dsp/filter/fir_decim_coef.h"

struct decimation_stage
{
    int         decimation;
    int         ratio;
    int         length;
    const float *kernel;
};

static const int decimation_stage_count = 8;
static const decimation_stage decimation_stages[] =
{
    {
        2,
        2,
        d_2_r_2_len,
        d_2_r_2_kernel
    },
    {
        4,
        4,
        d_4_r_4_len,
        d_4_r_4_kernel
    },
    {
        8,
        8,
        d_8_r_8_len,
        d_8_r_8_kernel
    },
    {
        16,
        8,
        d_16_r_8_len,
        d_16_r_8_kernel
    },
    {
        32,
        16,
        d_32_r_16_len,
        d_32_r_16_kernel
    },
    {
        64,
        32,
        d_64_r_32_len,
        d_64_r_32_kernel
    },
    {
        128,
        32,
        d_128_r_32_len,
        d_128_r_32_kernel
    },
    {
        256,
        64,
        d_256_r_64_len,
        d_256_r_64_kernel
    }
};

fir_decim_cc::fir_decim_cc(unsigned int decim)
{
    int index = decimation_stage_count - 1;

    while (decim > 1 && index >= 0)
    {
        const decimation_stage *stage = &decimation_stages[index];

        if (decim % stage->decimation == 0)
        {
            d_stages.emplace_back(stage->ratio,
                std::vector<float>(stage->kernel, stage->kernel + stage->length));
            decim /= stage->ratio;
        }
        else
        {
            index--;
        }
    }

    if (decim != 1 || d_stages.empty())
        throw std::range_error("unsupported input decimation");
}

void fir_decim_cc::process(const cf32 *in, size_t n, std::vector<cf32> &out)
{
    d_stages[0].process(in, n, out);
    for (size_t i = 1; i < d_stages.size(); i++)
    {
        d_tmp.swap(out);
        d_stages[i].process(d_tmp.data(), d_tmp.size(), out);
    }
}
