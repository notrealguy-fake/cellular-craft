#include "protocol.h"
#include "net_socket.h"
#include "bytebuf.h"

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#if defined(_WIN32)
    #include <windows.h>
    /* Get current time in milliseconds (Windows) */
    static int64_t get_time_ms(void)
    {
        FILETIME ft;
        GetSystemTimeAsFileTime(&ft);
        uint64_t tt = ((uint64_t)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
        /* Convert from 100-nanosecond intervals since 1601 to milliseconds since epoch */
        tt /= 10000;  /* to milliseconds */
        tt -= 11644473600000ULL;  /* Unix epoch offset */
        return (int64_t)tt;
    }
#else
    /* Get current time in milliseconds (POSIX) */
    static int64_t get_time_ms(void)
    {
        struct timespec ts;
        clock_gettime(CLOCK_MONOTONIC, &ts);
        return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
    }
#endif

/* Print JSON with basic formatting */
static void print_json_formatted(const char* json)
{
    int indent = 0;
    bool in_string = false;
    bool escape_next = false;

    for (const char* p = json; *p; p++) {
        char c = *p;

        if (escape_next) {
            putchar(c);
            escape_next = false;
            continue;
        }

        if (c == '\\' && in_string) {
            putchar(c);
            escape_next = true;
            continue;
        }

        if (c == '"' && !escape_next) {
            in_string = !in_string;
            putchar(c);
            continue;
        }

        if (!in_string) {
            if (c == '{' || c == '[') {
                putchar(c);
                putchar('\n');
                indent += 2;
                for (int i = 0; i < indent; i++) putchar(' ');
            }
            else if (c == '}' || c == ']') {
                putchar('\n');
                indent -= 2;
                for (int i = 0; i < indent; i++) putchar(' ');
                putchar(c);
            }
            else if (c == ',') {
                putchar(c);
                putchar('\n');
                for (int i = 0; i < indent; i++) putchar(' ');
            }
            else if (c == ':') {
                putchar(c);
                putchar(' ');
            }
            else if (c != ' ' && c != '\n' && c != '\r' && c != '\t') {
                putchar(c);
            }
        }
        else {
            putchar(c);
        }
    }
    putchar('\n');
}

int main(int argc, char** argv)
{
    /* Default server */
    const char* host = "localhost";
    uint16_t port = 25565;
    int32_t protocol_version = 765;  /* 1.20.4 */

    /* Parse arguments */
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--host") == 0 && i + 1 < argc) {
            host = argv[++i];
        }
        else if (strcmp(argv[i], "--port") == 0 && i + 1 < argc) {
            port = (uint16_t)atoi(argv[++i]);
        }
        else if (strcmp(argv[i], "--protocol") == 0 && i + 1 < argc) {
            protocol_version = atoi(argv[++i]);
        }
        else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            printf("Usage: %s [options]\n", argv[0]);
            printf("Options:\n");
            printf("  --host <host>       Server hostname (default: localhost)\n");
            printf("  --port <port>       Server port (default: 25565)\n");
            printf("  --protocol <ver>    Protocol version (default: 765 = 1.20.4)\n");
            printf("  --help, -h          Show this help\n");
            return EXIT_SUCCESS;
        }
        else {
            fprintf(stderr, "Unknown argument: %s\n", argv[i]);
            return EXIT_FAILURE;
        }
    }

    printf("=== Minecraft Status Ping Test ===\n");
    printf("Target: %s:%u (protocol %d)\n\n", host, port, protocol_version);

    /* Initialize socket subsystem */
    if (net_socket_init_subsystem() != 0) {
        fprintf(stderr, "Failed to initialize socket subsystem\n");
        return EXIT_FAILURE;
    }

    /* Create socket */
    NetSocket* socket = NULL;
    NetSocketConfig sock_config = NET_SOCKET_DEFAULT_CONFIG;
    sock_config.connect_timeout_ms = 5000;
    sock_config.send_timeout_ms = 5000;
    sock_config.recv_timeout_ms = 5000;

    if (net_socket_create(&sock_config, &socket) != 0) {
        fprintf(stderr, "Failed to create socket: %s\n", net_socket_get_error_string(socket));
        net_socket_cleanup_subsystem();
        return EXIT_FAILURE;
    }

    /* Connect to server */
    printf("Connecting to %s:%u... ", host, port);
    fflush(stdout);

    int connect_result = net_socket_connect(socket, host, port);
    if (connect_result != NET_SOCKET_OK) {
        fprintf(stderr, "FAILED\n");
        fprintf(stderr, "Connection error: %s\n", net_socket_get_error_string(socket));
        net_socket_destroy(socket);
        net_socket_cleanup_subsystem();
        return EXIT_FAILURE;
    }
    printf("OK\n");

    /* Create protocol context */
    ProtocolContext* proto = NULL;
    ProtocolConfig proto_config = PROTOCOL_DEFAULT_CONFIG;
    proto_config.strict_protocol = true;

    if (protocol_create(socket, &proto_config, &proto) != 0) {
        fprintf(stderr, "Failed to create protocol context\n");
        net_socket_destroy(socket);
        net_socket_cleanup_subsystem();
        return EXIT_FAILURE;
    }

    /* Step 1: Send Handshake (next_state = 1 for STATUS) */
    printf("Sending Handshake (protocol=%d, next_state=STATUS)... ", protocol_version);
    fflush(stdout);

    int result = protocol_write_handshake(proto, protocol_version, host, port, 1);
    if (result != 0) {
        fprintf(stderr, "FAILED (error %d)\n", result);
        protocol_destroy(proto);
        net_socket_destroy(socket);
        net_socket_cleanup_subsystem();
        return EXIT_FAILURE;
    }
    printf("OK\n");

    /* Step 2: Transition to STATUS state */
    protocol_set_state(proto, PROTOCOL_STATE_STATUS);

    /* Step 3: Send Status Request */
    printf("Sending Status Request... ");
    fflush(stdout);

    result = protocol_write_status_request(proto);
    if (result != 0) {
        fprintf(stderr, "FAILED (error %d)\n", result);
        protocol_destroy(proto);
        net_socket_destroy(socket);
        net_socket_cleanup_subsystem();
        return EXIT_FAILURE;
    }
    printf("OK\n");

    /* Step 4: Read Status Response */
    printf("Reading Status Response... ");
    fflush(stdout);

    PacketHeader header;
    ByteBuf* payload = NULL;

    result = protocol_read_packet(proto, &header, &payload);
    if (result != 0) {
        fprintf(stderr, "FAILED (error %d)\n", result);
        protocol_destroy(proto);
        net_socket_destroy(socket);
        net_socket_cleanup_subsystem();
        return EXIT_FAILURE;
    }

    if (header.packet_id != PKT_STATUS_RESPONSE) {
        fprintf(stderr, "FAILED (unexpected packet ID 0x%02X)\n", header.packet_id);
        bytebuf_destroy(payload);
        protocol_destroy(proto);
        net_socket_destroy(socket);
        net_socket_cleanup_subsystem();
        return EXIT_FAILURE;
    }
    printf("OK\n");

    /* Step 5: Parse and print MOTD JSON */
    char json[8192];
    size_t json_len;
    result = protocol_parse_status_response(proto, payload, json, sizeof(json), &json_len);
    bytebuf_destroy(payload);

    if (result != 0) {
        fprintf(stderr, "Failed to parse status response: %d\n", result);
        protocol_destroy(proto);
        net_socket_destroy(socket);
        net_socket_cleanup_subsystem();
        return EXIT_FAILURE;
    }

    printf("\n=== Server MOTD (JSON) ===\n");
    print_json_formatted(json);

    /* Step 6: Send Ping Request and measure latency */
    printf("\nSending Ping Request... ");
    fflush(stdout);

    int64_t ping_payload = get_time_ms();
    result = protocol_write_ping_request(proto, ping_payload);
    if (result != 0) {
        fprintf(stderr, "FAILED (error %d)\n", result);
        protocol_destroy(proto);
        net_socket_destroy(socket);
        net_socket_cleanup_subsystem();
        return EXIT_FAILURE;
    }
    printf("OK (payload=%lld)\n", (long long)ping_payload);

    /* Step 7: Read Pong Response */
    printf("Reading Pong Response... ");
    fflush(stdout);

    result = protocol_read_packet(proto, &header, &payload);
    if (result != 0) {
        fprintf(stderr, "FAILED (error %d)\n", result);
        protocol_destroy(proto);
        net_socket_destroy(socket);
        net_socket_cleanup_subsystem();
        return EXIT_FAILURE;
    }

    if (header.packet_id != PKT_STATUS_PONG) {
        fprintf(stderr, "FAILED (unexpected packet ID 0x%02X)\n", header.packet_id);
        bytebuf_destroy(payload);
        protocol_destroy(proto);
        net_socket_destroy(socket);
        net_socket_cleanup_subsystem();
        return EXIT_FAILURE;
    }

    int64_t pong_payload;
    result = protocol_parse_pong_response(proto, payload, &pong_payload);
    bytebuf_destroy(payload);

    if (result != 0) {
        fprintf(stderr, "Failed to parse pong response: %d\n", result);
        protocol_destroy(proto);
        net_socket_destroy(socket);
        net_socket_cleanup_subsystem();
        return EXIT_FAILURE;
    }

    int64_t now = get_time_ms();
    int64_t latency = now - ping_payload;

    printf("OK (payload=%lld)\n", (long long)pong_payload);

    if (pong_payload != ping_payload) {
        printf("WARNING: Ping payload mismatch! Sent %lld, got %lld\n",
               (long long)ping_payload, (long long)pong_payload);
    }

    printf("\n=== Round-trip Latency: %lld ms ===\n", (long long)latency);

    /* Cleanup */
    protocol_destroy(proto);
    net_socket_destroy(socket);
    net_socket_cleanup_subsystem();

    printf("\nDone.\n");
    return EXIT_SUCCESS;
}