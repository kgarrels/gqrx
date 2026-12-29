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
#ifndef UDP_SINK_H
#define UDP_SINK_H

#include <cstdint>
#include <string>
#include <vector>

/*! \brief Send audio as 16 bit samples over UDP. */
class udp_sink
{
public:
    udp_sink();
    ~udp_sink();

    /*! \return false if the host is not known. */
    bool start_streaming(const std::string &host, int port, bool stereo);
    void stop_streaming();
    void process(const float *left, const float *right, size_t n);

private:
    intptr_t d_socket;      /*!< -1 when not streaming. */
    bool     d_stereo;
    std::vector<int16_t> d_packet;
};

#endif // UDP_SINK_H
