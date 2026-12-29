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
#include <iostream>
#include <stdexcept>

#include "portaudio/device_list.h"
#include "portaudio/portaudio_sink.h"

portaudio_sink::portaudio_sink(const std::string &device_name, int audio_rate)
    : d_stream(nullptr),
      d_params(),
      d_null(device_name == "null"),
      d_rate(audio_rate),
      d_size(65536),
      d_written(0),
      d_read(0),
      d_target((size_t)audio_rate / 10),
      d_underruns(0),
      d_playing(false),
      d_rr0(1.0),
      d_rr1(1.0),
      d_level((double)audio_rate / 10)
{
    d_ring.resize(2 * d_size);
    if (d_null)
        return;

    portaudio_device_list devices;
    PaDeviceIndex idx = devices.get_output_device_index(device_name);
    if (idx == -1)
        idx = Pa_GetDefaultOutputDevice();

    const PaDeviceInfo *info = idx == paNoDevice ? nullptr : Pa_GetDeviceInfo(idx);
    if (!info)
        throw std::runtime_error("No audio output device found");

    d_params.device = idx;
    d_params.channelCount = 2;
    d_params.sampleFormat = paFloat32;
    d_params.suggestedLatency = info->defaultHighOutputLatency;
    d_params.hostApiSpecificStreamInfo = nullptr;
}

portaudio_sink::~portaudio_sink()
{
    stop();
}

bool portaudio_sink::start()
{
    if (d_null || d_stream)
        return true;

    d_written = 0;
    d_read = 0;
    d_playing = false;
    d_level = (double)d_target;

    PaError err = Pa_OpenStream(&d_stream, nullptr, &d_params, d_rate,
                                paFramesPerBufferUnspecified, paNoFlag,
                                callback, this);
    if (err == paNoError)
    {
        err = Pa_StartStream(d_stream);
        if (err != paNoError)
            Pa_CloseStream(d_stream);
    }
    if (err != paNoError)
    {
        d_stream = nullptr;
        std::cerr << "Failed to start audio stream: " << Pa_GetErrorText(err) << std::endl;
        return false;
    }
    return true;
}

void portaudio_sink::stop()
{
    if (!d_stream)
        return;
    Pa_AbortStream(d_stream);
    Pa_CloseStream(d_stream);
    d_stream = nullptr;
}

void portaudio_sink::write(const float *left, const float *right, size_t n)
{
    if (!d_stream || n == 0)
        return;

    // adjust the rate by up to 0.1% to compensate for clock differences
    size_t level = d_written - d_read;
    d_level += 0.01 * ((double)level - d_level);
    double error = (d_level - (double)d_target) / d_rate;   // in seconds
    double rate = 1.0 - std::min(std::max(0.01 * error, -1e-3), 1e-3);
    d_rr0.adjust_rate(rate);
    d_rr1.adjust_rate(rate);
    d_rr0.process(left, n, d_tmp0);
    d_rr1.process(right, n, d_tmp1);

    size_t pos = d_written;
    size_t count = std::min(d_tmp0.size(), d_size - level);
    for (size_t i = 0; i < count; i++)
    {
        size_t idx = 2 * ((pos + i) & (d_size - 1));
        d_ring[idx] = d_tmp0[i];
        d_ring[idx + 1] = d_tmp1[i];
    }
    d_written = pos + count;
}

int portaudio_sink::callback(const void *, void *out, unsigned long frames,
                             const PaStreamCallbackTimeInfo *,
                             PaStreamCallbackFlags, void *data)
{
    static_cast<portaudio_sink *>(data)->fill((float *)out, frames);
    return paContinue;
}

void portaudio_sink::fill(float *out, size_t frames)
{
    size_t pos = d_read;
    size_t level = d_written - pos;

    // fill the buffer before playing
    if (!d_playing && level >= d_target)
        d_playing = true;

    size_t count = d_playing ? std::min(frames, level) : 0;
    for (size_t i = 0; i < count; i++)
    {
        size_t idx = 2 * ((pos + i) & (d_size - 1));
        out[2 * i] = d_ring[idx];
        out[2 * i + 1] = d_ring[idx + 1];
    }
    std::fill(out + 2 * count, out + 2 * frames, 0.0f);
    d_read = pos + count;

    if (d_playing && count < frames)
    {
        // use a larger buffer from now on
        d_playing = false;
        d_underruns++;
        d_target = std::min((size_t)d_target * 3 / 2, d_size / 2);
    }
}
