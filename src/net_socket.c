#include "net_socket.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>

/* ------------------------------------------------------------------------- */
/* Platform-specific includes and definitions                                */
/* ------------------------------------------------------------------------- */

#if defined(_WIN32)
    #pragma comment(lib, "ws2_32.lib")
    typedef int socklen_t;
    #define NET_CLOSESOCKET closesocket
    #define NET_IOCTL ioctlsocket
    #define NET_GET_ERROR() WSAGetLastError()
    #define NET_SET_ERROR(e) WSASetLastError(e)
    #define NET_EWOULDBLOCK WSAEWOULDBLOCK
    #define NET_EINPROGRESS WSAEINPROGRESS
    #define NET_EALREADY WSAEALREADY
    #define NET_EISCONN WSAEISCONN
    #define NET_ENOTCONN WSAENOTCONN
    #define NET_ECONNREFUSED WSAECONNREFUSED
    #define NET_ETIMEDOUT WSAETIMEDOUT
    #define NET_EHOSTUNREACH WSAEHOSTUNREACH
    #define NET_ENETUNREACH WSAENETUNREACH
    #define NET_EADDRINUSE WSAEADDRINUSE
    #define NET_ECONNRESET WSAECONNRESET
    #define NET_EPIPE WSAECONNRESET
    #define NET_EINVAL WSAEINVAL
    #define NET_ENOMEM WSAENOBUFS
    #define NET_EAGAIN WSAEWOULDBLOCK
    #define NET_EWOULDBLOCK WSAEWOULDBLOCK
    #define MSG_NOSIGNAL 0
    #define SHUT_RD SD_RECEIVE
    #define SHUT_WR SD_SEND
    #define SHUT_RDWR SD_BOTH
#else
    #define NET_CLOSESOCKET close
    #define NET_IOCTL ioctl
    #define NET_GET_ERROR() errno
    #define NET_SET_ERROR(e) (errno = (e))
    #define NET_EWOULDBLOCK EWOULDBLOCK
    #define NET_EINPROGRESS EINPROGRESS
    #define NET_EALREADY EALREADY
    #define NET_EISCONN EISCONN
    #define NET_ENOTCONN ENOTCONN
    #define NET_ECONNREFUSED ECONNREFUSED
    #define NET_ETIMEDOUT ETIMEDOUT
    #define NET_EHOSTUNREACH EHOSTUNREACH
    #define NET_ENETUNREACH ENETUNREACH
    #define NET_EADDRINUSE EADDRINUSE
    #define NET_ECONNRESET ECONNRESET
    #define NET_EPIPE EPIPE
    #define NET_EINVAL EINVAL
    #define NET_ENOMEM ENOMEM
    #define NET_EAGAIN EAGAIN
#endif

/* ------------------------------------------------------------------------- */
/* Internal socket structure                                                 */
/* ------------------------------------------------------------------------- */

struct NetSocket {
    NetSocketHandle handle;
    NetSocketConfig config;
    bool connected;
    bool connect_in_progress;
    int last_error;
    char error_buffer[256];
};

/* ------------------------------------------------------------------------- */
/* Default configuration                                                     */
/* ------------------------------------------------------------------------- */

const NetSocketConfig NET_SOCKET_DEFAULT_CONFIG = {
    .nonblocking = true,
    .tcp_nodelay = true,
    .reuse_addr = true,
    .connect_timeout_ms = 10000,  /* 10 seconds */
    .send_timeout_ms = 5000,      /* 5 seconds */
    .recv_timeout_ms = 5000,      /* 5 seconds */
    .send_buffer_size = 0,
    .recv_buffer_size = 0
};

/* ------------------------------------------------------------------------- */
/* Error handling                                                            */
/* ------------------------------------------------------------------------- */

static void net_socket_set_error(NetSocket* socket, int error_code, const char* fmt, ...)
{
    if (!socket) return;

    socket->last_error = error_code;

    if (fmt) {
        va_list args;
        va_start(args, fmt);
        vsnprintf(socket->error_buffer, sizeof(socket->error_buffer), fmt, args);
        va_end(args);
    } else {
        /* Get system error message */
#if defined(_WIN32)
        FormatMessageA(
            FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
            NULL,
            error_code,
            MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
            socket->error_buffer,
            sizeof(socket->error_buffer),
            NULL
        );
#else
        strerror_r(error_code, socket->error_buffer, sizeof(socket->error_buffer));
#endif
    }
}

static int net_socket_map_error(int platform_error)
{
    switch (platform_error) {
        case 0: return NET_SOCKET_OK;
        case NET_EWOULDBLOCK:
        case NET_EAGAIN: return NET_SOCKET_EAGAIN;
        case NET_EINPROGRESS: return NET_SOCKET_EINPROGRESS;
        case NET_EALREADY: return NET_SOCKET_EALREADY;
        case NET_EISCONN: return NET_SOCKET_EISCONN;
        case NET_ENOTCONN: return NET_SOCKET_ENOTCONN;
        case NET_ECONNREFUSED: return NET_SOCKET_ECONNREFUSED;
        case NET_ETIMEDOUT: return NET_SOCKET_ETIMEDOUT;
        case NET_EHOSTUNREACH: return NET_SOCKET_EHOSTUNREACH;
        case NET_ENETUNREACH: return NET_SOCKET_ENETUNREACH;
        case NET_EADDRINUSE: return NET_SOCKET_EADDRINUSE;
        case NET_ECONNRESET: return NET_SOCKET_ECONNRESET;
        case NET_EPIPE: return NET_SOCKET_EPIPE;
        case NET_EINVAL: return NET_SOCKET_EINVAL;
        case NET_ENOMEM: return NET_SOCKET_ENOMEM;
        default: return NET_SOCKET_ERROR;
    }
}

/* ------------------------------------------------------------------------- */
/* Subsystem initialization                                                  */
/* ------------------------------------------------------------------------- */

#if defined(_WIN32)
static bool g_winsock_initialized = false;

int net_socket_init_subsystem(void)
{
    if (g_winsock_initialized) return 0;

    WSADATA wsa_data;
    int result = WSAStartup(MAKEWORD(2, 2), &wsa_data);
    if (result != 0) {
        return NET_SOCKET_ERROR;
    }
    g_winsock_initialized = true;
    return 0;
}

void net_socket_cleanup_subsystem(void)
{
    if (g_winsock_initialized) {
        WSACleanup();
        g_winsock_initialized = false;
    }
}
#else
int net_socket_init_subsystem(void) { return 0; }
void net_socket_cleanup_subsystem(void) {}
#endif

/* ------------------------------------------------------------------------- */
/* Socket creation and configuration                                         */
/* ------------------------------------------------------------------------- */

static int net_socket_apply_options(NetSocket* socket)
{
    NetSocketHandle handle = socket->handle;
    const NetSocketConfig* cfg = &socket->config;

    /* Non-blocking mode */
    if (cfg->nonblocking) {
#if defined(_WIN32)
        u_long mode = 1;
        if (NET_IOCTL(handle, FIONBIO, &mode) != 0) {
            return -1;
        }
#else
        int flags = fcntl(handle, F_GETFL, 0);
        if (flags < 0 || fcntl(handle, F_SETFL, flags | O_NONBLOCK) < 0) {
            return -1;
        }
#endif
    }

    /* TCP_NODELAY */
    if (cfg->tcp_nodelay) {
        int optval = 1;
        if (setsockopt(handle, IPPROTO_TCP, TCP_NODELAY, (const char*)&optval, sizeof(optval)) != 0) {
            return -1;
        }
    }

    /* SO_REUSEADDR */
    if (cfg->reuse_addr) {
        int optval = 1;
        if (setsockopt(handle, SOL_SOCKET, SO_REUSEADDR, (const char*)&optval, sizeof(optval)) != 0) {
            return -1;
        }
    }

    /* Send buffer size */
    if (cfg->send_buffer_size > 0) {
        int optval = cfg->send_buffer_size;
        setsockopt(handle, SOL_SOCKET, SO_SNDBUF, (const char*)&optval, sizeof(optval));
    }

    /* Receive buffer size */
    if (cfg->recv_buffer_size > 0) {
        int optval = cfg->recv_buffer_size;
        setsockopt(handle, SOL_SOCKET, SO_RCVBUF, (const char*)&optval, sizeof(optval));
    }

    /* Send timeout */
    if (cfg->send_timeout_ms > 0) {
#if defined(_WIN32)
        DWORD timeout = (DWORD)cfg->send_timeout_ms;
        setsockopt(handle, SOL_SOCKET, SO_SNDTIMEO, (const char*)&timeout, sizeof(timeout));
#else
        struct timeval tv = { .tv_sec = cfg->send_timeout_ms / 1000, .tv_usec = (cfg->send_timeout_ms % 1000) * 1000 };
        setsockopt(handle, SOL_SOCKET, SO_SNDTIMEO, (const char*)&tv, sizeof(tv));
#endif
    }

    /* Receive timeout */
    if (cfg->recv_timeout_ms > 0) {
#if defined(_WIN32)
        DWORD timeout = (DWORD)cfg->recv_timeout_ms;
        setsockopt(handle, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout));
#else
        struct timeval tv = { .tv_sec = cfg->recv_timeout_ms / 1000, .tv_usec = (cfg->recv_timeout_ms % 1000) * 1000 };
        setsockopt(handle, SOL_SOCKET, SO_RCVTIMEO, (const char*)&tv, sizeof(tv));
#endif
    }

    return 0;
}

int net_socket_create(const NetSocketConfig* config, NetSocket** out_socket)
{
    if (!out_socket) return NET_SOCKET_EINVAL;

    NetSocketConfig cfg = config ? *config : NET_SOCKET_DEFAULT_CONFIG;

    NetSocket* socket = calloc(1, sizeof(NetSocket));
    if (!socket) {
        return NET_SOCKET_ENOMEM;
    }

    socket->config = cfg;
    socket->handle = NET_SOCKET_INVALID;
    socket->connected = false;
    socket->connect_in_progress = false;
    socket->last_error = 0;

    /* Create socket handle */
    socket->handle = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (socket->handle == NET_SOCKET_INVALID) {
        int err = NET_GET_ERROR();
        net_socket_set_error(socket, err, "Failed to create socket");
        free(socket);
        return net_socket_map_error(err);
    }

    /* Apply options */
    if (net_socket_apply_options(socket) != 0) {
        int err = NET_GET_ERROR();
        net_socket_set_error(socket, err, "Failed to set socket options");
        NET_CLOSESOCKET(socket->handle);
        free(socket);
        return net_socket_map_error(err);
    }

    *out_socket = socket;
    return NET_SOCKET_OK;
}

void net_socket_destroy(NetSocket* socket)
{
    if (!socket) return;

    if (socket->handle != NET_SOCKET_INVALID) {
        NET_CLOSESOCKET(socket->handle);
        socket->handle = NET_SOCKET_INVALID;
    }
    socket->connected = false;
    socket->connect_in_progress = false;
    free(socket);
}

/* ------------------------------------------------------------------------- */
/* Address resolution and connection                                         */
/* ------------------------------------------------------------------------- */

static int net_socket_connect_internal(NetSocket* socket, const struct sockaddr* addr, socklen_t addrlen)
{
    if (!socket) return NET_SOCKET_EINVAL;
    if (socket->connected) return NET_SOCKET_EISCONN;

    socket->connect_in_progress = true;

    int result = connect(socket->handle, addr, addrlen);
    int err = (result == 0) ? 0 : NET_GET_ERROR();

    if (result == 0) {
        /* Connected immediately (unlikely for non-blocking) */
        socket->connected = true;
        socket->connect_in_progress = false;
        return NET_SOCKET_OK;
    }

    if (err == NET_EINPROGRESS || err == NET_EWOULDBLOCK) {
        /* Connection in progress - non-blocking */
        socket->connect_in_progress = true;
        return NET_SOCKET_EINPROGRESS;
    }

    if (err == NET_EISCONN) {
        socket->connected = true;
        socket->connect_in_progress = false;
        return NET_SOCKET_OK;
    }

    if (err == NET_EALREADY) {
        return NET_SOCKET_EALREADY;
    }

    /* Other error */
    socket->connect_in_progress = false;
    net_socket_set_error(socket, err, "Connect failed");
    return net_socket_map_error(err);
}

static int net_socket_wait_connect(NetSocket* socket, int timeout_ms)
{
    if (!socket->connect_in_progress) {
        return socket->connected ? NET_SOCKET_OK : NET_SOCKET_ENOTCONN;
    }

    fd_set write_fds, except_fds;
    FD_ZERO(&write_fds);
    FD_ZERO(&except_fds);
    FD_SET(socket->handle, &write_fds);
    FD_SET(socket->handle, &except_fds);

    struct timeval tv;
    struct timeval* ptv = NULL;
    if (timeout_ms > 0) {
        tv.tv_sec = timeout_ms / 1000;
        tv.tv_usec = (timeout_ms % 1000) * 1000;
        ptv = &tv;
    }

    int result = select((int)socket->handle + 1, NULL, &write_fds, &except_fds, ptv);
    int err = (result > 0) ? 0 : NET_GET_ERROR();

    if (result <= 0) {
        if (err == NET_EINTR) return NET_SOCKET_EAGAIN;
        if (result == 0) return NET_SOCKET_ETIMEDOUT;
        net_socket_set_error(socket, err, "Select failed during connect");
        socket->connect_in_progress = false;
        return net_socket_map_error(err);
    }

    if (FD_ISSET(socket->handle, &except_fds)) {
        /* Get socket error */
        int sock_err = 0;
        socklen_t sock_err_len = sizeof(sock_err);
        getsockopt(socket->handle, SOL_SOCKET, SO_ERROR, (char*)&sock_err, &sock_err_len);
        net_socket_set_error(socket, sock_err, "Connect failed (exception)");
        socket->connect_in_progress = false;
        return net_socket_map_error(sock_err);
    }

    if (FD_ISSET(socket->handle, &write_fds)) {
        /* Connection succeeded */
        socket->connected = true;
        socket->connect_in_progress = false;
        return NET_SOCKET_OK;
    }

    return NET_SOCKET_EAGAIN;
}

int net_socket_connect(NetSocket* socket, const char* hostname, uint16_t port)
{
    if (!socket || !hostname) return NET_SOCKET_EINVAL;

    struct addrinfo hints = {0}, *res = NULL, *rp = NULL;
    hints.ai_family = AF_UNSPEC;    /* Allow IPv4 or IPv6 */
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    hints.ai_flags = AI_ADDRCONFIG;

    char port_str[16];
    snprintf(port_str, sizeof(port_str), "%u", port);

    int gai_result = getaddrinfo(hostname, port_str, &hints, &res);
    if (gai_result != 0) {
        net_socket_set_error(socket, gai_result, "DNS resolution failed for %s: %s", hostname, gai_strerror(gai_result));
        return NET_SOCKET_ERROR;
    }

    int result = NET_SOCKET_ERROR;
    int last_err = 0;

    for (rp = res; rp != NULL; rp = rp->ai_next) {
        result = net_socket_connect_internal(socket, rp->ai_addr, (socklen_t)rp->ai_addrlen);
        if (result == NET_SOCKET_OK || result == NET_SOCKET_EINPROGRESS) {
            /* Wait for connection if non-blocking */
            if (result == NET_SOCKET_EINPROGRESS) {
                result = net_socket_wait_connect(socket, socket->config.connect_timeout_ms);
            }
            if (result == NET_SOCKET_OK) {
                break;
            }
        }
        last_err = socket->last_error;
    }

    freeaddrinfo(res);

    if (result != NET_SOCKET_OK) {
        if (last_err != 0) {
            net_socket_set_error(socket, last_err, "Failed to connect to %s:%u", hostname, port);
        }
    }

    return result;
}

int net_socket_connect_endpoint(NetSocket* socket, const NetEndpoint* endpoint)
{
    if (!socket || !endpoint) return NET_SOCKET_EINVAL;

    struct sockaddr_storage addr = {0};
    socklen_t addrlen = 0;

    if (endpoint->family == NET_AF_INET) {
        struct sockaddr_in* in4 = (struct sockaddr_in*)&addr;
        in4->sin_family = AF_INET;
        in4->sin_port = endpoint->v4.port;
        in4->sin_addr.s_addr = endpoint->v4.addr;
        addrlen = sizeof(struct sockaddr_in);
    } else if (endpoint->family == NET_AF_INET6) {
        struct sockaddr_in6* in6 = (struct sockaddr_in6*)&addr;
        in6->sin6_family = AF_INET6;
        in6->sin6_port = endpoint->v6.port;
        memcpy(&in6->sin6_addr, endpoint->v6.addr, 16);
        in6->sin6_scope_id = endpoint->v6.scope_id;
        addrlen = sizeof(struct sockaddr_in6);
    } else {
        return NET_SOCKET_EINVAL;
    }

    int result = net_socket_connect_internal(socket, (struct sockaddr*)&addr, addrlen);
    if (result == NET_SOCKET_EINPROGRESS) {
        result = net_socket_wait_connect(socket, socket->config.connect_timeout_ms);
    }
    return result;
}

/* ------------------------------------------------------------------------- */
/* Connection state                                                          */
/* ------------------------------------------------------------------------- */

bool net_socket_is_connected(const NetSocket* socket)
{
    return socket && socket->connected;
}

int net_socket_get_local_endpoint(const NetSocket* socket, NetEndpoint* out_endpoint)
{
    if (!socket || !out_endpoint || !socket->connected) return NET_SOCKET_ENOTCONN;

    struct sockaddr_storage addr = {0};
    socklen_t addrlen = sizeof(addr);

    if (getsockname(socket->handle, (struct sockaddr*)&addr, &addrlen) != 0) {
        return net_socket_map_error(NET_GET_ERROR());
    }

    if (addr.ss_family == AF_INET) {
        struct sockaddr_in* in4 = (struct sockaddr_in*)&addr;
        out_endpoint->family = NET_AF_INET;
        out_endpoint->v4.addr = in4->sin_addr.s_addr;
        out_endpoint->v4.port = in4->sin_port;
        return NET_SOCKET_OK;
    } else if (addr.ss_family == AF_INET6) {
        struct sockaddr_in6* in6 = (struct sockaddr_in6*)&addr;
        out_endpoint->family = NET_AF_INET6;
        memcpy(out_endpoint->v6.addr, &in6->sin6_addr, 16);
        out_endpoint->v6.port = in6->sin6_port;
        out_endpoint->v6.scope_id = in6->sin6_scope_id;
        return NET_SOCKET_OK;
    }

    return NET_SOCKET_EINVAL;
}

int net_socket_get_remote_endpoint(const NetSocket* socket, NetEndpoint* out_endpoint)
{
    if (!socket || !out_endpoint || !socket->connected) return NET_SOCKET_ENOTCONN;

    struct sockaddr_storage addr = {0};
    socklen_t addrlen = sizeof(addr);

    if (getpeername(socket->handle, (struct sockaddr*)&addr, &addrlen) != 0) {
        return net_socket_map_error(NET_GET_ERROR());
    }

    if (addr.ss_family == AF_INET) {
        struct sockaddr_in* in4 = (struct sockaddr_in*)&addr;
        out_endpoint->family = NET_AF_INET;
        out_endpoint->v4.addr = in4->sin_addr.s_addr;
        out_endpoint->v4.port = in4->sin_port;
        return NET_SOCKET_OK;
    } else if (addr.ss_family == AF_INET6) {
        struct sockaddr_in6* in6 = (struct sockaddr_in6*)&addr;
        out_endpoint->family = NET_AF_INET6;
        memcpy(out_endpoint->v6.addr, &in6->sin6_addr, 16);
        out_endpoint->v6.port = in6->sin6_port;
        out_endpoint->v6.scope_id = in6->sin6_scope_id;
        return NET_SOCKET_OK;
    }

    return NET_SOCKET_EINVAL;
}

/* ------------------------------------------------------------------------- */
/* Send/Receive                                                              */
/* ------------------------------------------------------------------------- */

int net_socket_send(NetSocket* socket, const void* data, size_t len, size_t* out_bytes_sent)
{
    if (!socket || !data || len == 0) return NET_SOCKET_EINVAL;
    if (!socket->connected) return NET_SOCKET_ENOTCONN;

    const char* buf = (const char*)data;
    size_t total_sent = 0;

    while (total_sent < len) {
        int sent = send(socket->handle, buf + total_sent, (int)(len - total_sent), MSG_NOSIGNAL);
        int err = (sent >= 0) ? 0 : NET_GET_ERROR();

        if (sent > 0) {
            total_sent += (size_t)sent;
            continue;
        }

        if (err == NET_EWOULDBLOCK || err == NET_EAGAIN) {
            if (out_bytes_sent) *out_bytes_sent = total_sent;
            return (total_sent > 0) ? NET_SOCKET_OK : NET_SOCKET_EAGAIN;
        }

        if (err == NET_EINTR) continue;

        if (err == NET_EPIPE || err == NET_ECONNRESET) {
            socket->connected = false;
        }

        net_socket_set_error(socket, err, "Send failed");
        if (out_bytes_sent) *out_bytes_sent = total_sent;
        return net_socket_map_error(err);
    }

    if (out_bytes_sent) *out_bytes_sent = total_sent;
    return NET_SOCKET_OK;
}

int net_socket_send_all(NetSocket* socket, const void* data, size_t len)
{
    if (!socket || !data) return NET_SOCKET_EINVAL;

    size_t total_sent = 0;
    while (total_sent < len) {
        size_t sent = 0;
        int result = net_socket_send(socket, (const char*)data + total_sent, len - total_sent, &sent);
        total_sent += sent;

        if (result != NET_SOCKET_OK) {
            if (result == NET_SOCKET_EAGAIN) continue;
            return result;
        }
    }
    return NET_SOCKET_OK;
}

int net_socket_recv(NetSocket* socket, void* buffer, size_t len, size_t* out_bytes_received)
{
    if (!socket || !buffer || len == 0) return NET_SOCKET_EINVAL;
    if (!socket->connected) return NET_SOCKET_ENOTCONN;

    int received = recv(socket->handle, (char*)buffer, (int)len, 0);
    int err = (received >= 0) ? 0 : NET_GET_ERROR();

    if (received > 0) {
        if (out_bytes_received) *out_bytes_received = (size_t)received;
        return NET_SOCKET_OK;
    }

    if (received == 0) {
        /* Peer closed connection */
        socket->connected = false;
        if (out_bytes_received) *out_bytes_received = 0;
        return NET_SOCKET_EOF;
    }

    if (err == NET_EWOULDBLOCK || err == NET_EAGAIN) {
        if (out_bytes_received) *out_bytes_received = 0;
        return NET_SOCKET_EAGAIN;
    }

    if (err == NET_EINTR) {
        if (out_bytes_received) *out_bytes_received = 0;
        return NET_SOCKET_EAGAIN;
    }

    if (err == NET_ECONNRESET || err == NET_EPIPE) {
        socket->connected = false;
    }

    net_socket_set_error(socket, err, "Receive failed");
    if (out_bytes_received) *out_bytes_received = 0;
    return net_socket_map_error(err);
}

int net_socket_recv_all(NetSocket* socket, void* buffer, size_t len)
{
    if (!socket || !buffer) return NET_SOCKET_EINVAL;

    size_t total_received = 0;
    while (total_received < len) {
        size_t received = 0;
        int result = net_socket_recv(socket, (char*)buffer + total_received, len - total_received, &received);
        total_received += received;

        if (result == NET_SOCKET_EOF) {
            return (total_received > 0) ? NET_SOCKET_OK : NET_SOCKET_EOF;
        }
        if (result == NET_SOCKET_EAGAIN) continue;
        if (result != NET_SOCKET_OK) return result;
    }
    return NET_SOCKET_OK;
}

int net_socket_peek(NetSocket* socket, void* buffer, size_t len, size_t* out_bytes_available)
{
    if (!socket || !buffer || len == 0) return NET_SOCKET_EINVAL;
    if (!socket->connected) return NET_SOCKET_ENOTCONN;

    int received = recv(socket->handle, (char*)buffer, (int)len, MSG_PEEK);
    int err = (received >= 0) ? 0 : NET_GET_ERROR();

    if (received > 0) {
        if (out_bytes_available) *out_bytes_available = (size_t)received;
        return NET_SOCKET_OK;
    }

    if (received == 0) {
        socket->connected = false;
        if (out_bytes_available) *out_bytes_available = 0;
        return NET_SOCKET_EOF;
    }

    if (err == NET_EWOULDBLOCK || err == NET_EAGAIN) {
        if (out_bytes_available) *out_bytes_available = 0;
        return NET_SOCKET_EAGAIN;
    }

    net_socket_set_error(socket, err, "Peek failed");
    if (out_bytes_available) *out_bytes_available = 0;
    return net_socket_map_error(err);
}

int net_socket_bytes_available(const NetSocket* socket, size_t* out_bytes_available)
{
    if (!socket || !out_bytes_available) return NET_SOCKET_EINVAL;
    if (!socket->connected) return NET_SOCKET_ENOTCONN;

#if defined(_WIN32)
    u_long avail = 0;
    if (NET_IOCTL(socket->handle, FIONREAD, &avail) != 0) {
        return net_socket_map_error(NET_GET_ERROR());
    }
    *out_bytes_available = (size_t)avail;
#else
    int avail = 0;
    if (ioctl(socket->handle, FIONREAD, &avail) < 0) {
        return net_socket_map_error(errno);
    }
    *out_bytes_available = (size_t)avail;
#endif
    return NET_SOCKET_OK;
}

/* ------------------------------------------------------------------------- */
/* Shutdown and close                                                        */
/* ------------------------------------------------------------------------- */

int net_socket_shutdown(NetSocket* socket)
{
    if (!socket || !socket->connected) return NET_SOCKET_ENOTCONN;

    if (shutdown(socket->handle, SHUT_WR) != 0) {
        return net_socket_map_error(NET_GET_ERROR());
    }
    return NET_SOCKET_OK;
}

int net_socket_close(NetSocket* socket)
{
    if (!socket) return NET_SOCKET_EINVAL;

    if (socket->handle != NET_SOCKET_INVALID) {
        NET_CLOSESOCKET(socket->handle);
        socket->handle = NET_SOCKET_INVALID;
    }
    socket->connected = false;
    socket->connect_in_progress = false;
    return NET_SOCKET_OK;
}

/* ------------------------------------------------------------------------- */
/* Error handling                                                            */
/* ------------------------------------------------------------------------- */

int net_socket_get_error(const NetSocket* socket)
{
    return socket ? socket->last_error : NET_SOCKET_EINVAL;
}

const char* net_socket_get_error_string(const NetSocket* socket)
{
    return socket ? socket->error_buffer : "Invalid socket";
}

/* ------------------------------------------------------------------------- */
/* Socket option setters                                                     */
/* ------------------------------------------------------------------------- */

int net_socket_set_nonblocking(NetSocket* socket, bool nonblocking)
{
    if (!socket) return NET_SOCKET_EINVAL;

    socket->config.nonblocking = nonblocking;

#if defined(_WIN32)
    u_long mode = nonblocking ? 1 : 0;
    if (NET_IOCTL(socket->handle, FIONBIO, &mode) != 0) {
        return net_socket_map_error(NET_GET_ERROR());
    }
#else
    int flags = fcntl(socket->handle, F_GETFL, 0);
    if (flags < 0) return net_socket_map_error(errno);
    if (nonblocking) flags |= O_NONBLOCK;
    else flags &= ~O_NONBLOCK;
    if (fcntl(socket->handle, F_SETFL, flags) < 0) {
        return net_socket_map_error(errno);
    }
#endif
    return NET_SOCKET_OK;
}

int net_socket_set_send_timeout(NetSocket* socket, int timeout_ms)
{
    if (!socket) return NET_SOCKET_EINVAL;

    socket->config.send_timeout_ms = timeout_ms;

#if defined(_WIN32)
    DWORD timeout = (DWORD)timeout_ms;
    if (setsockopt(socket->handle, SOL_SOCKET, SO_SNDTIMEO, (const char*)&timeout, sizeof(timeout)) != 0) {
        return net_socket_map_error(NET_GET_ERROR());
    }
#else
    struct timeval tv = { .tv_sec = timeout_ms / 1000, .tv_usec = (timeout_ms % 1000) * 1000 };
    if (setsockopt(socket->handle, SOL_SOCKET, SO_SNDTIMEO, (const char*)&tv, sizeof(tv)) != 0) {
        return net_socket_map_error(errno);
    }
#endif
    return NET_SOCKET_OK;
}

int net_socket_set_recv_timeout(NetSocket* socket, int timeout_ms)
{
    if (!socket) return NET_SOCKET_EINVAL;

    socket->config.recv_timeout_ms = timeout_ms;

#if defined(_WIN32)
    DWORD timeout = (DWORD)timeout_ms;
    if (setsockopt(socket->handle, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout)) != 0) {
        return net_socket_map_error(NET_GET_ERROR());
    }
#else
    struct timeval tv = { .tv_sec = timeout_ms / 1000, .tv_usec = (timeout_ms % 1000) * 1000 };
    if (setsockopt(socket->handle, SOL_SOCKET, SO_RCVTIMEO, (const char*)&tv, sizeof(tv)) != 0) {
        return net_socket_map_error(errno);
    }
#endif
    return NET_SOCKET_OK;
}

int net_socket_set_tcp_nodelay(NetSocket* socket, bool enable)
{
    if (!socket) return NET_SOCKET_EINVAL;

    socket->config.tcp_nodelay = enable;
    int optval = enable ? 1 : 0;

    if (setsockopt(socket->handle, IPPROTO_TCP, TCP_NODELAY, (const char*)&optval, sizeof(optval)) != 0) {
        return net_socket_map_error(NET_GET_ERROR());
    }
    return NET_SOCKET_OK;
}

/* ------------------------------------------------------------------------- */
/* Endpoint utilities                                                        /* ------------------------------------------------------------------------- */

int net_endpoint_parse(const char* address, uint16_t port, NetEndpoint* out_endpoint)
{
    if (!address || !out_endpoint) return NET_SOCKET_EINVAL;

    memset(out_endpoint, 0, sizeof(NetEndpoint));

    /* Try IPv6 first if address contains ':' */
    if (strchr(address, ':')) {
        struct addrinfo hints = {0}, *res = NULL;
        hints.ai_family = AF_INET6;
        hints.ai_socktype = SOCK_STREAM;

        char port_str[16];
        snprintf(port_str, sizeof(port_str), "%u", port);

        int gai_result = getaddrinfo(address, port_str, &hints, &res);
        if (gai_result == 0 && res) {
            struct sockaddr_in6* in6 = (struct sockaddr_in6*)res->ai_addr;
            out_endpoint->family = NET_AF_INET6;
            memcpy(out_endpoint->v6.addr, &in6->sin6_addr, 16);
            out_endpoint->v6.port = in6->sin6_port;
            out_endpoint->v6.scope_id = in6->sin6_scope_id;
            freeaddrinfo(res);
            return NET_SOCKET_OK;
        }
        if (res) freeaddrinfo(res);
    }

    /* Try IPv4 */
    struct addrinfo hints = {0}, *res = NULL;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    char port_str[16];
    snprintf(port_str, sizeof(port_str), "%u", port);

    int gai_result = getaddrinfo(address, port_str, &hints, &res);
    if (gai_result != 0) {
        return NET_SOCKET_ERROR;
    }

    struct sockaddr_in* in4 = (struct sockaddr_in*)res->ai_addr;
    out_endpoint->family = NET_AF_INET;
    out_endpoint->v4.addr = in4->sin_addr.s_addr;
    out_endpoint->v4.port = in4->sin_port;

    freeaddrinfo(res);
    return NET_SOCKET_OK;
}

int net_endpoint_to_string(const NetEndpoint* endpoint, char* out_buffer, size_t buffer_size)
{
    if (!endpoint || !out_buffer || buffer_size == 0) return NET_SOCKET_EINVAL;

    if (endpoint->family == NET_AF_INET) {
        struct in_addr addr;
        addr.s_addr = endpoint->v4.addr;
        const char* ip = inet_ntop(AF_INET, &addr, out_buffer, buffer_size);
        if (!ip) return NET_SOCKET_ERROR;
        int len = strlen(out_buffer);
        if ((size_t)len + 6 >= buffer_size) return NET_SOCKET_ERROR;
        snprintf(out_buffer + len, buffer_size - len, ":%u", ntohs(endpoint->v4.port));
        return NET_SOCKET_OK;
    } else if (endpoint->family == NET_AF_INET6) {
        if (buffer_size < 2) return NET_SOCKET_ERROR;
        out_buffer[0] = '[';
        const char* ip = inet_ntop(AF_INET6, endpoint->v6.addr, out_buffer + 1, buffer_size - 1);
        if (!ip) return NET_SOCKET_ERROR;
        int len = strlen(out_buffer);
        if ((size_t)len + 1 >= buffer_size) return NET_SOCKET_ERROR;
        out_buffer[len] = ']';
        len++;
        if ((size_t)len + 6 >= buffer_size) return NET_SOCKET_ERROR;
        snprintf(out_buffer + len, buffer_size - len, ":%u", ntohs(endpoint->v6.port));
        return NET_SOCKET_OK;
    }

    return NET_SOCKET_EINVAL;
}

bool net_endpoint_equal(const NetEndpoint* a, const NetEndpoint* b)
{
    if (!a || !b) return false;
    if (a->family != b->family) return false;

    if (a->family == NET_AF_INET) {
        return a->v4.addr == b->v4.addr && a->v4.port == b->v4.port;
    } else if (a->family == NET_AF_INET6) {
        return memcmp(a->v6.addr, b->v6.addr, 16) == 0 &&
               a->v6.port == b->v6.port &&
               a->v6.scope_id == b->v6.scope_id;
    }
    return false;
}