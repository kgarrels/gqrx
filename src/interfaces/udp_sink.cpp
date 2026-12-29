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
#include <cmath>
#include <iostream>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <fcntl.h>
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>
#define closesocket close
#endif

#include "interfaces/udp_sink.h"

// nc is used widely for receiving UDP streams and some versions of nc,
// notably on MacOS, use a 1024 byte buffer so we need to make sure we
// don't send packets that are larger than that, otherwise data will be
// lost.
static const size_t PAYLOAD_SAMPLES = 1024 / sizeof(int16_t);

udp_sink::udp_sink()
    : d_socket(-1),
      d_stereo(false)
{
#ifdef _WIN32
    WSADATA data;
    WSAStartup(MAKEWORD(2, 2), &data);
#endif
}

udp_sink::~udp_sink()
{
    stop_streaming();
#ifdef _WIN32
    WSACleanup();
#endif
}

bool udp_sink::start_streaming(const std::string &host, int port, bool stereo)
{
    struct addrinfo hints = {}, *info = nullptr;

    stop_streaming();
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &info) != 0)
    {
        std::cerr << "UDP streaming: unknown host " << host << std::endl;
        return false;
    }

    // prefer IPv4 because most listeners use it
    struct addrinfo *addr = info;
    for (struct addrinfo *a = info; a; a = a->ai_next)
        if (a->ai_family == AF_INET)
        {
            addr = a;
            break;
        }

    intptr_t s = (intptr_t)socket(addr->ai_family, addr->ai_socktype, addr->ai_protocol);
    if (s >= 0 && connect(s, addr->ai_addr, addr->ai_addrlen) != 0)
    {
        closesocket(s);
        s = -1;
    }
    freeaddrinfo(info);
    if (s < 0)
        return false;

#ifdef _WIN32
    u_long nonblocking = 1;
    ioctlsocket(s, FIONBIO, &nonblocking);
#else
    fcntl((int)s, F_SETFL, O_NONBLOCK);
#endif
    d_socket = s;
    d_stereo = stereo;
    d_packet.clear();
    std::cout << "Starting UDP streaming, Host: " << host << ", Port: " << port
              << ", " << (stereo ? "Stereo" : "Mono") << std::endl;
    return true;
}

void udp_sink::stop_streaming()
{
    if (d_socket < 0)
        return;

    // an empty packet marks the end of the stream
    send(d_socket, "", 0, 0);
    closesocket(d_socket);
    d_socket = -1;
    std::cout << "Disconnected UDP streaming" << std::endl;
}

static int16_t to_int16(float x)
{
    return (int16_t)std::lrint(std::min(std::max(x * 32767.0f, -32768.0f), 32767.0f));
}

void udp_sink::process(const float *left, const float *right, size_t n)
{
    if (d_socket < 0)
        return;

    for (size_t i = 0; i < n; i++)
    {
        d_packet.push_back(to_int16(left[i]));
        if (d_stereo)
            d_packet.push_back(to_int16(right[i]));
        if (d_packet.size() >= PAYLOAD_SAMPLES)
        {
            // errors are normal while nobody is listening
            send(d_socket, (const char *)d_packet.data(),
                 d_packet.size() * sizeof(int16_t), 0);
            d_packet.clear();
        }
    }
}
