/* -*- c++ -*- */
/*
 * Gqrx SDR: Software defined radio receiver powered by GNU Radio and Qt
 *           https://gqrx.dk/
 *
 * Copyright 2011-2014 Alexandru Csete OZ9AEC.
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
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>

#include "applications/gqrx/receiver.h"
#include "receivers/nbrx.h"
#include "receivers/wfmrx.h"

#define DEFAULT_AUDIO_GAIN -6.0
#define WAV_FILE_GAIN 0.5
#define TARGET_QUAD_RATE 1e6

/* Limits for the number of samples processed at once */
static const size_t MIN_BLOCK = 64;
static const size_t MAX_BLOCK = 65536;

/**
 * @brief Public constructor.
 * @param input_device Input device specifier.
 * @param audio_device Audio output device specifier, or "null" for no audio.
 */
receiver::receiver(const std::string input_device,
                   const std::string audio_device,
                   unsigned int decimation)
    : d_running(false),
      d_input_rate(96000.0),
      d_audio_rate(48000),
      d_decim(1),
      d_rf_freq(144800000.0),
      d_filter_offset(0.0),
      d_cw_offset(0.0),
      d_iq_rev(false),
      d_dc_cancel(false),
      d_iq_balance(false),
      d_soft_iq_balance(false),
      d_demod(RX_DEMOD_OFF),
      dc_corr(96000.0, 1.0),
      fft_nb(96000.0, 10.f, 8.f),
      iq_fft(DEFAULT_FFT_SIZE, firdes::WIN_HANN),
      audio_fft(DEFAULT_FFT_SIZE, firdes::WIN_HANN),
      ddc(1, 0.0, 96000.0),
      d_stop(false)
{
    if (input_device.empty())
    {
        src = iq_source::make_null();
    }
    else
    {
        input_devstr = input_device;
        src = iq_source::make(input_device);
    }
    if (src->get_sample_rate() > 0.0)
        d_input_rate = src->get_sample_rate();

    rx.reset(new nbrx((float)d_input_rate, (float)d_audio_rate));
    update_rates();
    set_input_decim(decimation);
    set_af_gain(DEFAULT_AUDIO_GAIN);

    try
    {
        open_audio(audio_device);
    }
    catch (std::exception &x)
    {
        std::cerr << x.what() << std::endl;
        open_audio("null");
    }

    set_demod(RX_DEMOD_NFM);
}

receiver::~receiver()
{
    stop();
}

/** Start the receiver. */
void receiver::start()
{
    if (!d_running)
    {
        audio_snk->start();
        start_threads();
        d_running = true;
    }
}

/** Stop the receiver. */
void receiver::stop()
{
    if (d_running)
    {
        stop_threads();
        audio_snk->stop();
        d_running = false;
    }
}

void receiver::start_threads()
{
    src->start();
    d_stop = false;
    // room for half a second
    d_queue.open(std::max((size_t)(d_input_rate / 2), 4 * MAX_BLOCK));
    d_input_thread = std::thread(&receiver::run_input, this);
    d_dsp_thread = std::thread(&receiver::run_dsp, this);
}

void receiver::stop_threads()
{
    d_stop = true;
    d_queue.close();
    if (d_input_thread.joinable())
        d_input_thread.join();
    if (d_dsp_thread.joinable())
        d_dsp_thread.join();
    src->stop();
}

/** Number of samples in about 10 ms, within reasonable limits. */
size_t receiver::block_size() const
{
    return std::min(std::max((size_t)(d_input_rate / 100), MIN_BLOCK), MAX_BLOCK);
}

/** Thread reading samples from the input device. */
void receiver::run_input()
{
    std::vector<cf32> buf(block_size());
    bool live = src->is_live();
    unsigned int lost = 0;

    while (!d_stop)
    {
        size_t n = src->read(buf.data(), buf.size());
        if (n > 0 && d_queue.write(buf.data(), n, !live) < n && !d_stop)
        {
            if (lost++ % 100 == 0)
                std::cerr << "Signal processing is too slow, losing samples" << std::endl;
        }
    }
}

/** Thread doing all signal processing. */
void receiver::run_dsp()
{
    std::vector<cf32> buf(block_size());

    while (d_queue.read(buf.data(), buf.size()) > 0)
    {
        std::lock_guard<std::mutex> lock(d_mutex);
        process(buf.data(), buf.size());
    }
}

/**
 * @brief Process a block of samples from the input device.
 * @param buf The samples; will be modified.
 * @param n Number of samples.
 */
void receiver::process(cf32 *buf, size_t n)
{
    // Pre-processing
    if (input_decim)
    {
        input_decim->process(buf, n, d_decimated);
        buf = d_decimated.data();
        n = d_decimated.size();
        if (n == 0)
            return;
    }

    // We record IQ with minimal pre-processing
    if (iq_sink)
        iq_sink->write(buf, n);

    if (d_soft_iq_balance)
        iq_bal.process(buf, n);
    if (d_iq_rev)
        iq_swap(buf, n);
    if (d_dc_cancel)
        dc_corr.process(buf, n);

    // Visualization; the noise blanker must not change what the receiver gets
    d_fft_in.assign(buf, buf + n);
    fft_nb.process(d_fft_in.data(), n);
    iq_fft.process(d_fft_in.data(), n);

    if (d_demod == RX_DEMOD_OFF)
        return;

    // RX demod chain
    ddc.process(buf, n, d_quad);
    rx->process(d_quad.data(), d_quad.size(), d_left, d_right);
    size_t len = d_left.size();
    if (len == 0)
        return;

    // Recorders and sniffers
    if (wav_sink)
        wav_sink->write(d_left.data(), d_right.data(), len, WAV_FILE_GAIN);
    if (sniffer)
        sniffer->process(d_left.data(), len);

    // Playback replaces the audio from the receiver
    if (wav_src)
        wav_src->read(d_left, d_right, len);

    audio_fft.process(d_left.data(), len);
    audio_udp_sink.process(d_left.data(), d_right.data(), len);

    for (size_t i = 0; i < len; i++)
    {
        d_left[i] *= d_audio_gain;
        d_right[i] *= d_audio_gain;
    }
    audio_snk->write(d_left.data(), d_right.data(), len);
}

/** Tell all parts of the receiver about a new input rate or decimation.
 *
 * The DSP thread must be stopped, or d_mutex locked by the caller.
 */
void receiver::update_rates()
{
    d_decim_rate = d_input_rate / (double)d_decim;
    d_ddc_decim = std::max(1, (int)(d_decim_rate / TARGET_QUAD_RATE));
    d_quad_rate = d_decim_rate / d_ddc_decim;
    iq_bal.set_sample_rate(d_decim_rate);
    dc_corr.set_sample_rate(d_decim_rate);
    fft_nb.set_sample_rate(d_decim_rate);
    ddc.set_decim_and_samp_rate(d_ddc_decim, d_decim_rate);
    rx->set_quad_rate((float)d_quad_rate);
    iq_fft.reset();
}

/**
 * @brief Select new input device.
 * @param device
 *
 * Throws std::runtime_error if the device can not be used.
 */
void receiver::set_input_device(const std::string device)
{
    std::string error;

    if (device.empty())
        return;

    input_devstr = device;

    if (d_running)
        stop_threads();

    // close the old device first, it may be the same one
    src.reset();
    try
    {
        src = iq_source::make(device);
    }
    catch (std::exception &x)
    {
        error = x.what();
        src = iq_source::make_null();
    }

    // the new device does not know about this yet
    if (d_iq_balance)
        d_soft_iq_balance = !src->set_iq_balance_mode(true);

    if (src->get_sample_rate() != 0)
        set_input_rate(src->get_sample_rate());

    if (d_running)
        start_threads();

    if (!error.empty())
        throw std::runtime_error(error);
}

void receiver::open_audio(const std::string &device)
{
    audio_snk.reset();
    audio_snk.reset(new portaudio_sink(device, (int)d_audio_rate));
    output_devstr = device;
}

/**
 * @brief Select new audio output device.
 * @param device
 *
 * Throws std::runtime_error if the device can not be used.
 */
void receiver::set_output_device(const std::string device)
{
    std::lock_guard<std::mutex> lock(d_mutex);

    try
    {
        open_audio(device);
    }
    catch (std::exception &)
    {
        open_audio("null");
        throw;
    }
    if (d_running)
        audio_snk->start();
}

/** Get a list of available antenna connectors. */
std::vector<std::string> receiver::get_antennas(void) const
{
    return src->get_antennas();
}

/** Select antenna connector. */
void receiver::set_antenna(const std::string &antenna)
{
    if (!antenna.empty())
    {
        src->set_antenna(antenna);
    }
}

/**
 * @brief Set new input sample rate.
 * @param rate The desired input rate
 * @return The actual sample rate set or 0 if there was an error with the
 *         device.
 */
double receiver::set_input_rate(double rate)
{
    // some devices can't change the rate while they are running
    bool restart = d_running && d_input_thread.joinable();
    if (restart)
        stop_threads();

    double actual = 0.0;
    try
    {
        actual = src->set_sample_rate(rate);
    }
    catch (std::exception &e)
    {
        std::cerr << e.what() << std::endl;
    }

    if (actual <= 0.0)
    {
        std::cerr << "Failed to set RX input rate to " << rate << std::endl;
        std::cerr << "Your device may not be working properly." << std::endl;
        actual = rate;
    }
    d_input_rate = actual;
    update_rates();

    if (restart)
        start_threads();

    return d_input_rate;
}

/**
 * @brief Get the sample rate ranges supported by the active input device.
 * @return The ranges reported by the device, or an empty list if they are not
 *         known.
 */
SoapySDR::RangeList receiver::get_input_rate_ranges(void) const
{
    try
    {
        return src->get_sample_rate_ranges();
    }
    catch (const std::exception &e)
    {
        std::cerr << "Failed to get sample rate range: " << e.what() << std::endl;
        return {};
    }
}

/** Set input decimation */
unsigned int receiver::set_input_decim(unsigned int decim)
{
    if (decim == d_decim)
        return d_decim;

    std::lock_guard<std::mutex> lock(d_mutex);

    d_decim = std::max(decim, 1u);
    input_decim.reset();
    if (d_decim >= 2)
    {
        try
        {
            input_decim.reset(new fir_decim_cc(d_decim));
        }
        catch (std::range_error &e)
        {
            std::cerr << "Error creating input decimator " << d_decim
                      << ": " << e.what() << std::endl
                      << "Using decimation 1." << std::endl;
            d_decim = 1;
        }
    }
    update_rates();

#ifdef CUSTOM_AIRSPY_KERNELS
    if (input_devstr.find("airspy") != std::string::npos)
        src->set_bandwidth(d_decim_rate);
#endif

    return d_decim;
}

/**
 * @brief Set new analog bandwidth.
 * @param bw The new bandwidth.
 * @return The actual bandwidth.
 */
double receiver::set_analog_bandwidth(double bw)
{
    return src->set_bandwidth(bw);
}

/** Get current analog bandwidth. */
double receiver::get_analog_bandwidth(void) const
{
    return src->get_bandwidth();
}

/** Set I/Q reversed. */
void receiver::set_iq_swap(bool reversed)
{
    std::lock_guard<std::mutex> lock(d_mutex);
    d_iq_rev = reversed;
}

/**
 * @brief Get current I/Q reversed setting.
 * @retval true I/Q swappign is enabled.
 * @retval false I/Q swapping is disabled.
 */
bool receiver::get_iq_swap(void) const
{
    return d_iq_rev;
}

/**
 * @brief Enable/disable automatic DC removal in the I/Q stream.
 * @param enable Whether DC removal should enabled or not.
 */
void receiver::set_dc_cancel(bool enable)
{
    std::lock_guard<std::mutex> lock(d_mutex);
    d_dc_cancel = enable;
}

/**
 * @brief Get auto DC cancel status.
 * @retval true  Automatic DC removal is enabled.
 * @retval false Automatic DC removal is disabled.
 */
bool receiver::get_dc_cancel(void) const
{
    return d_dc_cancel;
}

/**
 * @brief Enable/disable automatic I/Q balance.
 * @param enable Whether automatic I/Q balance should be enabled.
 */
void receiver::set_iq_balance(bool enable)
{
    if (enable == d_iq_balance)
        return;

    d_iq_balance = enable;

    bool in_device = src->set_iq_balance_mode(enable);
    std::lock_guard<std::mutex> lock(d_mutex);
    iq_bal.reset();
    d_soft_iq_balance = enable && !in_device;
}

/**
 * @brief Get auto I/Q balance status.
 * @retval true  Automatic I/Q balance is enabled.
 * @retval false Automatic I/Q balance is disabled.
 */
bool receiver::get_iq_balance(void) const
{
    return d_iq_balance;
}

/**
 * @brief Set RF frequency.
 * @param freq_hz The desired frequency in Hz.
 * @return RX_STATUS_ERROR if an error occurs, e.g. the frequency is out of range.
 * @sa get_rf_freq()
 */
receiver::status receiver::set_rf_freq(double freq_hz)
{
    d_rf_freq = freq_hz;

    src->set_center_freq(d_rf_freq);
    // FIXME: read back frequency?

    return STATUS_OK;
}

/**
 * @brief Get RF frequency.
 * @return The current RF frequency.
 * @sa set_rf_freq()
 */
double receiver::get_rf_freq(void)
{
    d_rf_freq = src->get_center_freq();

    return d_rf_freq;
}

/**
 * @brief Get the RF frequency range of the current input device.
 * @param start The lower limit of the range in Hz.
 * @param stop  The upper limit of the range in Hz.
 * @param step  The frequency step in Hz.
 * @returns STATUS_OK if the range could be retrieved, STATUS_ERROR if an error has occurred.
 */
receiver::status receiver::get_rf_range(double *start, double *stop, double *step)
{
    iq_source::range range = src->get_freq_range();

    if (range.start < range.stop)
    {
        *start = range.start;
        *stop  = range.stop;
        // many drivers do not know the step
        *step  = range.step > 0.0 ? range.step : 1.0;

        return STATUS_OK;
    }

    return STATUS_ERROR;
}

/** Get the names of available gain stages. */
std::vector<std::string> receiver::get_gain_names()
{
    return src->get_gain_names();
}

/**
 * @brief Get gain range for a specific stage.
 * @param[in]  name The name of the gain stage.
 * @param[out] start Lower limit for this gain setting.
 * @param[out] stop  Upper limit for this gain setting.
 * @param[out] step  The resolution for this gain setting.
 *
 * This function returns the range for the requested gain stage.
 */
receiver::status receiver::get_gain_range(std::string &name, double *start,
                                          double *stop, double *step) const
{
    iq_source::range range = src->get_gain_range(name);

    *start = range.start;
    *stop  = range.stop;
    *step  = range.step;

    return STATUS_OK;
}

receiver::status receiver::set_gain(std::string name, double value)
{
    src->set_gain(name, value);

    return STATUS_OK;
}

double receiver::get_gain(std::string name) const
{
    return src->get_gain(name);
}

/**
 * @brief Set RF gain.
 * @param gain_rel The desired relative gain between 0.0 and 1.0 (use -1 for
 *                 AGC where supported).
 * @return RX_STATUS_ERROR if an error occurs, e.g. the gain is out of valid range.
 */
receiver::status receiver::set_auto_gain(bool automatic)
{
    src->set_gain_mode(automatic);

    return STATUS_OK;
}

/**
 * @brief Set filter offset.
 * @param offset_hz The desired filter offset in Hz.
 * @return RX_STATUS_ERROR if the tuning offset is out of range.
 *
 * This method sets a new tuning offset for the receiver. The tuning offset is used
 * to tune within the passband, i.e. select a specific channel within the received
 * spectrum.
 *
 * The valid range for the tuning is +/- 0.5 * the bandwidth although this is just a
 * logical limit.
 *
 * @sa get_filter_offset()
 */
receiver::status receiver::set_filter_offset(double offset_hz)
{
    std::lock_guard<std::mutex> lock(d_mutex);

    d_filter_offset = offset_hz;
    ddc.set_center_freq(d_filter_offset - d_cw_offset);

    return STATUS_OK;
}

/**
 * @brief Get filter offset.
 * @return The current filter offset.
 * @sa set_filter_offset()
 */
double receiver::get_filter_offset(void) const
{
    return d_filter_offset;
}

/* CW offset can serve as a "BFO" if the GUI needs it */
receiver::status receiver::set_cw_offset(double offset_hz)
{
    std::lock_guard<std::mutex> lock(d_mutex);

    d_cw_offset = offset_hz;
    ddc.set_center_freq(d_filter_offset - d_cw_offset);
    rx->set_cw_offset(d_cw_offset);

    return STATUS_OK;
}

double receiver::get_cw_offset(void) const
{
    return d_cw_offset;
}

receiver::status receiver::set_filter(double low, double high, filter_shape shape)
{
    double trans_width;

    if ((low >= high) || (std::abs(high-low) < RX_FILTER_MIN_WIDTH))
        return STATUS_ERROR;

    switch (shape) {

    case FILTER_SHAPE_SOFT:
        trans_width = std::abs(high - low) * 0.5;
        break;

    case FILTER_SHAPE_SHARP:
        trans_width = std::abs(high - low) * 0.1;
        break;

    case FILTER_SHAPE_NORMAL:
    default:
        trans_width = std::abs(high - low) * 0.2;
        break;

    }

    std::lock_guard<std::mutex> lock(d_mutex);
    rx->set_filter(low, high, trans_width);

    return STATUS_OK;
}

receiver::status receiver::set_freq_corr(double ppm)
{
    src->set_freq_corr(ppm);

    return STATUS_OK;
}

/**
 * @brief Get current signal power.
 * @param dbfs Whether to use dbfs or absolute power.
 * @return The current signal power.
 *
 * This method returns the current signal power detected by the receiver. The detector
 * is located after the band pass filter. The full scale is 1.0
 */
float receiver::get_signal_pwr() const
{
    std::lock_guard<std::mutex> lock(d_mutex);
    return rx->get_signal_level();
}

/** Set new FFT size. */
void receiver::set_iq_fft_size(int newsize)
{
    iq_fft.set_fft_size(newsize);
}

unsigned int receiver::iq_fft_size() const
{
    return iq_fft.fft_size();
}

void receiver::set_iq_fft_window(int window_type, bool normalize_energy)
{
    iq_fft.set_window_type(window_type, normalize_energy);
}

/** Get latest baseband FFT data. */
int receiver::get_iq_fft_data(float* fftPoints)
{
    return iq_fft.get_fft_data(fftPoints);
}

unsigned int receiver::audio_fft_size() const
{
    return audio_fft.fft_size();
}

/** Get latest audio FFT data. */
int receiver::get_audio_fft_data(float* fftPoints)
{
    return audio_fft.get_fft_data(fftPoints);
}

receiver::status receiver::set_nb_on(int nbid, bool on)
{
    std::lock_guard<std::mutex> lock(d_mutex);

    if (rx->has_nb())
        rx->set_nb_on(nbid, on);

    if (nbid == 1)
        fft_nb.set_nb1_on(on);
    else
        fft_nb.set_nb2_on(on);

    return STATUS_OK; // FIXME
}

receiver::status receiver::set_nb_threshold(int nbid, float threshold)
{
    std::lock_guard<std::mutex> lock(d_mutex);

    if (rx->has_nb())
        rx->set_nb_threshold(nbid, threshold);

    if (nbid == 1)
        fft_nb.set_threshold1(threshold);
    else
        fft_nb.set_threshold2(threshold);

    return STATUS_OK; // FIXME
}

/**
 * @brief Set squelch level.
 * @param level_db The new level in dBFS.
 */
receiver::status receiver::set_sql_level(double level_db)
{
    std::lock_guard<std::mutex> lock(d_mutex);

    if (rx->has_sql())
        rx->set_sql_level(level_db);

    return STATUS_OK; // FIXME
}

/** Set squelch alpha */
receiver::status receiver::set_sql_alpha(double alpha)
{
    std::lock_guard<std::mutex> lock(d_mutex);

    if (rx->has_sql())
        rx->set_sql_alpha(alpha);

    return STATUS_OK; // FIXME
}

/**
 * @brief Enable/disable receiver AGC.
 *
 * When AGC is disabled a fixed manual gain is used, see set_agc_manual_gain().
 */
receiver::status receiver::set_agc_on(bool agc_on)
{
    std::lock_guard<std::mutex> lock(d_mutex);

    if (rx->has_agc())
        rx->set_agc_on(agc_on);

    return STATUS_OK; // FIXME
}

/** Enable/disable AGC hang. */
receiver::status receiver::set_agc_hang(bool use_hang)
{
    std::lock_guard<std::mutex> lock(d_mutex);

    if (rx->has_agc())
        rx->set_agc_hang(use_hang);

    return STATUS_OK; // FIXME
}

/** Set AGC threshold. */
receiver::status receiver::set_agc_threshold(int threshold)
{
    std::lock_guard<std::mutex> lock(d_mutex);

    if (rx->has_agc())
        rx->set_agc_threshold(threshold);

    return STATUS_OK; // FIXME
}

/** Set AGC slope. */
receiver::status receiver::set_agc_slope(int slope)
{
    std::lock_guard<std::mutex> lock(d_mutex);

    if (rx->has_agc())
        rx->set_agc_slope(slope);

    return STATUS_OK; // FIXME
}

/** Set AGC decay time. */
receiver::status receiver::set_agc_decay(int decay_ms)
{
    std::lock_guard<std::mutex> lock(d_mutex);

    if (rx->has_agc())
        rx->set_agc_decay(decay_ms);

    return STATUS_OK; // FIXME
}

/** Set fixed gain used when AGC is OFF. */
receiver::status receiver::set_agc_manual_gain(int gain)
{
    std::lock_guard<std::mutex> lock(d_mutex);

    if (rx->has_agc())
        rx->set_agc_manual_gain(gain);

    return STATUS_OK; // FIXME
}

receiver::status receiver::set_demod(rx_demod demod, bool force)
{
    if (!force && (demod == d_demod))
        return STATUS_OK;

    std::lock_guard<std::mutex> lock(d_mutex);
    rx_chain chain = RX_CHAIN_NBRX;
    int mode = 0;

    switch (demod)
    {
    case RX_DEMOD_OFF:
        chain = RX_CHAIN_NONE;
        break;

    case RX_DEMOD_NONE:
        mode = nbrx::NBRX_DEMOD_NONE;
        break;

    case RX_DEMOD_AM:
        mode = nbrx::NBRX_DEMOD_AM;
        break;

    case RX_DEMOD_AMSYNC:
        mode = nbrx::NBRX_DEMOD_AMSYNC;
        break;

    case RX_DEMOD_NFM:
        mode = nbrx::NBRX_DEMOD_FM;
        break;

    case RX_DEMOD_SSB:
        mode = nbrx::NBRX_DEMOD_SSB;
        break;

    case RX_DEMOD_WFM_M:
        chain = RX_CHAIN_WFMRX;
        mode = wfmrx::WFMRX_DEMOD_MONO;
        break;

    case RX_DEMOD_WFM_S:
        chain = RX_CHAIN_WFMRX;
        mode = wfmrx::WFMRX_DEMOD_STEREO;
        break;

    case RX_DEMOD_WFM_S_OIRT:
        chain = RX_CHAIN_WFMRX;
        mode = wfmrx::WFMRX_DEMOD_STEREO_UKW;
        break;

    default:
        return STATUS_ERROR;
    }

    if (chain == RX_CHAIN_NBRX && rx->name() != "NBRX")
    {
        rx.reset(new nbrx((float)d_quad_rate, (float)d_audio_rate));
        // the noise blankers of the receiver and the FFT are switched together
        rx->set_nb_on(1, fft_nb.get_nb1_on());
        rx->set_nb_on(2, fft_nb.get_nb2_on());
        rx->set_nb_threshold(1, fft_nb.get_threshold1());
        rx->set_nb_threshold(2, fft_nb.get_threshold2());
    }
    else if (chain == RX_CHAIN_WFMRX && rx->name() != "WFMRX")
        rx.reset(new wfmrx((float)d_quad_rate, (float)d_audio_rate));
    if (chain != RX_CHAIN_NONE)
        rx->set_demod(mode);

    d_demod = demod;

    return STATUS_OK;
}

/**
 * @brief Set maximum deviation of the FM demodulator.
 * @param maxdev_hz The new maximum deviation in Hz.
 */
receiver::status receiver::set_fm_maxdev(float maxdev_hz)
{
    std::lock_guard<std::mutex> lock(d_mutex);

    if (rx->has_fm())
        rx->set_fm_maxdev(maxdev_hz);

    return STATUS_OK;
}

receiver::status receiver::set_fm_deemph(double tau)
{
    std::lock_guard<std::mutex> lock(d_mutex);

    if (rx->has_fm())
        rx->set_fm_deemph(tau);

    return STATUS_OK;
}

receiver::status receiver::set_am_dcr(bool enabled)
{
    std::lock_guard<std::mutex> lock(d_mutex);

    if (rx->has_am())
        rx->set_am_dcr(enabled);

    return STATUS_OK;
}

receiver::status receiver::set_amsync_dcr(bool enabled)
{
    std::lock_guard<std::mutex> lock(d_mutex);

    if (rx->has_amsync())
        rx->set_amsync_dcr(enabled);

    return STATUS_OK;
}

receiver::status receiver::set_amsync_pll_bw(float pll_bw)
{
    std::lock_guard<std::mutex> lock(d_mutex);

    if (rx->has_amsync())
        rx->set_amsync_pll_bw(pll_bw);

    return STATUS_OK;
}

receiver::status receiver::set_af_gain(float gain_db)
{
    std::lock_guard<std::mutex> lock(d_mutex);

    /* convert dB to factor */
    d_audio_gain = powf(10.0f, gain_db / 20.0f);

    return STATUS_OK;
}


/**
 * @brief Start WAV file recorder.
 * @param filename The filename where to record.
 */
receiver::status receiver::start_audio_recording(const std::string filename)
{
    if (wav_sink)
    {
        /* error - we are already recording */
        std::cout << "ERROR: Can not start audio recorder (already recording)" << std::endl;

        return STATUS_ERROR;
    }
    if (!d_running)
    {
        /* receiver is not running */
        std::cout << "Can not start audio recorder (receiver not running)" << std::endl;

        return STATUS_ERROR;
    }

    try
    {
        std::unique_ptr<wav_writer> writer(new wav_writer(filename, (unsigned int)d_audio_rate));
        std::lock_guard<std::mutex> lock(d_mutex);
        wav_sink = std::move(writer);
    }
    catch (std::runtime_error &e)
    {
        std::cout << "Error opening " << filename << ": " << e.what() << std::endl;
        return STATUS_ERROR;
    }

    std::cout << "Recording audio to " << filename << std::endl;

    return STATUS_OK;
}

/** Stop WAV file recorder. */
receiver::status receiver::stop_audio_recording()
{
    if (!wav_sink)
    {
        /* error: we are not recording */
        std::cout << "ERROR: Can not stop audio recorder (not recording)" << std::endl;

        return STATUS_ERROR;
    }

    std::lock_guard<std::mutex> lock(d_mutex);
    wav_sink.reset();
    std::cout << "Audio recorder stopped" << std::endl;

    return STATUS_OK;
}

/** Start audio playback. Only stereo files with the audio rate are supported. */
receiver::status receiver::start_audio_playback(const std::string filename)
{
    if (!d_running)
    {
        /* receiver is not running */
        std::cout << "Can not start audio playback (receiver not running)" << std::endl;

        return STATUS_ERROR;
    }

    try
    {
        std::unique_ptr<wav_reader> reader(new wav_reader(filename, (unsigned int)d_audio_rate));
        std::lock_guard<std::mutex> lock(d_mutex);
        wav_src = std::move(reader);
    }
    catch (std::runtime_error &e)
    {
        std::cout << "Error loading " << filename << ": " << e.what() << std::endl;
        return STATUS_ERROR;
    }

    std::cout << "Playing audio from " << filename << std::endl;

    return STATUS_OK;
}

/** Stop audio playback. */
receiver::status receiver::stop_audio_playback()
{
    std::lock_guard<std::mutex> lock(d_mutex);
    wav_src.reset();

    return STATUS_OK;
}

/** Start UDP streaming of audio. */
receiver::status receiver::start_udp_streaming(const std::string host, int port, bool stereo)
{
    std::lock_guard<std::mutex> lock(d_mutex);
    return audio_udp_sink.start_streaming(host, port, stereo) ? STATUS_OK : STATUS_ERROR;
}

/** Stop UDP streaming of audio. */
receiver::status receiver::stop_udp_streaming()
{
    std::lock_guard<std::mutex> lock(d_mutex);
    audio_udp_sink.stop_streaming();
    return STATUS_OK;
}

/**
 * @brief Start I/Q data recorder.
 * @param filename The filename where to record.
 */
receiver::status receiver::start_iq_recording(const std::string filename)
{
    if (iq_sink)
    {
        std::cout << __func__ << ": already recording" << std::endl;
        return STATUS_ERROR;
    }

    try
    {
        std::unique_ptr<iq_recorder> recorder(new iq_recorder(filename));
        std::lock_guard<std::mutex> lock(d_mutex);
        iq_sink = std::move(recorder);
    }
    catch (std::runtime_error &e)
    {
        std::cout << __func__ << ": couldn't open I/Q file" << std::endl;
        return STATUS_ERROR;
    }

    return STATUS_OK;
}

/** Stop I/Q data recorder. */
receiver::status receiver::stop_iq_recording()
{
    std::unique_ptr<iq_recorder> recorder;
    {
        std::lock_guard<std::mutex> lock(d_mutex);
        recorder = std::move(iq_sink);
    }

    // the file is completed when the recorder goes out of scope
    return recorder ? STATUS_OK : STATUS_ERROR;
}

/**
 * @brief Seek to position in IQ file source.
 * @param pos Sample offset from the beginning of the file.
 */
receiver::status receiver::seek_iq_file(long pos)
{
    return src->seek(pos) ? STATUS_OK : STATUS_ERROR;
}

/**
 * @brief Start data sniffer.
 * @param samprate The sample rate wanted by the decoder.
 * @param buffsize The buffer that should be used in the sniffer.
 * @return STATUS_OK if the sniffer was started, STATUS_ERROR if the sniffer is already in use.
 */
receiver::status receiver::start_sniffer(unsigned int samprate, int buffsize)
{
    if (sniffer)
        return STATUS_ERROR;

    std::lock_guard<std::mutex> lock(d_mutex);
    sniffer.reset(new sniffer_f((double)samprate / d_audio_rate, buffsize));

    return STATUS_OK;
}

/**
 * @brief Stop data sniffer.
 * @return STATUS_ERROR i the sniffer is not currently active.
 */
receiver::status receiver::stop_sniffer()
{
    if (!sniffer)
        return STATUS_ERROR;

    std::lock_guard<std::mutex> lock(d_mutex);
    sniffer.reset();

    return STATUS_OK;
}

/** Get sniffer data. */
void receiver::get_sniffer_data(float * outbuff, unsigned int &num)
{
    if (sniffer)
        sniffer->get_samples(outbuff, num);
    else
        num = 0;
}

void receiver::get_rds_data(std::string &outbuff, int &num)
{
    // the base class does nothing if there is no RDS decoder
    num = -1;
    rx->get_rds_data(outbuff, num);
}

void receiver::start_rds_decoder(void)
{
    std::lock_guard<std::mutex> lock(d_mutex);
    rx->start_rds_decoder();
}

void receiver::stop_rds_decoder(void)
{
    std::lock_guard<std::mutex> lock(d_mutex);
    rx->stop_rds_decoder();
}

bool receiver::is_rds_decoder_active(void) const
{
    return rx->is_rds_decoder_active();
}

void receiver::reset_rds_parser(void)
{
    std::lock_guard<std::mutex> lock(d_mutex);
    rx->reset_rds_parser();
}

std::string receiver::escape_filename(std::string filename)
{
    std::stringstream ss1;
    std::stringstream ss2;

    ss1 << std::quoted(filename, '\'', '\\');
    ss2 << std::quoted(ss1.str(), '\'', '\\');
    return ss2.str();
}
