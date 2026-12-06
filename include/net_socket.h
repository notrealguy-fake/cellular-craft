#ifndef CELLULAR_CRAFT_NET_SOCKET_H
#define CELLULAR_CRAFT_NET_SOCKET_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @file net_socket.h
 * @brief Cross-platform socket abstraction (POSIX / WinSock2).
 *
 * Provides TCP socket operations with non-blocking I/O and timeouts.
 * Protocol-agnostic: operates on raw byte streams only.
 *
 * Ownership model:
 * - NetSocket created by net_socket_create() and owned by caller.
 * - All functions take explicit NetSocket* pointer; no global state.
 * - Caller must call net_socket_destroy() to release resources.
 */

/* Platform-specific socket handle type */
#if defined(_WIN32)
    #include <winsock2.h>
    #include <ws2tcpip.h>
    typedef SOCKET NetSocketHandle;
    #define NET_SOCKET_INVALID INVALID_SOCKET
#else
    #include <sys/types.h>
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <netinet/tcp.h>
    #include <arpa/inet.h>
    #include <netdb.h>
    #include <unistd.h>
    #include <fcntl.h>
    #include <errno.h>
    typedef int NetSocketHandle;
    #define NET_SOCKET_INVALID -1
#endif

/**
 * @brief Socket address family.
 */
typedef enum NetAddressFamily {
    NET_AF_UNSPEC = 0,
    NET_AF_INET   = 2,   /* IPv4 */
    NET_AF_INET6  = 10   /* IPv6 */
} NetAddressFamily;

/**
 * @brief Socket type.
 */
typedef enum NetSocketType {
    NET_SOCK_STREAM = 1,  /* TCP */
    NET_SOCK_DGRAM  = 2   /* UDP (not implemented) */
} NetSocketType;

/**
 * @brief IP endpoint (address + port).
 */
typedef struct NetEndpoint {
    NetAddressFamily family;
    union {
        struct {
            uint32_t addr;   /* IPv4 in network byte order */
            uint16_t port;   /* Port in network byte order */
        } v4;
        struct {
            uint8_t addr[16]; /* IPv6 in network byte order */
            uint16_t port;    /* Port in network byte order */
            uint32_t scope_id;
        } v6;
    };
} NetEndpoint;

/**
 * @brief Socket configuration.
 */
typedef struct NetSocketConfig {
    bool nonblocking;          /* Enable non-blocking mode (default: true) */
    bool tcp_nodelay;          /* Disable Nagle's algorithm (default: true) */
    bool reuse_addr;           /* SO_REUSEADDR (default: true) */
    int  connect_timeout_ms;   /* Connect timeout in ms (0 = system default) */
    int  send_timeout_ms;      /* Send timeout in ms (0 = no timeout) */
    int  recv_timeout_ms;      /* Receive timeout in ms (0 = no timeout) */
    int  send_buffer_size;     /* SO_SNDBUF (0 = system default) */
    int  recv_buffer_size;     /* SO_RCVBUF (0 = system default) */
} NetSocketConfig;

/**
 * @brief Default socket configuration.
 */
extern const NetSocketConfig NET_SOCKET_DEFAULT_CONFIG;

/**
 * @brief Opaque socket context.
 */
typedef struct NetSocket NetSocket;

/**
 * @brief Create a new socket (not yet connected).
 *
 * @param config Socket configuration (may be NULL for defaults).
 * @param out_socket Pointer to receive created socket.
 * @return 0 on success, non-zero on failure.
 */
int net_socket_create(const NetSocketConfig* config, NetSocket** out_socket);

/**
 * @brief Destroy socket and release all resources.
 *
 * Closes underlying socket if still open.
 * Safe to call on NULL.
 *
 * @param socket Socket to destroy (may be NULL).
 */
void net_socket_destroy(NetSocket* socket);

/**
 * @brief Resolve hostname and connect to remote endpoint.
 *
 * Performs DNS resolution (getaddrinfo) and TCP connection with timeout.
 * Supports both IPv4 and IPv6 (tries IPv4 first, then IPv6).
 *
 * @param socket Valid socket from net_socket_create().
 * @param hostname Remote hostname or IP address string.
 * @param port Remote port (host byte order).
 * @return 0 on success, non-zero on failure (sets error string).
 */
int net_socket_connect(NetSocket* socket, const char* hostname, uint16_t port);

/**
 * @brief Connect to a pre-resolved endpoint.
 *
 * @param socket Valid socket from net_socket_create().
 * @param endpoint Pre-resolved endpoint (from net_endpoint_parse or similar).
 * @return 0 on success, non-zero on failure.
 */
int net_socket_connect_endpoint(NetSocket* socket, const NetEndpoint* endpoint);

/**
 * @brief Check if socket is connected.
 *
 * @param socket Valid socket.
 * @return true if connected, false otherwise.
 */
bool net_socket_is_connected(const NetSocket* socket);

/**
 * @brief Get local endpoint (bound address/port).
 *
 * @param socket Valid connected socket.
 * @param out_endpoint Pointer to receive local endpoint.
 * @return 0 on success, non-zero on failure.
 */
int net_socket_get_local_endpoint(const NetSocket* socket, NetEndpoint* out_endpoint);

/**
 * @brief Get remote endpoint (peer address/port).
 *
 * @param socket Valid connected socket.
 * @param out_endpoint Pointer to receive remote endpoint.
 * @return 0 on success, non-zero on failure.
 */
int net_socket_get_remote_endpoint(const NetSocket* socket, NetEndpoint* out_endpoint);

/**
 * @brief Send data on connected socket.
 *
 * In non-blocking mode, may send partial data. Returns bytes sent.
 * In blocking mode, sends all data or returns error.
 *
 * @param socket Valid connected socket.
 * @param data Pointer to data to send.
 * @param len Number of bytes to send.
 * @param out_bytes_sent Pointer to receive actual bytes sent (may be NULL).
 * @return 0 on success (all data sent or queued), non-zero on error.
 */
int net_socket_send(NetSocket* socket, const void* data, size_t len, size_t* out_bytes_sent);

/**
 * @brief Send all data (loops until complete or error).
 *
 * Blocks until all data sent or error/timeout.
 * Only recommended for blocking sockets or when you know data fits in buffer.
 *
 * @param socket Valid connected socket.
 * @param data Pointer to data to send.
 * @param len Number of bytes to send.
 * @return 0 on success, non-zero on error/timeout.
 */
int net_socket_send_all(NetSocket* socket, const void* data, size_t len);

/**
 * @brief Receive data from connected socket.
 *
 * In non-blocking mode, returns immediately with available data (may be 0).
 * In blocking mode, waits for at least 1 byte or timeout/error.
 *
 * @param socket Valid connected socket.
 * @param buffer Buffer to receive data.
 * @param len Buffer capacity in bytes.
 * @param out_bytes_received Pointer to receive actual bytes received.
 * @return 0 on success (data received or 0 bytes in non-blocking),
 *         NET_SOCKET_EOF on clean disconnect (peer closed),
 *         NET_SOCKET_EAGAIN on no data available (non-blocking),
 *         negative on error.
 */
int net_socket_recv(NetSocket* socket, void* buffer, size_t len, size_t* out_bytes_received);

/**
 * @brief Receive exactly len bytes (loops until complete or error).
 *
 * Blocks until all data received or error/timeout/EOF.
 * Only recommended for blocking sockets.
 *
 * @param socket Valid connected socket.
 * @param buffer Buffer to receive data (must have at least len capacity).
 * @param len Exact number of bytes to receive.
 * @return 0 on success, NET_SOCKET_EOF on clean disconnect, negative on error.
 */
int net_socket_recv_all(NetSocket* socket, void* buffer, size_t len);

/**
 * @brief Peek at available data without consuming it.
 *
 * @param socket Valid connected socket.
 * @param buffer Buffer to peek into.
 * @param len Buffer capacity.
 * @param out_bytes_available Pointer to receive bytes available.
 * @return 0 on success, negative on error.
 */
int net_socket_peek(NetSocket* socket, void* buffer, size_t len, size_t* out_bytes_available);

/**
 * @brief Get number of bytes available to read without blocking.
 *
 * @param socket Valid connected socket.
 * @param out_bytes_available Pointer to receive available byte count.
 * @return 0 on success, negative on error.
 */
int net_socket_bytes_available(const NetSocket* socket, size_t* out_bytes_available);

/**
 * @brief Shutdown socket gracefully (send FIN).
 *
 * After shutdown, no more sends allowed. Receives still work until peer closes.
 *
 * @param socket Valid connected socket.
 * @return 0 on success, non-zero on error.
 */
int net_socket_shutdown(NetSocket* socket);

/**
 * @brief Close socket immediately (send RST).
 *
 * Aborts connection. No more sends or receives.
 *
 * @param socket Valid socket.
 * @return 0 on success, non-zero on error.
 */
int net_socket_close(NetSocket* socket);

/**
 * @brief Get last error code for socket.
 *
 * @param socket Valid socket.
 * @return Platform-specific error code (errno on POSIX, WSAGetLastError on Windows).
 */
int net_socket_get_error(const NetSocket* socket);

/**
 * @brief Get human-readable error string for last error.
 *
 * @param socket Valid socket.
 * @return Static string (valid until next socket operation).
 */
const char* net_socket_get_error_string(const NetSocket* socket);

/**
 * @brief Set socket to blocking or non-blocking mode.
 *
 * @param socket Valid socket.
 * @param nonblocking true for non-blocking, false for blocking.
 * @return 0 on success, non-zero on error.
 */
int net_socket_set_nonblocking(NetSocket* socket, bool nonblocking);

/**
 * @brief Set send timeout.
 *
 * @param socket Valid socket.
 * @param timeout_ms Timeout in milliseconds (0 = no timeout).
 * @return 0 on success, non-zero on error.
 */
int net_socket_set_send_timeout(NetSocket* socket, int timeout_ms);

/**
 * @brief Set receive timeout.
 *
 * @param socket Valid socket.
 * @param timeout_ms Timeout in milliseconds (0 = no timeout).
 * @return 0 on success, non-zero on error.
 */
int net_socket_set_recv_timeout(NetSocket* socket, int timeout_ms);

/**
 * @brief Enable/disable TCP_NODELAY (Nagle's algorithm).
 *
 * @param socket Valid socket.
 * @param enable true to disable Nagle (default), false to enable.
 * @return 0 on success, non-zero on error.
 */
int net_socket_set_tcp_nodelay(NetSocket* socket, bool enable);

/**
 * @brief Error codes returned by socket functions.
 */
#define NET_SOCKET_OK           0
#define NET_SOCKET_EOF          -1   /* Clean disconnect (peer closed) */
#define NET_SOCKET_EAGAIN       -2   /* Operation would block (non-blocking) */
#define NET_SOCKET_ETIMEDOUT    -3   /* Operation timed out */
#define NET_SOCKET_ECONNREFUSED -4   /* Connection refused */
#define NET_SOCKET_EHOSTUNREACH -5   /* Host unreachable */
#define NET_SOCKET_ENETUNREACH  -6   /* Network unreachable */
#define NET_SOCKET_EINVAL       -7   /* Invalid argument */
#define NET_SOCKET_ENOMEM       -8   /* Out of memory */
#define NET_SOCKET_EPIPE        -9   /* Broken pipe */
#define NET_SOCKET_ECONNRESET   -10  /* Connection reset by peer */
#define NET_SOCKET_EINPROGRESS  -11  /* Operation in progress (non-blocking connect) */
#define NET_SOCKET_EALREADY     -12  /* Operation already in progress */
#define NET_SOCKET_EISCONN      -13  /* Already connected */
#define NET_SOCKET_ENOTCONN     -14  /* Not connected */
#define NET_SOCKET_EADDRINUSE   -15  /* Address already in use */
#define NET_SOCKET_ERROR        -100 /* Generic error */

/**
 * @brief Parse IP address string to endpoint.
 *
 * Supports IPv4 (192.168.1.1), IPv6 ([::1]), and hostnames.
 * Port is in host byte order.
 *
 * @param address Address string (IP or hostname).
 * @param port Port in host byte order.
 * @param out_endpoint Pointer to receive endpoint.
 * @return 0 on success, non-zero on failure.
 */
int net_endpoint_parse(const char* address, uint16_t port, NetEndpoint* out_endpoint);

/**
 * @brief Convert endpoint to string representation.
 *
 * @param endpoint Valid endpoint.
 * @param out_buffer Buffer to receive string (recommended size: 64 bytes).
 * @param buffer_size Size of output buffer.
 * @return 0 on success, non-zero on failure.
 */
int net_endpoint_to_string(const NetEndpoint* endpoint, char* out_buffer, size_t buffer_size);

/**
 * @brief Compare two endpoints for equality.
 *
 * @param a First endpoint.
 * @param b Second endpoint.
 * @return true if equal, false otherwise.
 */
bool net_endpoint_equal(const NetEndpoint* a, const NetEndpoint* b);

/**
 * @brief Initialize socket subsystem (WinSock on Windows).
 *
 * Must be called once before any socket operations.
 * Safe to call multiple times.
 *
 * @return 0 on success, non-zero on failure.
 */
int net_socket_init_subsystem(void);

/**
 * @brief Cleanup socket subsystem (WinSock on Windows).
 *
 * Must be called once at program shutdown.
 * Safe to call multiple times.
 */
void net_socket_cleanup_subsystem(void);

#ifdef __cplusplus
}
#endif

#endif /* CELLULAR_CRAFT_NET_SOCKET_H */
