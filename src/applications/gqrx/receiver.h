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
#ifndef RECEIVER_H
#define RECEIVER_H

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "applications/gqrx/sample_queue.h"
#include "dsp/correct_iq_cc.h"
#include "dsp/downconverter.h"
#include "dsp/filter/fir_decim.h"
#include "dsp/rx_fft.h"
#include "dsp/rx_noise_blanker_cc.h"
#include "dsp/rx_filter.h"
#include "dsp/sniffer_f.h"
#include "input/iq_source.h"
#include "interfaces/iq_recorder.h"
#include "interfaces/udp_sink.h"
#include "interfaces/wav_file.h"
#include "portaudio/portaudio_sink.h"
#include "receivers/receiver_base.h"

/**
 * @defgroup DSP Digital signal processing library
 */

/**
 * @brief Top-level receiver class.
 * @ingroup DSP
 *
 * Front-ends should only control the receiver through the interface provided
 * by this class. All methods must be called from the same thread.
 *
 * While the receiver is running, one thread reads samples from the input device
 * into a queue, and a second thread does all signal processing. The latter holds
 * d_mutex while it processes a block of about 10 ms, so settings can be changed
 * safely between two blocks.
 */
class receiver
{

public:

    /** Flag used to indicate success or failure of an operation */
    enum status {
        STATUS_OK    = 0, /*!< Operation was successful. */
        STATUS_ERROR = 1  /*!< There was an error. */
    };

    /** Available demodulators. */
    enum rx_demod {
        RX_DEMOD_OFF   = 0,  /*!< No receiver. */
        RX_DEMOD_NONE  = 1,  /*!< No demod. Raw I/Q to audio. */
        RX_DEMOD_AM    = 2,  /*!< Amplitude modulation. */
        RX_DEMOD_NFM   = 3,  /*!< Frequency modulation. */
        RX_DEMOD_WFM_M = 4,  /*!< Frequency modulation (wide, mono). */
        RX_DEMOD_WFM_S = 5,  /*!< Frequency modulation (wide, stereo). */
        RX_DEMOD_WFM_S_OIRT = 6,  /*!< Frequency modulation (wide, stereo oirt). */
        RX_DEMOD_SSB   = 7,  /*!< Single Side Band. */
        RX_DEMOD_AMSYNC = 8  /*!< Amplitude modulation (synchronous demod). */
    };

    /** Supported receiver types. */
    enum rx_chain {
        RX_CHAIN_NONE  = 0,   /*!< No receiver, just spectrum analyzer. */
        RX_CHAIN_NBRX  = 1,   /*!< Narrow band receiver (AM, FM, SSB). */
        RX_CHAIN_WFMRX = 2    /*!< Wide band FM receiver (for broadcast). */
    };

    /** Filter shape (convenience wrappers for "transition width"). */
    enum filter_shape {
        FILTER_SHAPE_SOFT = 0,   /*!< Soft: Transition band is TBD of width. */
        FILTER_SHAPE_NORMAL = 1, /*!< Normal: Transition band is TBD of width. */
        FILTER_SHAPE_SHARP = 2   /*!< Sharp: Transition band is TBD of width. */
    };

    static const unsigned int DEFAULT_FFT_SIZE = 8192;

    receiver(const std::string input_device="",
             const std::string audio_device="",
             unsigned int decimation=1);
    ~receiver();

    void        start();
    void        stop();
    void        set_input_device(const std::string device);
    void        set_output_device(const std::string device);

    std::vector<std::string> get_antennas(void) const;
    void        set_antenna(const std::string &antenna);

    double      set_input_rate(double rate);
    double      get_input_rate(void) const { return d_input_rate; }
    const std::string &get_input_device(void) const { return input_devstr; }
    SoapySDR::RangeList get_input_rate_ranges(void) const;

    unsigned int    set_input_decim(unsigned int decim);
    unsigned int    get_input_decim(void) const { return d_decim; }

    double      get_quad_rate(void) const {
        return d_input_rate / (double)d_decim;
    }

    double      set_analog_bandwidth(double bw);
    double      get_analog_bandwidth(void) const;

    void        set_iq_swap(bool reversed);
    bool        get_iq_swap(void) const;

    void        set_dc_cancel(bool enable);
    bool        get_dc_cancel(void) const;

    void        set_iq_balance(bool enable);
    bool        get_iq_balance(void) const;

    status      set_rf_freq(double freq_hz);
    double      get_rf_freq(void);
    status      get_rf_range(double *start, double *stop, double *step);

    std::vector<std::string>    get_gain_names();
    status      get_gain_range(std::string &name, double *start, double *stop,
                               double *step) const;
    status      set_auto_gain(bool automatic);
    status      set_gain(std::string name, double value);
    double      get_gain(std::string name) const;

    status      set_filter_offset(double offset_hz);
    double      get_filter_offset(void) const;
    status      set_cw_offset(double offset_hz);
    double      get_cw_offset(void) const;
    status      set_filter(double low, double high, filter_shape shape);
    status      set_freq_corr(double ppm);
    float       get_signal_pwr() const;
    void        set_iq_fft_size(int newsize);
    unsigned int iq_fft_size(void) const;
    void        set_iq_fft_window(int window_type, bool normalize_energy);
    int         get_iq_fft_data(float* fftPoints);
    int         get_audio_fft_data(float* fftPoints);
    unsigned int audio_fft_size(void) const;

    /* Noise blanker */
    status      set_nb_on(int nbid, bool on);
    status      set_nb_threshold(int nbid, float threshold);

    /* Squelch parameter */
    status      set_sql_level(double level_db);
    status      set_sql_alpha(double alpha);

    /* AGC */
    status      set_agc_on(bool agc_on);
    status      set_agc_hang(bool use_hang);
    status      set_agc_threshold(int threshold);
    status      set_agc_slope(int slope);
    status      set_agc_decay(int decay_ms);
    status      set_agc_manual_gain(int gain);

    status      set_demod(rx_demod demod, bool force=false);

    /* FM parameters */
    status      set_fm_maxdev(float maxdev_hz);
    status      set_fm_deemph(double tau);

    /* AM parameters */
    status      set_am_dcr(bool enabled);

    /* AM-Sync parameters */
    status      set_amsync_dcr(bool enabled);
    status      set_amsync_pll_bw(float pll_bw);

    /* Audio parameters */
    status      set_af_gain(float gain_db);
    status      start_audio_recording(const std::string filename);
    status      stop_audio_recording();
    status      start_audio_playback(const std::string filename);
    status      stop_audio_playback();

    status      start_udp_streaming(const std::string host, int port, bool stereo);
    status      stop_udp_streaming();

    /* I/Q recording and playback */
    status      start_iq_recording(const std::string filename);
    status      stop_iq_recording();
    status      seek_iq_file(long pos);

    /* sample sniffer */
    status      start_sniffer(unsigned int samplrate, int buffsize);
    status      stop_sniffer();
    void        get_sniffer_data(float * outbuff, unsigned int &num);

    bool        is_recording_audio(void) const { return wav_sink != nullptr; }
    bool        is_snifffer_active(void) const { return sniffer != nullptr; }

    /* rds functions */
    void        get_rds_data(std::string &outbuff, int &num);
    void        start_rds_decoder(void);
    void        stop_rds_decoder();
    bool        is_rds_decoder_active(void) const;
    void        reset_rds_parser(void);

    /* utility functions */
    static std::string escape_filename(std::string filename);

private:
    void        open_audio(const std::string &device);
    void        update_rates();
    void        start_threads();
    void        stop_threads();
    size_t      block_size() const;
    void        run_input();
    void        run_dsp();
    void        process(cf32 *buf, size_t n);

private:
    bool        d_running;          /*!< Whether receiver is running or not. */
    double      d_input_rate;       /*!< Input sample rate. */
    double      d_decim_rate;       /*!< Rate after decimation (input_rate / decim) */
    double      d_quad_rate;        /*!< Quadrature rate (after down-conversion) */
    double      d_audio_rate;       /*!< Audio output rate. */
    unsigned int    d_decim;        /*!< input decimation. */
    unsigned int    d_ddc_decim;    /*!< Down-conversion decimation. */
    double      d_rf_freq;          /*!< Current RF frequency. */
    double      d_filter_offset;    /*!< Current filter offset */
    double      d_cw_offset;        /*!< CW offset */
    float       d_audio_gain;       /*!< Audio gain factor. */
    bool        d_iq_rev;           /*!< Whether I/Q is reversed or not. */
    bool        d_dc_cancel;        /*!< Enable automatic DC removal. */
    bool        d_iq_balance;       /*!< Enable automatic IQ balance. */
    bool        d_soft_iq_balance;  /*!< IQ balance is not done by the device. */

    std::string input_devstr;  /*!< Current input device string. */
    std::string output_devstr; /*!< Current output device string. */

    rx_demod    d_demod;       /*!< Current demodulator. */

    std::unique_ptr<iq_source>          src;            /*!< I/Q source. */
    std::unique_ptr<fir_decim_cc>       input_decim;    /*!< Input decimator. */
    std::unique_ptr<receiver_base_cf>   rx;             /*!< receiver. */

    iq_balance_cc       iq_bal;     /*!< I/Q balance correction. */
    dc_corr_cc          dc_corr;    /*!< DC corrector. */
    rx_nb_cc            fft_nb;     /*!< Noise blanker for the baseband FFT. */
    rx_fft_c            iq_fft;     /*!< Baseband FFT. */
    rx_fft_f            audio_fft;  /*!< Audio FFT. */
    downconverter_cc    ddc;        /*!< Digital down-converter for demod chain. */

    std::unique_ptr<iq_recorder>    iq_sink;    /*!< I/Q file recorder. */
    std::unique_ptr<wav_writer>     wav_sink;   /*!< WAV file for recording. */
    std::unique_ptr<wav_reader>     wav_src;    /*!< WAV file for playback. */
    std::unique_ptr<sniffer_f>      sniffer;    /*!< Audio for data decoders. */
    std::unique_ptr<portaudio_sink> audio_snk;  /*!< Audio output. */
    udp_sink                        audio_udp_sink; /*!< Audio over the network. */

    mutable std::mutex  d_mutex;    /*!< Protects everything used in process(). */
    std::thread         d_input_thread;
    std::thread         d_dsp_thread;
    std::atomic<bool>   d_stop;     /*!< Asks the threads to finish. */
    sample_queue        d_queue;    /*!< Samples from the input device. */

    std::vector<cf32>   d_decimated;
    std::vector<cf32>   d_fft_in;
    std::vector<cf32>   d_quad;
    std::vector<float>  d_left;
    std::vector<float>  d_right;
};

#endif // RECEIVER_H
