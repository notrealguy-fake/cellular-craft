#include "protocol.h"
#include "bytebuf.h"
#include "net_socket.h"

#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>

/* Stub socket for testing */
typedef struct TestSocket {
    NetSocket base;
    uint8_t* write_buffer;
    size_t write_capacity;
    size_t write_len;
    uint8_t* read_buffer;
    size_t read_len;
    size_t read_pos;
    bool closed;
    bool nonblocking;
} TestSocket;

/* Test socket implementation */
static int test_socket_send(NetSocket* sock, const void* data, size_t len, size_t* out_sent)
{
    TestSocket* ts = (TestSocket*)sock;
    if (ts->closed) return NET_SOCKET_ENOTCONN;

    if (ts->write_len + len > ts->write_capacity) {
        size_t new_cap = ts->write_capacity * 2;
        if (new_cap < ts->write_len + len) new_cap = ts->write_len + len;
        uint8_t* new_buf = realloc(ts->write_buffer, new_cap);
        if (!new_buf) return NET_SOCKET_ENOMEM;
        ts->write_buffer = new_buf;
        ts->write_capacity = new_cap;
    }

    memcpy(ts->write_buffer + ts->write_len, data, len);
    ts->write_len += len;
    if (out_sent) *out_sent = len;
    return NET_SOCKET_OK;
}

static int test_socket_recv(NetSocket* sock, void* buffer, size_t len, size_t* out_received)
{
    TestSocket* ts = (TestSocket*)sock;
    if (ts->closed) return NET_SOCKET_ENOTCONN;

    size_t available = ts->read_len - ts->read_pos;
    if (available == 0) {
        if (ts->nonblocking) return NET_SOCKET_EAGAIN;
        return NET_SOCKET_EOF;
    }

    size_t to_read = available < len ? available : len;
    memcpy(buffer, ts->read_buffer + ts->read_pos, to_read);
    ts->read_pos += to_read;
    if (out_received) *out_received = to_read;
    return NET_SOCKET_OK;
}

static int test_socket_bytes_available(const NetSocket* sock, size_t* out_available)
{
    TestSocket* ts = (TestSocket*)sock;
    *out_available = ts->read_len - ts->read_pos;
    return NET_SOCKET_OK;
}

static NetSocketHandle test_socket_get_handle(const NetSocket* sock)
{
    (void)sock;
    return (NetSocketHandle)1;
}

/* Create test socket with initial read data */
static TestSocket* create_test_socket(const uint8_t* read_data, size_t read_len)
{
    TestSocket* ts = calloc(1, sizeof(TestSocket));
    ts->write_buffer = malloc(4096);
    ts->write_capacity = 4096;
    ts->read_buffer = malloc(read_len);
    memcpy(ts->read_buffer, read_data, read_len);
    ts->read_len = read_len;
    ts->nonblocking = true;
    return ts;
}

static void destroy_test_socket(TestSocket* ts)
{
    if (!ts) return;
    free(ts->write_buffer);
    free(ts->read_buffer);
    free(ts);
}

/* Test state transitions */
void test_state_transitions(void)
{
    assert(protocol_is_valid_transition(PROTOCOL_STATE_HANDSHAKING, PROTOCOL_STATE_STATUS) == true);
    assert(protocol_is_valid_transition(PROTOCOL_STATE_HANDSHAKING, PROTOCOL_STATE_LOGIN) == true);
    assert(protocol_is_valid_transition(PROTOCOL_STATE_HANDSHAKING, PROTOCOL_STATE_PLAY) == false);
    assert(protocol_is_valid_transition(PROTOCOL_STATE_HANDSHAKING, PROTOCOL_STATE_CONFIGURATION) == false);

    assert(protocol_is_valid_transition(PROTOCOL_STATE_LOGIN, PROTOCOL_STATE_CONFIGURATION) == true);
    assert(protocol_is_valid_transition(PROTOCOL_STATE_LOGIN, PROTOCOL_STATE_PLAY) == true);
    assert(protocol_is_valid_transition(PROTOCOL_STATE_LOGIN, PROTOCOL_STATE_STATUS) == false);

    assert(protocol_is_valid_transition(PROTOCOL_STATE_CONFIGURATION, PROTOCOL_STATE_PLAY) == true);
    assert(protocol_is_valid_transition(PROTOCOL_STATE_CONFIGURATION, PROTOCOL_STATE_LOGIN) == false);

    assert(protocol_is_valid_transition(PROTOCOL_STATE_STATUS, PROTOCOL_STATE_LOGIN) == false);
    assert(protocol_is_valid_transition(PROTOCOL_STATE_PLAY, PROTOCOL_STATE_LOGIN) == false);

    printf("test_state_transitions passed\n");
}

/* Test protocol context create/destroy */
void test_context_lifecycle(void)
{
    TestSocket* ts = create_test_socket(NULL, 0);
    ProtocolContext* ctx = NULL;

    ProtocolConfig config = PROTOCOL_DEFAULT_CONFIG;
    assert(protocol_create((NetSocket*)ts, &config, &ctx) == 0);
    assert(ctx != NULL);
    assert(protocol_get_state(ctx) == PROTOCOL_STATE_HANDSHAKING);
    assert(protocol_get_socket(ctx) == (NetSocket*)ts);

    protocol_destroy(ctx);
    destroy_test_socket(ts);
    printf("test_context_lifecycle passed\n");
}

/* Test packet writing (Handshake) */
void test_write_handshake(void)
{
    TestSocket* ts = create_test_socket(NULL, 0);
    ProtocolContext* ctx = NULL;

    ProtocolConfig config = PROTOCOL_DEFAULT_CONFIG;
    config.strict_protocol = true;
    assert(protocol_create((NetSocket*)ts, &config, &ctx) == 0);

    /* Write Handshake packet (serverbound, state=HANDSHAKING) */
    ByteBuf* payload = NULL;
    bytebuf_create(64, &payload);
    bytebuf_write_varint(payload, 765);           /* Protocol version */
    bytebuf_write_string(payload, "localhost");   /* Server address */
    bytebuf_write_u16(payload, 25565);            /* Server port */
    bytebuf_write_varint(payload, 2);             /* Next state: LOGIN */

    int result = protocol_write_packet(ctx, PKT_HANDSHAKE_HANDSHAKE, payload);
    assert(result == 0);

    /* Verify written data */
    assert(ts->write_len > 0);

    /* Parse what was written */
    ByteBuf* read_buf = NULL;
    bytebuf_wrap(ts->write_buffer, ts->write_len, &read_buf);

    int32_t pkt_len;
    assert(bytebuf_read_varint(read_buf, &pkt_len) == 0);

    int32_t pkt_id;
    assert(bytebuf_read_varint(read_buf, &pkt_id) == 0);
    assert(pkt_id == PKT_HANDSHAKE_HANDSHAKE);

    /* Verify payload */
    int32_t proto_ver;
    assert(bytebuf_read_varint(read_buf, &proto_ver) == 0);
    assert(proto_ver == 765);

    char addr[64];
    assert(bytebuf_read_string(read_buf, addr, 64, NULL) == 0);
    assert(strcmp(addr, "localhost") == 0);

    uint16_t port;
    assert(bytebuf_read_u16(read_buf, &port) == 0);
    assert(port == 25565);

    int32_t next_state;
    assert(bytebuf_read_varint(read_buf, &next_state) == 0);
    assert(next_state == 2);

    bytebuf_destroy(payload);
    bytebuf_destroy(read_buf);
    protocol_destroy(ctx);
    destroy_test_socket(ts);

    printf("test_write_handshake passed\n");
}

/* Test packet reading */
void test_read_packet(void)
{
    /* Construct a Status Response packet (clientbound) */
    ByteBuf* payload = NULL;
    bytebuf_create(128, &payload);
    bytebuf_write_string(payload, "{\"version\":{\"name\":\"1.21.4\",\"protocol\":765},\"players\":{\"max\":20,\"online\":5},\"description\":{\"text\":\"Test Server\"}}");

    ByteBuf* packet = NULL;
    bytebuf_create(256, &packet);

    size_t id_size = bytebuf_varint_size(PKT_STATUS_RESPONSE);
    size_t payload_len = bytebuf_size(payload);
    bytebuf_write_varint(packet, (int32_t)(id_size + payload_len));
    bytebuf_write_varint(packet, PKT_STATUS_RESPONSE);
    bytebuf_write_bytes(packet, bytebuf_read_ptr(payload, NULL), payload_len);

    /* Create test socket with this packet */
    TestSocket* ts = create_test_socket(bytebuf_read_ptr(packet, NULL), bytebuf_size(packet));
    ProtocolContext* ctx = NULL;

    ProtocolConfig config = PROTOCOL_DEFAULT_CONFIG;
    config.strict_protocol = false;  /* Allow STATUS in HANDSHAKING for test */
    assert(protocol_create((NetSocket*)ts, &config, &ctx) == 0);

    /* Force state to STATUS for validation */
    protocol_set_state(ctx, PROTOCOL_STATE_STATUS);

    PacketHeader header;
    ByteBuf* read_payload = NULL;
    int result = protocol_read_packet(ctx, &header, &read_payload);
    assert(result == 0);
    assert(header.packet_id == PKT_STATUS_RESPONSE);
    assert(header.direction == PACKET_DIR_SERVERBOUND);
    assert(header.state == PROTOCOL_STATE_STATUS);

    char json[512];
    size_t json_len;
    assert(bytebuf_read_string(read_payload, json, 512, &json_len) == 0);
    assert(strstr(json, "1.21.4") != NULL);
    assert(strstr(json, "Test Server") != NULL);

    bytebuf_destroy(payload);
    bytebuf_destroy(packet);
    bytebuf_destroy(read_payload);
    protocol_destroy(ctx);
    destroy_test_socket(ts);

    printf("test_read_packet passed\n");
}

/* Test partial read handling */
void test_partial_read(void)
{
    /* Create a packet split across two reads */
    ByteBuf* payload = NULL;
    bytebuf_create(32, &payload);
    bytebuf_write_string(payload, "Hello");

    ByteBuf* packet = NULL;
    bytebuf_create(64, &packet);
    size_t id_size = bytebuf_varint_size(PKT_STATUS_RESPONSE);
    size_t payload_len = bytebuf_size(payload);
    bytebuf_write_varint(packet, (int32_t)(id_size + payload_len));
    bytebuf_write_varint(packet, PKT_STATUS_RESPONSE);
    bytebuf_write_bytes(packet, bytebuf_read_ptr(payload, NULL), payload_len);

    size_t total_len = bytebuf_size(packet);
    uint8_t* full_packet = malloc(total_len);
    memcpy(full_packet, bytebuf_read_ptr(packet, NULL), total_len);

    /* Split packet: first read gets length + ID, second gets payload */
    size_t split = 3;  /* After length (1 byte) + ID (1 byte) = 2 bytes, but let's do 3 */
    uint8_t* part1 = malloc(split);
    uint8_t* part2 = malloc(total_len - split);
    memcpy(part1, full_packet, split);
    memcpy(part2, full_packet + split, total_len - split);

    /* Create socket with only first part */
    TestSocket* ts = create_test_socket(part1, split);
    ProtocolContext* ctx = NULL;

    ProtocolConfig config = PROTOCOL_DEFAULT_CONFIG;
    config.strict_protocol = false;
    assert(protocol_create((NetSocket*)ts, &config, &ctx) == 0);
    protocol_set_state(ctx, PROTOCOL_STATE_STATUS);

    /* Try to read - should get EAGAIN */
    PacketHeader header;
    ByteBuf* read_payload = NULL;
    int result = protocol_try_read_packet(ctx, &header, &read_payload);
    assert(result == NET_SOCKET_EAGAIN || result == PROTOCOL_EAGAIN);

    /* Now feed the rest */
    ts->read_buffer = realloc(ts->read_buffer, split + (total_len - split));
    memcpy(ts->read_buffer + ts->read_len, part2, total_len - split);
    ts->read_len = total_len;

    /* Try again - should succeed */
    result = protocol_try_read_packet(ctx, &header, &read_payload);
    assert(result == 0);
    assert(header.packet_id == PKT_STATUS_RESPONSE);

    char str[32];
    assert(bytebuf_read_string(read_payload, str, 32, NULL) == 0);
    assert(strcmp(str, "Hello") == 0);

    free(full_packet);
    free(part1);
    free(part2);
    bytebuf_destroy(payload);
    bytebuf_destroy(packet);
    bytebuf_destroy(read_payload);
    protocol_destroy(ctx);
    destroy_test_socket(ts);

    printf("test_partial_read passed\n");
}

/* Test multiple packets in buffer */
void test_multiple_packets(void)
{
    ByteBuf* packet = NULL;
    bytebuf_create(256, &packet);

    /* Packet 1: Ping request */
    ByteBuf* p1_payload = NULL;
    bytebuf_create(16, &p1_payload);
    bytebuf_write_i64(p1_payload, 1234567890LL);
    size_t id1 = bytebuf_varint_size(PKT_STATUS_PING);
    bytebuf_write_varint(packet, (int32_t)(id1 + bytebuf_size(p1_payload)));
    bytebuf_write_varint(packet, PKT_STATUS_PING);
    bytebuf_write_bytes(packet, bytebuf_read_ptr(p1_payload, NULL), bytebuf_size(p1_payload));

    /* Packet 2: Status request */
    ByteBuf* p2_payload = NULL;
    bytebuf_create(0, &p2_payload);  /* Empty payload */
    size_t id2 = bytebuf_varint_size(PKT_STATUS_REQUEST);
    bytebuf_write_varint(packet, (int32_t)(id2 + 0));
    bytebuf_write_varint(packet, PKT_STATUS_REQUEST);

    TestSocket* ts = create_test_socket(bytebuf_read_ptr(packet, NULL), bytebuf_size(packet));
    ProtocolContext* ctx = NULL;

    ProtocolConfig config = PROTOCOL_DEFAULT_CONFIG;
    config.strict_protocol = false;
    assert(protocol_create((NetSocket*)ts, &config, &ctx) == 0);
    protocol_set_state(ctx, PROTOCOL_STATE_STATUS);

    /* Read first packet */
    PacketHeader h1;
    ByteBuf* p1 = NULL;
    assert(protocol_read_packet(ctx, &h1, &p1) == 0);
    assert(h1.packet_id == PKT_STATUS_PING);
    int64_t ping_val;
    assert(bytebuf_read_i64(p1, &ping_val) == 0);
    assert(ping_val == 1234567890LL);
    bytebuf_destroy(p1);

    /* Read second packet */
    PacketHeader h2;
    ByteBuf* p2 = NULL;
    assert(protocol_read_packet(ctx, &h2, &p2) == 0);
    assert(h2.packet_id == PKT_STATUS_REQUEST);
    assert(bytebuf_readable_bytes(p2) == 0);
    bytebuf_destroy(p2);

    bytebuf_destroy(packet);
    bytebuf_destroy(p1_payload);
    bytebuf_destroy(p2_payload);
    protocol_destroy(ctx);
    destroy_test_socket(ts);

    printf("test_multiple_packets passed\n");
}

/* Test packet ID validation */
void test_packet_id_validation(void)
{
    TestSocket* ts = create_test_socket(NULL, 0);
    ProtocolContext* ctx = NULL;

    ProtocolConfig config = PROTOCOL_DEFAULT_CONFIG;
    config.strict_protocol = true;
    assert(protocol_create((NetSocket*)ts, &config, &ctx) == 0);

    /* In HANDSHAKING, only Handshake (0x00) is valid serverbound */
    assert(protocol_validate_packet_id(ctx, PKT_HANDSHAKE_HANDSHAKE, PACKET_DIR_SERVERBOUND) == 0);
    assert(protocol_validate_packet_id(ctx, PKT_STATUS_REQUEST, PACKET_DIR_SERVERBOUND) != 0);
    assert(protocol_validate_packet_id(ctx, PKT_LOGIN_LOGIN_START, PACKET_DIR_SERVERBOUND) != 0);

    /* Switch to STATUS */
    protocol_set_state(ctx, PROTOCOL_STATE_STATUS);
    assert(protocol_validate_packet_id(ctx, PKT_STATUS_REQUEST, PACKET_DIR_SERVERBOUND) == 0);
    assert(protocol_validate_packet_id(ctx, PKT_STATUS_PING, PACKET_DIR_SERVERBOUND) == 0);
    assert(protocol_validate_packet_id(ctx, PKT_HANDSHAKE_HANDSHAKE, PACKET_DIR_SERVERBOUND) != 0);

    /* Clientbound validation */
    assert(protocol_validate_packet_id(ctx, PKT_STATUS_RESPONSE, PACKET_DIR_CLIENTBOUND) == 0);
    assert(protocol_validate_packet_id(ctx, PKT_STATUS_PONG, PACKET_DIR_CLIENTBOUND) == 0);
    assert(protocol_validate_packet_id(ctx, PKT_LOGIN_SUCCESS, PACKET_DIR_CLIENTBOUND) != 0);

    protocol_destroy(ctx);
    destroy_test_socket(ts);

    printf("test_packet_id_validation passed\n");
}

/* Test state name utility */
void test_state_names(void)
{
    assert(strcmp(protocol_state_name(PROTOCOL_STATE_HANDSHAKING), "HANDSHAKING") == 0);
    assert(strcmp(protocol_state_name(PROTOCOL_STATE_STATUS), "STATUS") == 0);
    assert(strcmp(protocol_state_name(PROTOCOL_STATE_LOGIN), "LOGIN") == 0);
    assert(strcmp(protocol_state_name(PROTOCOL_STATE_CONFIGURATION), "CONFIGURATION") == 0);
    assert(strcmp(protocol_state_name(PROTOCOL_STATE_PLAY), "PLAY") == 0);
    assert(strcmp(protocol_state_name(99), "UNKNOWN") == 0);

    assert(strcmp(protocol_direction_name(PACKET_DIR_CLIENTBOUND), "CLIENTBOUND") == 0);
    assert(strcmp(protocol_direction_name(PACKET_DIR_SERVERBOUND), "SERVERBOUND") == 0);

    /* Packet ID names */
    assert(strcmp(protocol_packet_id_name(PROTOCOL_STATE_HANDSHAKING, PACKET_DIR_SERVERBOUND, PKT_HANDSHAKE_HANDSHAKE), "HANDSHAKE") == 0);
    assert(strcmp(protocol_packet_id_name(PROTOCOL_STATE_STATUS, PACKET_DIR_CLIENTBOUND, PKT_STATUS_RESPONSE), "STATUS_RESPONSE") == 0);
    assert(strcmp(protocol_packet_id_name(PROTOCOL_STATE_LOGIN, PACKET_DIR_CLIENTBOUND, PKT_LOGIN_SUCCESS), "LOGIN_SUCCESS") == 0);
    assert(strstr(protocol_packet_id_name(PROTOCOL_STATE_PLAY, PACKET_DIR_CLIENTBOUND, 0xFF), "UNKNOWN") != NULL);

    printf("test_state_names passed\n");
}

/* Test oversized packet rejection */
void test_oversized_packet(void)
{
    TestSocket* ts = create_test_socket(NULL, 0);
    ProtocolContext* ctx = NULL;

    ProtocolConfig config = PROTOCOL_DEFAULT_CONFIG;
    config.max_packet_size = 1024;  /* 1 KB limit */
    config.strict_protocol = false;
    assert(protocol_create((NetSocket*)ts, &config, &ctx) == 0);

    /* Create oversized payload */
    ByteBuf* payload = NULL;
    bytebuf_create(2048, &payload);
    for (int i = 0; i < 1500; i++) bytebuf_write_u8(payload, (uint8_t)i);

    int result = protocol_write_packet(ctx, PKT_STATUS_RESPONSE, payload);
    assert(result == PROTOCOL_EOVERFLOW);

    bytebuf_destroy(payload);
    protocol_destroy(ctx);
    destroy_test_socket(ts);

    printf("test_oversized_packet passed\n");
}

/* Test compression toggle */
void test_compression(void)
{
    TestSocket* ts = create_test_socket(NULL, 0);
    ProtocolContext* ctx = NULL;

    ProtocolConfig config = PROTOCOL_DEFAULT_CONFIG;
    assert(protocol_create((NetSocket*)ts, &config, &ctx) == 0);

    assert(protocol_is_compression_enabled(ctx) == false);
    assert(protocol_get_compression_threshold(ctx) == PROTOCOL_DEFAULT_COMPRESSION_THRESHOLD);

    assert(protocol_set_compression(ctx, true, 512) == 0);
    assert(protocol_is_compression_enabled(ctx) == true);
    assert(protocol_get_compression_threshold(ctx) == 512);

    assert(protocol_set_compression(ctx, false, 0) == 0);
    assert(protocol_is_compression_enabled(ctx) == false);

    protocol_destroy(ctx);
    destroy_test_socket(ts);

    printf("test_compression passed\n");
}

int main(void)
{
    test_state_transitions();
    test_context_lifecycle();
    test_write_handshake();
    test_read_packet();
    test_partial_read();
    test_multiple_packets();
    test_packet_id_validation();
    test_state_names();
    test_oversized_packet();
    test_compression();

    printf("\nAll protocol tests passed!\n");
    return 0;
}