/*
 * OpenKal - an open source KalOnline client and server.
 * Copyright (C) 2026 OpenKal contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <cerrno>
#include <cstddef>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOGDI
#define NOGDI
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <afunix.h>
// windows.h macros that collide with OpenKal identifiers.
#undef SendMessage
#undef GetMessage
#undef CreateEvent
#undef DELETE
#undef near
#undef far
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif
#ifndef SHUT_RDWR
#define SHUT_RDWR SD_BOTH
#endif
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif

/** Socket calls with POSIX conventions: int descriptors, -1 on failure and the reason in errno. */
namespace openkal::server::net {
#if defined(_WIN32)
    using Length = int;

    inline void start() {
        static const int result = [] {
            WSADATA data;
            return ::WSAStartup(MAKEWORD(2, 2), &data);
        }();
        (void) result;
    }

    template <class Result> int checked(Result result) {
        if (result != static_cast<Result>(SOCKET_ERROR)) {
            return static_cast<int>(result);
        }
        switch (::WSAGetLastError()) {
        case WSAEWOULDBLOCK:
            errno = EWOULDBLOCK;
            break;
        case WSAEINPROGRESS:
            errno = EINPROGRESS;
            break;
        case WSAEINTR:
            errno = EINTR;
            break;
        case WSAECONNRESET:
            errno = ECONNRESET;
            break;
        case WSAECONNREFUSED:
            errno = ECONNREFUSED;
            break;
        case WSAEADDRINUSE:
            errno = EADDRINUSE;
            break;
        default:
            errno = EIO;
            break;
        }
        return -1;
    }

    inline int socket(int family, int type, int protocol) {
        start();
        return checked(::socket(family, type, protocol));
    }
    inline int close(int fd) {
        return checked(::closesocket(static_cast<SOCKET>(fd)));
    }
    inline int shutdown(int fd, int how) {
        return checked(::shutdown(static_cast<SOCKET>(fd), how));
    }
    inline int send(int fd, const void* data, std::size_t size, int flags) {
        return checked(::send(static_cast<SOCKET>(fd),
                              static_cast<const char*>(data),
                              static_cast<int>(size),
                              flags));
    }
    inline int recv(int fd, void* data, std::size_t size, int flags) {
        return checked(::recv(
            static_cast<SOCKET>(fd), static_cast<char*>(data), static_cast<int>(size), flags));
    }
    inline int poll(pollfd* entries, std::size_t count, int timeout) {
        return checked(::WSAPoll(entries, static_cast<ULONG>(count), timeout));
    }
    inline int accept(int fd, sockaddr* address, Length* length) {
        return checked(::accept(static_cast<SOCKET>(fd), address, length));
    }
    inline int bind(int fd, const sockaddr* address, Length length) {
        return checked(::bind(static_cast<SOCKET>(fd), address, length));
    }
    inline int listen(int fd, int backlog) {
        return checked(::listen(static_cast<SOCKET>(fd), backlog));
    }
    /** A pending non-blocking connect reports EINPROGRESS, as on POSIX. */
    inline int connect(int fd, const sockaddr* address, Length length) {
        const int result = checked(::connect(static_cast<SOCKET>(fd), address, length));
        if (result != 0 && errno == EWOULDBLOCK) {
            errno = EINPROGRESS;
        }
        return result;
    }
    inline int setsockopt(int fd, int level, int name, const void* value, Length length) {
        return checked(::setsockopt(
            static_cast<SOCKET>(fd), level, name, static_cast<const char*>(value), length));
    }
    inline int getsockopt(int fd, int level, int name, void* value, Length* length) {
        return checked(
            ::getsockopt(static_cast<SOCKET>(fd), level, name, static_cast<char*>(value), length));
    }
    inline bool set_nonblock(int fd) {
        u_long enabled = 1;
        return ::ioctlsocket(static_cast<SOCKET>(fd), FIONBIO, &enabled) == 0;
    }
#else
    using Length = socklen_t;

    using ::accept;
    using ::bind;
    using ::close;
    using ::connect;
    using ::getsockopt;
    using ::listen;
    using ::recv;
    using ::send;
    using ::setsockopt;
    using ::shutdown;
    using ::socket;

    inline int poll(pollfd* entries, std::size_t count, int timeout) {
        return ::poll(entries, static_cast<nfds_t>(count), timeout);
    }
    inline bool set_nonblock(int fd) {
        const int flags = ::fcntl(fd, F_GETFL, 0);
        return flags >= 0 && ::fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0;
    }
#endif
}  // namespace openkal::server::net
