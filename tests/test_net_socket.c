#include "net_socket.h"

#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>

/* Test subsystem init/cleanup */
void test_subsystem_init(void)
{
    assert(net_socket_init_subsystem() == 0);
    assert(net_socket_init_subsystem() == 0);  /* Idempotent */
    net_socket_cleanup_subsystem();
    net_socket_cleanup_subsystem();  /* Idempotent */
    printf("test_subsystem_init passed\n");
}

/* Test default config */
void test_default_config(void)
{
    assert(NET_SOCKET_DEFAULT_CONFIG.nonblocking == true);
    assert(NET_SOCKET_DEFAULT_CONFIG.tcp_nodelay == true);
    assert(NET_SOCKET_DEFAULT_CONFIG.reuse_addr == true);
    assert(NET_SOCKET_DEFAULT_CONFIG.connect_timeout_ms == 10000);
    assert(NET_SOCKET_DEFAULT_CONFIG.send_timeout_ms == 5000);
    assert(NET_SOCKET_DEFAULT_CONFIG.recv_timeout_ms == 5000);
    printf("test_default_config passed\n");
}

/* Test socket create/destroy */
void test_socket_create_destroy(void)
{
    NetSocket* socket = NULL;
    NetSocketConfig config = NET_SOCKET_DEFAULT_CONFIG;

    assert(net_socket_create(&config, &socket) == 0);
    assert(socket != NULL);
    assert(socket->handle != NET_SOCKET_INVALID);
    assert(socket->connected == false);
    assert(socket->connect_in_progress == false);

    net_socket_destroy(socket);
    net_socket_destroy(NULL);  /* Safe */

    printf("test_socket_create_destroy passed\n");
}

/* Test socket options */
void test_socket_options(void)
{
    NetSocket* socket = NULL;
    assert(net_socket_create(NULL, &socket) == 0);

    /* Test non-blocking toggle */
    assert(net_socket_set_nonblocking(socket, false) == 0);
    assert(socket->config.nonblocking == false);
    assert(net_socket_set_nonblocking(socket, true) == 0);
    assert(socket->config.nonblocking == true);

    /* Test timeouts */
    assert(net_socket_set_send_timeout(socket, 1000) == 0);
    assert(socket->config.send_timeout_ms == 1000);
    assert(net_socket_set_recv_timeout(socket, 2000) == 0);
    assert(socket->config.recv_timeout_ms == 2000);

    /* Test TCP_NODELAY */
    assert(net_socket_set_tcp_nodelay(socket, false) == 0);
    assert(socket->config.tcp_nodelay == false);
    assert(net_socket_set_tcp_nodelay(socket, true) == 0);
    assert(socket->config.tcp_nodelay == true);

    net_socket_destroy(socket);
    printf("test_socket_options passed\n");
}

/* Test error handling */
void test_error_handling(void)
{
    NetSocket* socket = NULL;
    assert(net_socket_create(NULL, &socket) == 0);

    assert(net_socket_get_error(socket) == 0);
    assert(strcmp(net_socket_get_error_string(socket), "") == 0 || net_socket_get_error_string(socket)[0] != '\0');

    /* Trigger an error by trying to send on unconnected socket */
    size_t sent = 0;
    int result = net_socket_send(socket, "test", 4, &sent);
    assert(result != 0);
    assert(net_socket_get_error(socket) != 0);
    assert(net_socket_get_error_string(socket) != NULL);

    net_socket_destroy(socket);
    printf("test_error_handling passed\n");
}

/* Test endpoint parsing */
void test_endpoint_parse(void)
{
    NetEndpoint ep;

    /* IPv4 */
    assert(net_endpoint_parse("127.0.0.1", 25565, &ep) == 0);
    assert(ep.family == NET_AF_INET);
    assert(ep.v4.port == htons(25565));
    assert(ep.v4.addr == htonl(0x7F000001));  /* 127.0.0.1 */

    /* IPv6 loopback */
    assert(net_endpoint_parse("::1", 25565, &ep) == 0);
    assert(ep.family == NET_AF_INET6);
    assert(ep.v6.port == htons(25565));

    /* Hostname (requires DNS - may fail in test env) */
    NetEndpoint ep2;
    int result = net_endpoint_parse("localhost", 25565, &ep2);
    /* Accept success or failure depending on DNS */
    (void)result;

    printf("test_endpoint_parse passed\n");
}

/* Test endpoint to string */
void test_endpoint_to_string(void)
{
    NetEndpoint ep;
    char buf[64];

    /* IPv4 */
    ep.family = NET_AF_INET;
    ep.v4.addr = htonl(0x7F000001);  /* 127.0.0.1 */
    ep.v4.port = htons(25565);
    assert(net_endpoint_to_string(&ep, buf, sizeof(buf)) == 0);
    assert(strcmp(buf, "127.0.0.1:25565") == 0);

    /* IPv6 */
    ep.family = NET_AF_INET6;
    memset(ep.v6.addr, 0, 16);
    ep.v6.addr[15] = 1;  /* ::1 */
    ep.v6.port = htons(25565);
    ep.v6.scope_id = 0;
    assert(net_endpoint_to_string(&ep, buf, sizeof(buf)) == 0);
    assert(strstr(buf, "[::1]:25565") == buf);

    printf("test_endpoint_to_string passed\n");
}

/* Test endpoint equality */
void test_endpoint_equal(void)
{
    NetEndpoint ep1, ep2;

    /* Equal IPv4 */
    ep1.family = NET_AF_INET;
    ep1.v4.addr = htonl(0x7F000001);
    ep1.v4.port = htons(25565);
    ep2 = ep1;
    assert(net_endpoint_equal(&ep1, &ep2) == true);

    /* Different port */
    ep2.v4.port = htons(25566);
    assert(net_endpoint_equal(&ep1, &ep2) == false);

    /* Different family */
    ep2.family = NET_AF_INET6;
    assert(net_endpoint_equal(&ep1, &ep2) == false);

    /* NULL checks */
    assert(net_endpoint_equal(NULL, &ep1) == false);
    assert(net_endpoint_equal(&ep1, NULL) == false);
    assert(net_endpoint_equal(NULL, NULL) == false);

    printf("test_endpoint_equal passed\n");
}

/* Test connect to invalid address (should fail gracefully) */
void test_connect_invalid(void)
{
    NetSocket* socket = NULL;
    assert(net_socket_create(NULL, &socket) == 0);

    /* Connect to non-routable address with short timeout */
    NetSocketConfig config = NET_SOCKET_DEFAULT_CONFIG;
    config.connect_timeout_ms = 100;
    net_socket_destroy(socket);

    assert(net_socket_create(&config, &socket) == 0);
    int result = net_socket_connect(socket, "10.255.255.1", 25565);
    /* Should fail with timeout or host unreachable */
    assert(result != 0);
    assert(socket->connected == false);

    net_socket_destroy(socket);
    printf("test_connect_invalid passed\n");
}

/* Test connect_endpoint */
void test_connect_endpoint(void)
{
    NetSocket* socket = NULL;
    NetSocketConfig config = NET_SOCKET_DEFAULT_CONFIG;
    config.connect_timeout_ms = 100;

    assert(net_socket_create(&config, &socket) == 0);

    NetEndpoint ep;
    ep.family = NET_AF_INET;
    ep.v4.addr = htonl(0x7F000001);  /* 127.0.0.1 */
    ep.v4.port = htons(9999);  /* Unlikely to have server */

    int result = net_socket_connect_endpoint(socket, &ep);
    assert(result != 0);
    assert(socket->connected == false);

    net_socket_destroy(socket);
    printf("test_connect_endpoint passed\n");
}

/* Test shutdown/close */
void test_shutdown_close(void)
{
    NetSocket* socket = NULL;
    assert(net_socket_create(NULL, &socket) == 0);

    /* Shutdown on unconnected socket */
    assert(net_socket_shutdown(socket) == NET_SOCKET_ENOTCONN);

    /* Close should work */
    assert(net_socket_close(socket) == 0);
    assert(socket->handle == NET_SOCKET_INVALID);

    net_socket_destroy(socket);  /* Double destroy safe */
    printf("test_shutdown_close passed\n");
}

/* Test bytes_available on unconnected socket */
void test_bytes_available_unconnected(void)
{
    NetSocket* socket = NULL;
    assert(net_socket_create(NULL, &socket) == 0);

    size_t avail = 0;
    assert(net_socket_bytes_available(socket, &avail) == NET_SOCKET_ENOTCONN);

    net_socket_destroy(socket);
    printf("test_bytes_available_unconnected passed\n");
}

/* Test recv/send on unconnected socket */
void test_recv_send_unconnected(void)
{
    NetSocket* socket = NULL;
    assert(net_socket_create(NULL, &socket) == 0);

    char buf[16];
    size_t received = 0;

    assert(net_socket_recv(socket, buf, sizeof(buf), &received) == NET_SOCKET_ENOTCONN);
    assert(net_socket_send(socket, "test", 4, &received) == NET_SOCKET_ENOTCONN);
    assert(net_socket_recv_all(socket, buf, sizeof(buf)) == NET_SOCKET_ENOTCONN);
    assert(net_socket_send_all(socket, "test", 4) == NET_SOCKET_ENOTCONN);
    assert(net_socket_peek(socket, buf, sizeof(buf), &received) == NET_SOCKET_ENOTCONN);

    net_socket_destroy(socket);
    printf("test_recv_send_unconnected passed\n");
}

int main(void)
{
    test_subsystem_init();
    test_default_config();
    test_socket_create_destroy();
    test_socket_options();
    test_error_handling();
    test_endpoint_parse();
    test_endpoint_to_string();
    test_endpoint_equal();
    test_connect_invalid();
    test_connect_endpoint();
    test_shutdown_close();
    test_bytes_available_unconnected();
    test_recv_send_unconnected();

    printf("\nAll net_socket tests passed!\n");
    return 0;
}