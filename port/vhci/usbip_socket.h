/*
 * Copyright (c) 2026, sakumisu
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef USBIP_SOCKET_H
#define USBIP_SOCKET_H

#include <stdint.h>

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>

typedef SOCKET usbip_socket_t;
#define USBIP_INVALID_SOCKET INVALID_SOCKET
#define USBIP_SEND_FLAGS     0
#define usbip_socket_close   closesocket
#define usbip_now()          ((uint32_t)GetTickCount64())
#define usbip_pending()      (WSAGetLastError() == WSAEWOULDBLOCK)
#define usbip_would_block()  usbip_pending()

#elif defined(__linux__)
#include <arpa/inet.h>
#include <errno.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

typedef int usbip_socket_t;
#define USBIP_INVALID_SOCKET (-1)
#define USBIP_SEND_FLAGS     MSG_NOSIGNAL
#define usbip_socket_close   close
#define usbip_pending()      (errno == EINPROGRESS)
#define usbip_would_block()  (errno == EWOULDBLOCK || errno == EAGAIN)

static inline uint32_t usbip_now(void)
{
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)ts.tv_sec * 1000U + ts.tv_nsec / 1000000U;
}

#else
#include "lwip/inet.h"
#include "lwip/sockets.h"
#include "lwip/sys.h"
#include "lwip/errno.h"

typedef int usbip_socket_t;
#define USBIP_INVALID_SOCKET (-1)
#define USBIP_SEND_FLAGS     0
#define usbip_socket_close   lwip_close
#define usbip_now            sys_now
#define usbip_pending()      (errno == EINPROGRESS)
#define usbip_would_block()  (errno == EWOULDBLOCK || errno == EAGAIN)
#endif

#if defined(_WIN32) || defined(__linux__)
#define usbip_socket         socket
#define usbip_socket_connect connect
#define usbip_select         select
#define usbip_getsockopt     getsockopt
#define usbip_htons          htons
#define usbip_inet_pton      inet_pton
#define usbip_socket_recv    recv
#define usbip_socket_send    send
#define usbip_thread_init()  ((void)0)
#define usbip_thread_cleanup() ((void)0)
#else
#define usbip_socket         lwip_socket
#define usbip_socket_connect lwip_connect
#define usbip_select         lwip_select
#define usbip_getsockopt     lwip_getsockopt
#define usbip_htons          lwip_htons
#define usbip_inet_pton      lwip_inet_pton
#define usbip_socket_recv    lwip_recv
#define usbip_socket_send    lwip_send
#define usbip_thread_init    lwip_socket_thread_init
#define usbip_thread_cleanup lwip_socket_thread_cleanup
#endif

static inline int usbip_nonblocking(usbip_socket_t sock)
{
#if defined(_WIN32)
    u_long enabled = 1;
    return ioctlsocket(sock, FIONBIO, &enabled);
#elif defined(__linux__)
    int enabled = 1;
    return ioctl(sock, FIONBIO, &enabled);
#else
    int enabled = 1;
    return lwip_ioctl(sock, FIONBIO, &enabled);
#endif
}

#endif /* USBIP_SOCKET_H */
