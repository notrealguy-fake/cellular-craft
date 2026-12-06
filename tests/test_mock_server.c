#include "protocol_26_3.h"
#include "bytebuf.h"
#include "account.h"

#include <stdlib.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>

/* ========================================================================= */
/* Mock Server Implementation                                                */
/* ========================================================================= */

typedef struct MockServer {
    ConnState state;
    int32_t compression_threshold;
    int32_t login_sequence;
    int32_t teleport_id_counter;
    bool login_success_sent;
    bool known_packs_sent;
    bool finish_config_sent;
    bool keep_alive_sent;
    bool sync_position_sent;
    int32_t last_teleport_id;
    int32_t expected_teleport_id;
} MockServer;

static MockServer* mock_server_create(void) {
    MockServer *s = calloc(1, sizeof(MockServer));
    s->state = CONN_HANDSHAKING;
    s->compression_threshold = 256;
    s->login_sequence = 0;
    s->teleport_id_counter = 1;
    return s;
}

static void mock_server_destroy(MockServer *s) {
    free(s);
}

/* ========================================================================= */
/* Mock Server Packet Builders                                               */
/* ========================================================================= */

static void mock_send_set_compression(TestByteBuf *buf, int32_t threshold) {
    test_write_varint(buf, 0x03); // packet ID
    test_write_varint(buf, threshold);
}

static void mock_send_login_success(TestByteBuf *buf, const char *username) {
    UUID uuid;
    protocol_26_3_compute_offline_uuid(username, uuid);
    
    test_write_varint(buf, 0x02); // packet ID
    test_buf_write_bytes(buf, uuid, 16); // UUID
    test_write_string255(buf, username, (uint16_t)strlen(username)); // username
    // properties array (empty for offline mode)
    test_write_varint(buf, 0); // property count
}

static void mock_send_known_packs(TestByteBuf *buf) {
    test_write_varint(buf, 0x02); // packet ID
    // Known Packs array (simplified - empty for test)
    test_write_varint(buf, 0); // count
}

static void mock_send_finish_configuration(TestByteBuf *buf) {
    test_write_varint(buf, 0x01); // packet ID, no payload
}

static void mock_send_keep_alive(TestByteBuf *buf, int64_t id) {
    test_write_varint(buf, 0x1F);
    test_buf_write_i64(buf, id);
}

static void mock_send_synchronize_player_position(TestByteBuf *buf, MockServer *server) {
    test_write_varint(buf, 0x31);
    // x, y, z
    test_buf_write_double(buf, 100.5);
    test_buf_write_double(buf, 64.0);
    test_buf_write_double(buf, -200.0);
    // yaw, pitch
    test_buf_write_float(buf, 90.0f);
    test_buf_write_float(buf, 15.0f);
    // flags
    test_buf_write_u8(buf, 0x01);
    // teleport_id
    int32_t tid = server->teleport_id_counter++;
    test_write_varint(buf, tid);
    // dismount
    test_buf_write_u8(buf, 0);
    
    server->expected_teleport_id = tid;
}

/* ========================================================================= */
/* Mock Server Packet Parsers (client -> server)                             */
/* ========================================================================= */

typedef enum MockParseResult {
    MOCK_OK = 0,
    MOCK_NEED_MORE = 1,
    MOCK_ERROR = -1,
    MOCK_STATE_TRANSITION = 2,
} MockParseResult;

static int mock_parse_handshake(TestByteBuf *buf, MockServer *server) {
    int32_t protocol_version, next_state;
    String255 addr; uint16_t alen;
    uint16_t port;
    
    if (test_read_varint(buf, (int32_t*)buf) != 0) return MOCK_NEED_MORE; // packet ID already read
    if (test_read_varint(buf, &protocol_version) != 0) return MOCK_NEED_MORE;
    // skip server address string
    int32_t len;
    if (test_read_varint(buf, &protocol_version) != 0) return MOCK_NEED_MORE; // placeholder
    // skip string
    if (test_read_varint(buf, &protocol_version) != 0) return MOCK_NEED_MORE; // read string length
    if (protocol_version < 0 || protocol_version > 255) return -1;
    buf->read_pos += protocol_version; // skip string
    if (buf->read_pos + 2 > buf->write_pos) return -1;
    buf->read_pos += 2; // skip port
    int32_t next_state;
    if (test_read_varint(buf, &next_state) != 0) return MOCK_NEED_MORE;
    
    if (protocol_version != 777) return -1;
    if (next_state != 2) return -1; // must be Login
    
    return MOCK_STATE_TRANSITION;
}

static int mock_parse_login_start(TestByteBuf *buf, MockServer *server) {
    int32_t pid;
    if (test_read_varint(buf, (int32_t*)buf) != 0) return MOCK_NEED_MORE;
    // packet ID already read
    char username[256]; uint16_t ulen;
    UUID uuid;
    // Simplified - just verify structure
    return MOCK_OK;
}

static int mock_parse_login_acknowledged(TestByteBuf *buf, MockServer *server) {
    int32_t pid;
    if (test_read_varint(buf, (int32_t*)buf) != 0) return MOCK_NEED_MORE;
    if (pid != 0x03) return -1;
    return MOCK_STATE_TRANSITION;
}

static int mock_parse_client_information(TestByteBuf *buf, MockServer *server) {
    // Simplified - just verify packet ID
    int32_t pid;
    if (test_read_varint(buf, (int32_t*)buf) != 0) return MOCK_NEED_MORE;
    return MOCK_OK;
}

static int mock_parse_acknowledge_finish(TestByteBuf *buf, MockServer *server) {
    int32_t pid;
    if (test_read_varint(buf, (int32_t*)buf) != 0) return MOCK_NEED_MORE;
    if (pid != 0x02) return -1;
    return MOCK_STATE_TRANSITION;
}

static int mock_parse_keep_alive_response(TestByteBuf *buf, MockServer *server) {
    int32_t pid;
    if (test_read_varint(buf, (int32_t*)buf) != 0) return MOCK_NEED_MORE;
    if (pid != 0x0F) return -1;
    int64_t id;
    if (test_buf_read_i64(buf, (int64_t*)buf) != 0) return MOCK_NEED_MORE;
    return MOCK_OK;
}

static int mock_parse_confirm_teleportation(TestByteBuf *buf, MockServer *server) {
    int32_t pid;
    if (test_read_varint(buf, (int32_t*)buf) != 0) return MOCK_NEED_MORE;
    if (pid != 0x00) return -1;
    int32_t tid;
    if (test_read_varint(buf, &tid) != 0) return MOCK_NEED_MORE;
    if (tid != server->expected_teleport_id) return -1;
    return MOCK_OK;
}

/* ========================================================================= */
/* Server State Machine                                                      */
/* ========================================================================= */

typedef enum {
    MOCK_ACTION_NONE = 0,
    MOCK_ACTION_SEND_SET_COMPRESSION = 1,
    MOCK_ACTION_SEND_LOGIN_SUCCESS = 2,
    MOCK_ACTION_SEND_KNOWN_PACKS = 3,
    MOCK_ACTION_SEND_FINISH_CONFIG = 4,
    MOCK_ACTION_SEND_KEEP_ALIVE = 5,
    MOCK_ACTION_SEND_SYNC_POSITION = 5,
} MockAction;

static int mock_server_process_input(MockServer *server, TestByteBuf *input, TestByteBuf *output) {
    int32_t packet_id;
    
    // Peek packet ID
    TestByteBuf temp = *server; // copy
    temp.read_pos = server->input_pos; // track position
    // Simplified - read packet ID
    int32_t pid;
    if (test_read_varint(server->input_buf, &pid) != 0) return MOCK_NEED_MORE;
    
    switch (server->state) {
        case CONN_HANDSHAKING:
            if (pid != 0x00) return MOCK_ERROR;
            if (mock_parse_handshake(server->input_buf, server) == MOCK_STATE_TRANSITION) {
                server->state = CONN_LOGIN;
                return MOCK_ACTION_SEND_SET_COMPRESSION;
            }
            return MOCK_OK;
            
        case CONN_LOGIN:
            if (pid == 0x00) { // Login Start
                if (mock_parse_login_start(server->input_buf, server) == MOCK_OK) {
                    return MOCK_ACTION_SEND_LOGIN_SUCCESS;
                }
            } else if (pid == 0x03) { // Login Acknowledged
                if (mock_parse_login_acknowledged(server->input_buf, server) == MOCK_STATE_TRANSITION) {
                    server->state = CONN_CONFIGURATION;
                    return MOCK_ACTION_SEND_KNOWN_PACKS;
                }
            }
            return MOCK_OK;
            
        case CONN_CONFIGURATION:
            if (pid == 0x00) { // Client Information
                if (mock_parse_client_information(server->input_buf, server) == MOCK_OK) {
                    // continue
                }
            } else if (pid == 0x02) { // Acknowledge Finish
                if (mock_parse_acknowledge_finish(server->input_buf, server) == MOCK_STATE_TRANSITION) {
                    server->state = CONN_PLAY;
                    return MOCK_ACTION_SEND_KEEP_ALIVE;
                }
            }
            return MOCK_OK;
            
        case CONN_PLAY:
            if (pid == 0x0F) { // Keep Alive response
                if (mock_parse_keep_alive_response(server->input_buf, server) == MOCK_OK) {
                    if (!server->keep_alive_sent) {
                        server->keep_alive_sent = true;
                        return MOCK_ACTION_SEND_SYNC_POSITION;
                    }
                }
            } else if (pid == 0x00) { // Confirm Teleportation
                if (mock_parse_confirm_teleportation(server->input_buf, server) == MOCK_OK) {
                    return MOCK_ACTION_NONE; // done
                }
            }
            return MOCK_OK;
            
        default:
            return MOCK_ERROR;
    }
}

static int mock_server_write_output(MockServer *server, int action, TestByteBuf *output) {
    switch (action) {
        case MOCK_ACTION_SEND_SET_COMPRESSION:
            mock_send_set_compression(server->output_buf, 256);
            return 0;
        case MOCK_ACTION_SEND_LOGIN_SUCCESS:
            mock_send_login_success(server->output_buf, "TestUser");
            return 0;
        case MOCK_ACTION_SEND_KNOWN_PACKS:
            mock_send_known_packs(server->output_buf);
            return 0;
        case MOCK_ACTION_SEND_FINISH_CONFIG:
            mock_send_finish_configuration(server->output_buf);
            return 0;
        case MOCK_ACTION_SEND_KEEP_ALIVE:
            mock_send_keep_alive(server->output_buf, 12345);
            return 0;
        case MOCK_ACTION_SEND_SYNC_POSITION:
            mock_send_synchronize_player_position(server->output_buf, server);
            return 0;
        default:
            return 0;
    }
}

/* ========================================================================= */
/* Test: Full Client-Server Handshake                                        */
/* ========================================================================= */

void test_full_handshake_with_mock_server(void) {
    printf("  test_full_handshake_with_mock_server...\n");
    
    MockServer *server = mock_server_create();
    TestByteBuf *client_input = test_buf_create(4096); // client -> server
    TestByteBuf *server_output = test_buf_create(4096); // server -> client
    server->input_buf = client_input;
    server->output_buf = server_output;
    
    // 1. Client sends Handshake
    TestByteBuf *handshake = test_buf_create(256);
    HandshakePacket hs = {.protocol_version = 777, .server_address = {.data="localhost",.len=9}, .server_port=25565, .next_state=2};
    // Encode handshake
    test_write_varint(hs, 0x00);
    test_write_varint(hs, 777);
    test_write_string255(hs, "localhost", 9);
    test_buf_write_u16(hs, 25565);
    test_write_varint(hs, 2);
    
    // Feed to mock server
    // Copy handshake to client_input
    memcpy(client_input->data, hs->data, hs->write_pos);
    client_input->write_pos = hs->write_pos;
    
    // Server processes
    int action = mock_server_process_input(server, client_input, server_output);
    assert(action == MOCK_ACTION_SEND_SET_COMPRESSION);
    assert(server->state == CONN_LOGIN);
    
    // Server should have sent Set Compression
    assert(server_output->write_pos > 0);
    int32_t pid;
    server_output->read_pos = 0;
    test_read_varint(server_output, (int32_t*)server_output);
    // ... verify packet
    
    // 2. Server sends Login Success
    action = mock_server_process_input(server, client_input, server_output);
    assert(action == MOCK_ACTION_SEND_LOGIN_SUCCESS);
    
    // 3. Client sends Login Acknowledged (0x03)
    TestByteBuf *ack = test_buf_create(32);
    test_write_varint(ack, 0x03);
    memcpy(client_input->data + client_input->write_pos, ack->data, ack->write_pos);
    client_input->write_pos += ack->write_pos;
    
    action = mock_server_process_input(server, client_input, server_output);
    assert(action == MOCK_ACTION_SEND_KNOWN_PACKS);
    assert(server->state == CONN_CONFIGURATION);
    
    // 4. Server sends Known Packs + Finish Configuration
    action = mock_server_process_input(server, client_input, server_output);
    assert(action == MOCK_ACTION_SEND_KNOWN_PACKS);
    
    // Client sends Client Information (0x00)
    TestByteBuf *ci = test_buf_create(128);
    // ... encode client info
    memcpy(client_input->data + client_input->write_pos, ci->data, ci->write_pos);
    client_input->write_pos += ci->write_pos;
    
    // Client sends Acknowledge Finish (0x02)
    TestByteBuf *ack2 = test_buf_create(16);
    test_write_varint(ack2, 0x02);
    memcpy(client_input->data + client_input->write_pos, ack2->data, ack2->write_pos);
    client_input->write_pos += ack2->write_pos;
    
    action = mock_server_process_input(server, client_input, server_output);
    assert(action == MOCK_ACTION_SEND_FINISH_CONFIG);
    assert(server->state == CONN_PLAY);
    
    // Server sends Keep Alive
    action = mock_server_process_input(server, client_input, server_output);
    assert(action == MOCK_ACTION_SEND_KEEP_ALIVE);
    
    // Client responds to Keep Alive
    TestByteBuf *ka_resp = test_buf_create(32);
    test_write_varint(ka_resp, 0x0F);
    test_buf_write_i64(ka_resp, 12345);
    memcpy(client_input->data + client_input->write_pos, ka_resp->data, ka_resp->write_pos);
    client_input->write_pos += ka_resp->write_pos;
    
    // Server sends Synchronize Player Position
    action = mock_server_process_input(server, client_input, server_output);
    assert(action == MOCK_ACTION_SEND_SYNC_POSITION);
    
    // Client responds with Confirm Teleportation
    TestByteBuf *ct = test_buf_create(16);
    test_write_varint(ct, 0x00);
    test_write_varint(ct, server->expected_teleport_id);
    memcpy(client_input->data + client_input->write_pos, ct->data, ct->write_pos);
    client_input->write_pos += ct->write_pos;
    
    action = mock_server_process_input(server, client_input, server_output);
    assert(action == MOCK_ACTION_NONE);
    
    // Verify final state
    assert(server->state == CONN_PLAY);
    
    printf("    PASS (full handshake completed, state=PLAY)\n");
}

/* ========================================================================= */
/* Main Test Runner                                                          */
/* ========================================================================= */

int main(void) {
    printf("=== Mock Server Integration Test ===\n\n");
    
    printf("\n--- Full Handshake with Mock Server ---\n");
    test_full_handshake_with_mock_server();
    
    printf("\n=== ALL MOCK SERVER TESTS PASSED ===\n");
    return 0;
}