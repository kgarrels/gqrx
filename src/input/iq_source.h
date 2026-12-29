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
#ifndef IQ_SOURCE_H
#define IQ_SOURCE_H

#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <SoapySDR/Types.hpp>

#include "dsp/core/firdes.h"

/** Interface for SDR devices and I/Q files.
 *
 * All methods throw std::runtime_error if something goes wrong. read() is
 * called from its own thread between start() and stop(); the settings can be
 * changed from another thread at the same time, except for the sample rate.
 */
class iq_source
{
public:
    struct range
    {
        double start = 0.0, stop = 0.0, step = 0.0;
    };

    virtual ~iq_source() {}

    virtual void start() = 0;
    virtual void stop() = 0;

    /** Read up to n samples, waiting about 100 ms at most.
     *  \return The number of samples; can be 0.
     */
    virtual size_t read(cf32 *out, size_t n) = 0;

    /** Whether samples get lost when they are not read in time. */
    virtual bool is_live() const { return false; }

    virtual double set_sample_rate(double rate) { return get_sample_rate(); }
    virtual double get_sample_rate() const = 0;

    /** Get the supported sample rates, or an empty list if they are not known. */
    virtual SoapySDR::RangeList get_sample_rate_ranges() const { return {}; }

    virtual void   set_center_freq(double freq) {}
    virtual double get_center_freq() const { return 0.0; }
    /** Get the tuning range; all values are 0 if it is not known. */
    virtual range  get_freq_range() const { return range(); }
    virtual void   set_freq_corr(double ppm) {}

    virtual double set_bandwidth(double bw) { return 0.0; }
    virtual double get_bandwidth() const { return 0.0; }

    virtual std::vector<std::string> get_antennas() const { return {}; }
    virtual void   set_antenna(const std::string &antenna) {}

    virtual std::vector<std::string> get_gain_names() const { return {}; }
    virtual range  get_gain_range(const std::string &name) const { return range(); }
    virtual void   set_gain(const std::string &name, double gain) {}
    virtual double get_gain(const std::string &name) const { return 0.0; }
    virtual void   set_gain_mode(bool automatic) {}

    /** Let the hardware correct the I/Q balance.
     *  \return false if the device is not able to do this.
     */
    virtual bool   set_iq_balance_mode(bool automatic) { return false; }

    /** Go to a sample in a file. \return false if not supported. */
    virtual bool   seek(long sample) { return false; }

    typedef std::map<std::string, std::string> args;

    /** Parse a device string like "rtl=0,bias=1" or "file='a b.raw',rate=1e6".
     *
     * Values can be quoted with ' and can contain characters escaped with \.
     */
    static args parse_args(const std::string &devstr);

    /** Open a device or file. */
    static std::unique_ptr<iq_source> make(const std::string &devstr);

    /** Create a source of silence for when there is no device. */
    static std::unique_ptr<iq_source> make_null();
};

#endif // IQ_SOURCE_H
