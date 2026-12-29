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
#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <thread>
#include <SoapySDR/Errors.hpp>
#include <SoapySDR/Formats.hpp>

#include "input/soapy_source.h"

static const int RX = SOAPY_SDR_RX;
static const size_t CHAN = 0;

/* Device names used by gr-osmosdr, for existing configurations */
static const struct
{
    const char *key;
    const char *driver;
} drivers[] = {
    {"rtl", "rtlsdr"},
    {"hackrf", "hackrf"},
    {"airspy", "airspy"},
    {"airspyhf", "airspyhf"},
    {"bladerf", "bladerf"},
    {"uhd", "uhd"},
    {"lime", "lime"},
    {"plutosdr", "plutosdr"},
    {"redpitaya", "redpitaya"},
    {"sdrplay", "sdrplay"},
    {"netsdr", "netsdr"},
    {"sdr-ip", "netsdr"},
    {"sdr-iq", "netsdr"},
    {"cloudiq", "netsdr"},
};

/** Replace a gr-osmosdr device name by a SoapySDR driver name.
 *  \return The value of the argument, e.g. "0" for "rtl=0".
 */
static std::string translate_device_name(SoapySDR::Kwargs &args)
{
    std::string id;

    if (args.count("driver"))
        return id;

    for (auto &d : drivers)
    {
        auto it = args.find(d.key);
        if (it != args.end())
        {
            id = it->second;
            args.erase(it);
            args["driver"] = d.driver;
            break;
        }
    }
    return id;
}

/** Find a device by its index or a part of its serial number. */
static SoapySDR::Kwargs find_device(const std::string &driver, const std::string &id)
{
    SoapySDR::KwargsList found = SoapySDR::Device::enumerate("driver=" + driver);
    bool is_index = id.size() < 3 && id.find_first_not_of("0123456789") == std::string::npos;

    for (size_t i = 0; i < found.size(); i++)
    {
        if (is_index ? i == std::stoul(id)
                     : found[i]["serial"].find(id) != std::string::npos)
            return found[i];
    }
    throw std::runtime_error("Device " + id + " with driver " + driver + " not found");
}

static SoapySDR::Device *open_device(SoapySDR::Kwargs args)
{
    if (args.count("rtl_tcp") || args.count("fcd"))
        throw std::runtime_error("This type of device is not supported. "
                                 "Please use a SoapySDR driver, e.g. soapy=0,driver=remote");

    args.erase("soapy");
    std::string id = translate_device_name(args);
    if (!id.empty())
    {
        SoapySDR::Kwargs found = find_device(args["driver"], id);
        args.insert(found.begin(), found.end());
    }

    SoapySDR::Device *dev = SoapySDR::Device::make(args);
    if (!dev)
        throw std::runtime_error("Could not open the device");
    return dev;
}

/** Apply settings known by gr-osmosdr, e.g. "bias=1". */
static void apply_settings(SoapySDR::Device *dev, const iq_source::args &args)
{
    auto write_flag = [&](const char *name, const char *setting) {
        auto it = args.find(name);
        if (it != args.end())
            dev->writeSetting(setting, it->second != "0" && it->second != "false" ? "true" : "false");
    };

    write_flag("bias", "biastee");
    write_flag("offset_tune", "offset_tune");
    if (args.count("direct_samp"))
        dev->writeSetting("direct_samp", args.at("direct_samp"));
}

soapy_source::soapy_source(const args &a)
    : d_dev(open_device(a)),
      d_stream(nullptr),
      d_freq(0.0),
      d_ppm(0.0),
      d_auto_bw(false),
      d_overflows(0),
      d_last_error(0)
{
    apply_settings(d_dev, a);
}

soapy_source::~soapy_source()
{
    try
    {
        stop();
    }
    catch (std::exception &)
    {
    }
    SoapySDR::Device::unmake(d_dev);
}

void soapy_source::start()
{
    if (d_stream)
        return;
    d_stream = d_dev->setupStream(RX, SOAPY_SDR_CF32);
    int ret = d_dev->activateStream(d_stream);
    if (ret != 0)
    {
        d_dev->closeStream(d_stream);
        d_stream = nullptr;
        throw std::runtime_error(std::string("Could not start the device: ") + SoapySDR::errToStr(ret));
    }
}

void soapy_source::stop()
{
    if (!d_stream)
        return;
    d_dev->deactivateStream(d_stream);
    d_dev->closeStream(d_stream);
    d_stream = nullptr;
}

size_t soapy_source::read(cf32 *out, size_t n)
{
    void *buffs[] = {out};
    int flags = 0;
    long long time_ns = 0;

    int ret = d_dev->readStream(d_stream, buffs, n, flags, time_ns, 100000);
    if (ret >= 0)
    {
        d_last_error = 0;
        return (size_t)ret;
    }
    if (ret == SOAPY_SDR_OVERFLOW)
    {
        if (d_overflows++ % 100 == 0)
            std::cerr << "SDR device overflow, count: " << d_overflows << std::endl;
        return 0;
    }
    if (ret != SOAPY_SDR_TIMEOUT)
    {
        if (ret != d_last_error)
            std::cerr << "Error reading from SDR device: " << SoapySDR::errToStr(ret) << std::endl;
        d_last_error = ret;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return 0;
}

double soapy_source::set_sample_rate(double rate)
{
    double supported = find_sample_rate(rate);
    if (std::abs(supported - rate) >= 1.0)
        std::cerr << "The device does not support a sample rate of " << rate
                  << ", using " << supported << " instead." << std::endl;

    d_dev->setSampleRate(RX, CHAN, supported);
    if (d_auto_bw)
        set_bandwidth(0);
    return get_sample_rate();
}

/** Find the supported rate that is closest to the wanted one.
 *
 * This is also needed for the initial rate reported by some drivers, e.g.
 * SoapyAirspy reports 3 Msps even if the device is an R2.
 */
double soapy_source::find_sample_rate(double wanted) const
{
    double best = wanted;
    double best_distance = std::numeric_limits<double>::infinity();

    for (auto &r : get_sample_rate_ranges())
    {
        double rate = std::min(std::max(wanted, r.minimum()), r.maximum());
        double distance = std::abs(rate - wanted);
        if (distance < best_distance)
        {
            best = rate;
            best_distance = distance;
        }
    }
    return best;
}

SoapySDR::RangeList soapy_source::get_sample_rate_ranges() const
{
    return d_dev->getSampleRateRange(RX, CHAN);
}

double soapy_source::get_sample_rate() const
{
    return d_dev->getSampleRate(RX, CHAN);
}

void soapy_source::set_center_freq(double freq)
{
    d_freq = freq;
    d_dev->setFrequency(RX, CHAN, freq * (1.0 + d_ppm * 1e-6));
}

double soapy_source::get_center_freq() const
{
    return d_dev->getFrequency(RX, CHAN) / (1.0 + d_ppm * 1e-6);
}

iq_source::range soapy_source::get_freq_range() const
{
    range r;
    SoapySDR::RangeList list = d_dev->getFrequencyRange(RX, CHAN);

    if (!list.empty())
    {
        r.start = list.front().minimum();
        r.stop = list.front().maximum();
        r.step = list.front().step();
        for (auto &l : list)
        {
            r.start = std::min(r.start, l.minimum());
            r.stop = std::max(r.stop, l.maximum());
        }
    }
    return r;
}

void soapy_source::set_freq_corr(double ppm)
{
    if (d_dev->hasFrequencyCorrection(RX, CHAN))
    {
        d_dev->setFrequencyCorrection(RX, CHAN, ppm);
        return;
    }
    d_ppm = ppm;
    if (d_freq != 0.0)
        set_center_freq(d_freq);
}

double soapy_source::set_bandwidth(double bw)
{
    d_auto_bw = bw <= 0.0;
    if (d_auto_bw)
        bw = find_bandwidth(0.8 * get_sample_rate());
    if (bw > 0.0)
        d_dev->setBandwidth(RX, CHAN, bw);
    return get_bandwidth();
}

/** Find the narrowest filter with at least the given bandwidth, or return 0. */
double soapy_source::find_bandwidth(double wanted) const
{
    double best = 0.0;

    for (auto &r : d_dev->getBandwidthRange(RX, CHAN))
    {
        double bw = std::max(wanted, r.minimum());
        if (bw <= r.maximum() && (best == 0.0 || bw < best))
            best = bw;
    }
    return best;
}

double soapy_source::get_bandwidth() const
{
    return d_dev->getBandwidth(RX, CHAN);
}

std::vector<std::string> soapy_source::get_antennas() const
{
    return d_dev->listAntennas(RX, CHAN);
}

void soapy_source::set_antenna(const std::string &antenna)
{
    d_dev->setAntenna(RX, CHAN, antenna);
}

std::vector<std::string> soapy_source::get_gain_names() const
{
    return d_dev->listGains(RX, CHAN);
}

iq_source::range soapy_source::get_gain_range(const std::string &name) const
{
    SoapySDR::Range g = d_dev->getGainRange(RX, CHAN, name);
    range r;
    r.start = g.minimum();
    r.stop = g.maximum();
    // many drivers do not know the step
    r.step = g.step() > 0.0 ? g.step() : 0.1;
    return r;
}

void soapy_source::set_gain(const std::string &name, double gain)
{
    d_dev->setGain(RX, CHAN, name, gain);
}

double soapy_source::get_gain(const std::string &name) const
{
    return d_dev->getGain(RX, CHAN, name);
}

void soapy_source::set_gain_mode(bool automatic)
{
    if (d_dev->hasGainMode(RX, CHAN))
        d_dev->setGainMode(RX, CHAN, automatic);
}

bool soapy_source::set_iq_balance_mode(bool automatic)
{
    if (!d_dev->hasIQBalanceMode(RX, CHAN))
        return false;
    d_dev->setIQBalanceMode(RX, CHAN, automatic);
    return true;
}
