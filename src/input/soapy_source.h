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
#ifndef SOAPY_SOURCE_H
#define SOAPY_SOURCE_H

#include <SoapySDR/Device.hpp>

#include "input/iq_source.h"

/** SDR device using SoapySDR. */
class soapy_source : public iq_source
{
public:
    explicit soapy_source(const args &a);
    ~soapy_source();

    void   start();
    void   stop();
    size_t read(cf32 *out, size_t n);
    bool   is_live() const { return true; }

    double set_sample_rate(double rate);
    double get_sample_rate() const;
    SoapySDR::RangeList get_sample_rate_ranges() const;
    void   set_center_freq(double freq);
    double get_center_freq() const;
    range  get_freq_range() const;
    void   set_freq_corr(double ppm);
    double set_bandwidth(double bw);
    double get_bandwidth() const;

    std::vector<std::string> get_antennas() const;
    void   set_antenna(const std::string &antenna);

    std::vector<std::string> get_gain_names() const;
    range  get_gain_range(const std::string &name) const;
    void   set_gain(const std::string &name, double gain);
    double get_gain(const std::string &name) const;
    void   set_gain_mode(bool automatic);
    bool   set_iq_balance_mode(bool automatic);

private:
    double find_sample_rate(double wanted) const;
    double find_bandwidth(double wanted) const;

    SoapySDR::Device *d_dev;
    SoapySDR::Stream *d_stream;
    double d_freq;          // requested frequency
    double d_ppm;           // correction done here, not by the device
    bool   d_auto_bw;
    int    d_overflows;
    int    d_last_error;
};

#endif // SOAPY_SOURCE_H
