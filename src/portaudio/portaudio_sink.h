/* -*- c++ -*- */
/*
 * Gqrx SDR: Software defined radio receiver powered by GNU Radio and Qt
 *           https://gqrx.dk/
 *
 * Copyright 2016 Alexandru Csete OZ9AEC.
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
#ifndef PORTAUDIO_SINK_H
#define PORTAUDIO_SINK_H

#include <atomic>
#include <string>
#include <vector>
#include <portaudio.h>

#include "dsp/core/resampler.h"

/** Two-channel portaudio sink.
 *
 * Audio is buffered between the receiver and the callback from portaudio. The
 * clocks of the SDR and the sound card are never exactly the same, so the
 * audio is resampled slightly to keep the buffer level constant.
 */
class portaudio_sink
{
public:
    /** Create a new audio sink; throws std::runtime_error on errors.
     *  \param device_name The name of the audio device, or empty for default.
     *                     Use "null" for no audio output at all.
     *  \param audio_rate The sample rate of the audio stream.
     */
    portaudio_sink(const std::string &device_name, int audio_rate);
    ~portaudio_sink();
    portaudio_sink(const portaudio_sink &) = delete;
    portaudio_sink &operator=(const portaudio_sink &) = delete;

    bool start();
    void stop();
    void write(const float *left, const float *right, size_t n);

    /** How often the audio output has run out of samples. */
    int underruns() const { return d_underruns; }

private:
    static int callback(const void *in, void *out, unsigned long frames,
                        const PaStreamCallbackTimeInfo *time,
                        PaStreamCallbackFlags flags, void *data);
    void fill(float *out, size_t frames);

    PaStream           *d_stream;
    PaStreamParameters  d_params;
    bool                d_null;
    int                 d_rate;

    /* single producer, single consumer ring buffer of stereo frames */
    std::vector<float>  d_ring;
    size_t              d_size;         // frames, power of two
    std::atomic<size_t> d_written;      // total number of frames
    std::atomic<size_t> d_read;
    std::atomic<size_t> d_target;       // wanted buffer level in frames
    std::atomic<int>    d_underruns;
    bool                d_playing;      // only used in the callback

    resampler<float>    d_rr0;
    resampler<float>    d_rr1;
    double              d_level;        // average buffer level
    std::vector<float>  d_tmp0;
    std::vector<float>  d_tmp1;
};

#endif // PORTAUDIO_SINK_H
