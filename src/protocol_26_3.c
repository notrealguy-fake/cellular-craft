#include "protocol_26_3.h"
#include "endian_portable.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>

/* ------------------------------------------------------------------------- */
/* Internal Constants                                                        */
/* ------------------------------------------------------------------------- */

#define PROTOCOL_VERSION_26_3 777
#define MAX_STRING_255 255
#define MAX_STRING_32767 32767

/* ------------------------------------------------------------------------- */
/* Internal Helpers                                                          */
/* ------------------------------------------------------------------------- */

static inline int write_varint(ByteBuf *buf, int32_t value) {
    uint32_t uval = (uint32_t)value;
    do {
        uint8_t byte = uval & 0x7F;
        uval >>= 7;
        if (uval != 0) byte |= 0x80;
        if (!bytebuf_write_u8(buf, byte)) return -1;
    } while (uval != 0);
    return 0;
}

static inline int write_varlong(ByteBuf *buf, int64_t value) {
    uint64_t uval = (uint64_t)value;
    do {
        uint8_t byte = uval & 0x7F;
        uval >>= 7;
        if (uval != 0) byte |= 0x80;
        if (!bytebuf_write_u8(buf, byte)) return -1;
    } while (uval != 0);
    return 0;
}

static inline int read_varint(ByteBuf *buf, int32_t *out_val) {
    uint32_t result = 0;
    int shift = 0;
    for (int i = 0; i < 5; i++) {
        uint8_t byte;
        if (!bytebuf_read_u8(buf, &byte)) return -1;
        result |= (uint32_t)(byte & 0x7F) << shift;
        if ((byte & 0x80) == 0) {
            *out_val = (int32_t)result;
            return 0;
        }
        shift += 7;
    }
    return -1; /* VarInt too long */
}

static inline int read_varlong(ByteBuf *buf, int64_t *out_val) {
    uint64_t result = 0;
    int shift = 0;
    for (int i = 0; i < 10; i++) {
        uint8_t byte;
        if (!bytebuf_read_u8(buf, &byte)) return -1;
        result |= (uint64_t)(byte & 0x7F) << shift;
        if ((byte & 0x80) == 0) {
            *out_val = (int64_t)result;
            return 0;
        }
        shift += 7;
    }
    return -1; /* VarLong too long */
}

static inline int write_string255(ByteBuf *buf, const String255 *str) {
    if (str->len > MAX_STRING_255) return -1;
    if (write_varint(buf, str->len) != 0) return -1;
    return bytebuf_write_bytes(buf, (const uint8_t*)str->data, str->len);
}

static inline int write_string32767(ByteBuf *buf, const String32767 *str) {
    if (str->len > MAX_STRING_32767) return -1;
    if (write_varint(buf, str->len) != 0) return -1;
    return bytebuf_write_bytes(buf, (const uint8_t*)str->data, str->len);
}

static inline int read_string255(ByteBuf *buf, String255 *out_str) {
    int32_t len;
    if (read_varint(buf, &len) != 0) return -1;
    if (len < 0 || len > MAX_STRING_255) return -1;
    out_str->len = (uint16_t)len;
    return bytebuf_read_bytes(buf, (uint8_t*)out_str->data, len);
}

static inline int read_string32767(ByteBuf *buf, String32767 *out_str) {
    int32_t len;
    if (read_varint(buf, &len) != 0) return -1;
    if (len < 0 || len > MAX_STRING_32767) return -1;
    out_str->len = (uint16_t)len;
    return bytebuf_read_bytes(buf, (uint8_t*)out_str->data, len);
}

static inline int write_uuid(ByteBuf *buf, const UUID uuid) {
    return bytebuf_write_bytes(buf, uuid, 16);
}

static inline int read_uuid(ByteBuf *buf, UUID out_uuid) {
    return bytebuf_read_bytes(buf, out_uuid, 16);
}

static inline int write_position(ByteBuf *buf, const Position *pos) {
    int64_t val = ((int64_t)(pos->x & 0x3FFFFFF) << 38) |
                  ((int64_t)(pos->y & 0xFFF) << 26) |
                  (int64_t)(pos->z & 0x3FFFFFF);
    return bytebuf_write_i64(buf, val);
}

static inline int read_position(ByteBuf *buf, Position *out_pos) {
    int64_t val;
    if (!bytebuf_read_i64(buf, &val)) return -1;
    out_pos->x = (int32_t)(val >> 38);
    out_pos->y = (int32_t)((val >> 26) & 0xFFF);
    out_pos->z = (int32_t)(val & 0x3FFFFFF);
    return 0;
}

static inline int write_byte_array(ByteBuf *buf, const uint8_t *data, size_t len) {
    if (write_varint(buf, (int32_t)len) != 0) return -1;
    return bytebuf_write_bytes(buf, data, len);
}

static inline int read_byte_array(ByteBuf *buf, uint8_t **out_data, size_t *out_len) {
    int32_t len;
    if (read_varint(buf, &len) != 0) return -1;
    if (len < 0) return -1;
    *out_len = (size_t)len;
    if (len == 0) {
        *out_data = NULL;
        return 0;
    }
    *out_data = malloc(len);
    if (!*out_data) return -1;
    return bytebuf_read_bytes(buf, *out_data, len);
}

/* ------------------------------------------------------------------------- */
/* Public Helper Functions (wrappers for static inlines)                     */
/* ------------------------------------------------------------------------- */

int protocol_26_3_read_varint(ByteBuf *buf, int32_t *out_val) {
    return read_varint(buf, out_val);
}

int protocol_26_3_read_varlong(ByteBuf *buf, int64_t *out_val) {
    return read_varlong(buf, out_val);
}

int protocol_26_3_write_varint(ByteBuf *buf, int32_t val) {
    return write_varint(buf, val);
}

int protocol_26_3_write_varlong(ByteBuf *buf, int64_t val) {
    return write_varlong(buf, val);
}

int protocol_26_3_read_string255(ByteBuf *buf, String255 *out_str) {
    return read_string255(buf, out_str);
}

int protocol_26_3_write_string255(ByteBuf *buf, const String255 *str) {
    return write_string255(buf, str);
}

int protocol_26_3_read_uuid(ByteBuf *buf, UUID out_uuid) {
    return read_uuid(buf, out_uuid);
}

int protocol_26_3_write_uuid(ByteBuf *buf, const UUID uuid) {
    return write_uuid(buf, uuid);
}

int protocol_26_3_read_position(ByteBuf *buf, Position *out_pos) {
    return read_position(buf, out_pos);
}

int protocol_26_3_write_position(ByteBuf *buf, const Position *pos) {
    return write_position(buf, pos);
}

int protocol_26_3_read_byte_array(ByteBuf *buf, uint8_t **out_data, size_t *out_len) {
    return read_byte_array(buf, out_data, out_len);
}

int protocol_26_3_write_byte_array(ByteBuf *buf, const uint8_t *data, size_t len) {
    return write_byte_array(buf, data, len);
}

int protocol_26_3_write_varint(ByteBuf *buf, int32_t val) {
    return write_varint(buf, val);
}

int protocol_26_3_write_varlong(ByteBuf *buf, int64_t val) {
    return write_varlong(buf, val);
}

int protocol_26_3_read_string255(ByteBuf *buf, String255 *out_str) {
    return read_string255(buf, out_str);
}

int protocol_26_3_write_string255(ByteBuf *buf, const String255 *str) {
    return write_string255(buf, str);
}

int protocol_26_3_read_uuid(ByteBuf *buf, UUID out_uuid) {
    return read_uuid(buf, out_uuid);
}

int protocol_26_3_write_uuid(ByteBuf *buf, const UUID uuid) {
    return write_uuid(buf, uuid);
}

int protocol_26_3_read_position(ByteBuf *buf, Position *out_pos) {
    return read_position(buf, out_pos);
}

int protocol_26_3_write_position(ByteBuf *buf, const Position *pos) {
    return write_position(buf, pos);
}

int protocol_26_3_read_byte_array(ByteBuf *buf, uint8_t **out_data, size_t *out_len) {
    return read_byte_array(buf, out_data, out_len);
}

int protocol_26_3_write_byte_array(ByteBuf *buf, const uint8_t *data, size_t len) {
    return write_byte_array(buf, data, len);
}

int protocol_26_3_write_varint(ByteBuf *buf, int32_t val) {
    return write_varint(buf, val);
}

int protocol_26_3_write_varlong(ByteBuf *buf, int64_t val) {
    return write_varlong(buf, val);
}

int protocol_26_3_read_string255(ByteBuf *buf, String255 *out_str) {
    return read_string255(buf, out_str);
}

int protocol_26_3_write_string255(ByteBuf *buf, const String255 *str) {
    return write_string255(buf, str);
}

int protocol_26_3_read_uuid(ByteBuf *buf, UUID out_uuid) {
    return read_uuid(buf, out_uuid);
}

int protocol_26_3_write_uuid(ByteBuf *buf, const UUID uuid) {
    return write_uuid(buf, uuid);
}

int protocol_26_3_read_position(ByteBuf *buf, Position *out_pos) {
    return read_position(buf, out_pos);
}

int protocol_26_3_write_position(ByteBuf *buf, const Position *pos) {
    return write_position(buf, pos);
}

int protocol_26_3_read_byte_array(ByteBuf *buf, uint8_t **out_data, size_t *out_len) {
    return read_byte_array(buf, out_data, out_len);
}

int protocol_26_3_write_byte_array(ByteBuf *buf, const uint8_t *data, size_t len) {
    return write_byte_array(buf, data, len);
}

/* ------------------------------------------------------------------------- */
/* Offline UUID Generation                                                    */
/* ------------------------------------------------------------------------- */

static void md5_transform(uint32_t state[4], const uint8_t block[64]);
static void md5_update(uint8_t *input, size_t len, uint32_t state[4], uint64_t *count, uint8_t buffer[64]);
static void md5_final(uint8_t digest[16], uint32_t state[4], uint64_t *count, uint8_t buffer[64]);

int protocol_26_3_compute_offline_uuid(const char *username, UUID out_uuid) {
    if (!username || !out_uuid) return -1;
    
    size_t len = strlen(username);
    if (len < 1 || len > 16) return -1;
    for (size_t i = 0; i < len; i++) {
        char c = username[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || 
              (c >= '0' && c <= '9') || c == '_')) {
            return -1;
        }
    }
    
    char namespace_str[64];
    int prefix_len = snprintf(namespace_str, sizeof(namespace_str), "OfflinePlayer:%s", username);
    if (prefix_len < 0 || prefix_len >= (int)sizeof(namespace_str)) return -1;
    
    /* MD5 computation */
    uint32_t state[4] = {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476};
    uint64_t count = 0;
    uint8_t buffer[64] = {0};
    
    md5_update((uint8_t*)namespace_str, prefix_len, state, &count, buffer);
    uint8_t digest[16];
    md5_final(digest, state, &count, buffer);
    
    /* Set version to 3 (bits 4-7 of byte 6) */
    digest[6] = (digest[6] & 0x0F) | 0x30;
    /* Set variant to RFC 4122 (bits 6-7 of byte 8 = 10) */
    digest[8] = (digest[8] & 0x3F) | 0x80;
    
    memcpy(out_uuid, digest, 16);
    return 0;
}

/* MD5 implementation (RFC 1321) */
#define MD5_F(x, y, z) (((x) & (y)) | ((~x) & (z)))
#define MD5_G(x, y, z) (((x) & (z)) | ((y) & (~z)))
#define MD5_H(x, y, z) ((x) ^ (y) ^ (z))
#define MD5_I(x, y, z) ((y) ^ ((x) | (~z)))
#define MD5_ROTATE_LEFT(x, n) (((x) << (n)) | ((x) >> (32 - (n))))

#define MD5_FF(a, b, c, d, x, s, ac) { \
    (a) += MD5_F((b), (c), (d)) + (x) + (uint32_t)(ac); \
    (a) = MD5_ROTATE_LEFT((a), (s)); \
    (a) += (b); \
}
#define MD5_GG(a, b, c, d, x, s, ac) { \
    (a) += MD5_G((b), (c), (d)) + (x) + (uint32_t)(ac); \
    (a) = MD5_ROTATE_LEFT((a), (s)); \
    (a) += (b); \
}
#define MD5_HH(a, b, c, d, x, s, ac) { \
    (a) += MD5_H((b), (c), (d)) + (x) + (uint32_t)(ac); \
    (a) = MD5_ROTATE_LEFT((a), (s)); \
    (a) += (b); \
}
#define MD5_II(a, b, c, d, x, s, ac) { \
    (a) += MD5_I((b), (c), (d)) + (x) + (uint32_t)(ac); \
    (a) = MD5_ROTATE_LEFT((a), (s)); \
    (a) += (b); \
}

static void md5_transform(uint32_t state[4], const uint8_t block[64]) {
    uint32_t a = state[0], b = state[1], c = state[2], d = state[3];
    uint32_t x[16];
    
    for (int i = 0, j = 0; i < 16; i++, j += 4) {
        x[i] = (uint32_t)block[j] | ((uint32_t)block[j+1] << 8) |
               ((uint32_t)block[j+2] << 16) | ((uint32_t)block[j+3] << 24);
    }
    
    /* Round 1 */
    MD5_FF(a, b, c, d, x[ 0], 7, 0xd76aa478);
    MD5_FF(d, a, b, c, x[ 1], 12, 0xe8c7b756);
    MD5_FF(c, d, a, b, x[ 2], 17, 0x242070db);
    MD5_FF(b, c, d, a, x[ 3], 22, 0xc1bdceee);
    MD5_FF(a, b, c, d, x[ 4], 7, 0xf57c0faf);
    MD5_FF(d, a, b, c, x[ 5], 12, 0x4787c62a);
    MD5_FF(c, d, a, b, x[ 6], 17, 0xa8304613);
    MD5_FF(b, c, d, a, x[ 7], 22, 0xfd469501);
    MD5_FF(a, b, c, d, x[ 8], 7, 0x698098d8);
    MD5_FF(d, a, b, c, x[ 9], 12, 0x8b44f7af);
    MD5_FF(c, d, a, b, x[10], 17, 0xffff5bb1);
    MD5_FF(b, c, d, a, x[11], 22, 0x895cd7be);
    MD5_FF(a, b, c, d, x[12], 7, 0x6b901122);
    MD5_FF(d, a, b, c, x[13], 12, 0xfd987193);
    MD5_FF(c, d, a, b, x[14], 17, 0xa679438e);
    MD5_FF(b, c, d, a, x[15], 22, 0x49b40821);
    
    /* Round 2 */
    MD5_GG(a, b, c, d, x[ 1], 5, 0xf61e2562);
    MD5_GG(d, a, b, c, x[ 6], 9, 0xc040b340);
    MD5_GG(c, d, a, b, x[11], 14, 0x265e5a51);
    MD5_GG(b, c, d, a, x[ 0], 20, 0xe9b6c7aa);
    MD5_GG(a, b, c, d, x[ 5], 5, 0xd62f105d);
    MD5_GG(d, a, b, c, x[10], 9, 0x02441453);
    MD5_GG(c, d, a, b, x[15], 14, 0xd8a1e681);
    MD5_GG(b, c, d, a, x[ 4], 20, 0xe7d3fbc8);
    MD5_GG(a, b, c, d, x[ 9], 5, 0x21e1cde6);
    MD5_GG(d, a, b, c, x[14], 9, 0xc33707d6);
    MD5_GG(c, d, a, b, x[ 3], 14, 0xf4d50d87);
    MD5_GG(b, c, d, a, x[ 8], 20, 0x455a14ed);
    MD5_GG(a, b, c, d, x[13], 5, 0xa9e3e905);
    MD5_GG(d, a, b, c, x[ 2], 9, 0xfcefa3f8);
    MD5_GG(c, d, a, b, x[ 7], 14, 0x676f02d9);
    MD5_GG(b, c, d, a, x[12], 20, 0x8d2a4c8a);
    
    /* Round 3 */
    MD5_HH(a, b, c, d, x[ 5], 4, 0xfffa3942);
    MD5_HH(d, a, b, c, x[ 8], 11, 0x8771f681);
    MD5_HH(c, d, a, b, x[11], 16, 0x6d9d6122);
    MD5_HH(b, c, d, a, x[14], 23, 0xfde5380c);
    MD5_HH(a, b, c, d, x[ 1], 4, 0xa4beea44);
    MD5_HH(d, a, b, c, x[ 4], 11, 0x4bdecfa9);
    MD5_HH(c, d, a, b, x[ 7], 16, 0xf6bb4b60);
    MD5_HH(b, c, d, a, x[10], 23, 0xbebfbc70);
    MD5_HH(a, b, c, d, x[13], 4, 0x289b7ec6);
    MD5_HH(d, a, b, c, x[ 0], 11, 0xeaa127fa);
    MD5_HH(c, d, a, b, x[ 3], 16, 0xd4ef3085);
    MD5_HH(b, c, d, a, x[ 6], 23, 0x04881d05);
    MD5_HH(a, b, c, d, x[ 9], 4, 0xd9d4d039);
    MD5_HH(d, a, b, c, x[12], 11, 0xe6db99e5);
    MD5_HH(c, d, a, b, x[15], 16, 0x1fa27cf8);
    MD5_HH(b, c, d, a, x[ 2], 23, 0xc4ac5665);
    
    /* Round 4 */
    MD5_II(a, b, c, d, x[ 0], 6, 0xf4292244);
    MD5_II(d, a, b, c, x[ 7], 10, 0x432aff97);
    MD5_II(c, d, a, b, x[14], 15, 0xab9423a7);
    MD5_II(b, c, d, a, x[ 5], 21, 0xfc93a039);
    MD5_II(a, b, c, d, x[12], 6, 0x655b59c3);
    MD5_II(d, a, b, c, x[ 3], 10, 0x8f0ccc92);
    MD5_II(c, d, a, b, x[10], 15, 0xffeff47d);
    MD5_II(b, c, d, a, x[ 1], 21, 0x85845dd1);
    MD5_II(a, b, c, d, x[ 8], 6, 0x6fa87e4f);
    MD5_II(d, a, b, c, x[15], 10, 0xfe2ce6e0);
    MD5_II(c, d, a, b, x[ 6], 15, 0xa3014314);
    MD5_II(b, c, d, a, x[13], 21, 0x4e0811a1);
    MD5_II(a, b, c, d, x[ 4], 6, 0xf7537e82);
    MD5_II(d, a, b, c, x[11], 10, 0xbd3af235);
    MD5_II(c, d, a, b, x[ 2], 15, 0x2ad7d2bb);
    MD5_II(b, c, d, a, x[ 9], 21, 0xeb86d391);
    
    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
}

static void md5_update(uint8_t *input, size_t len, uint32_t state[4], uint64_t *count, uint8_t buffer[64]) {
    uint32_t index = (uint32_t)((*count >> 3) & 0x3F);
    *count += (uint64_t)len << 3;
    
    size_t part_len = 64 - index;
    if (len >= part_len) {
        memcpy(&buffer[index], input, part_len);
        md5_transform(state, buffer);
        for (size_t i = part_len; i + 63 < len; i += 64) {
            md5_transform(state, &input[i]);
        }
        index = 0;
    } else {
        part_len = len;
    }
    memcpy(&buffer[index], &input[len - part_len], part_len);
}

static void md5_final(uint8_t digest[16], uint32_t state[4], uint64_t *count, uint8_t buffer[64]) {
    uint32_t index = (uint32_t)((*count >> 3) & 0x3F);
    buffer[index++] = 0x80;
    
    uint32_t pad_len = (index < 56) ? (56 - index) : (120 - index);
    memset(&buffer[index], 0, pad_len);
    index += pad_len;
    
    uint64_t bits = *count;
    for (int i = 0; i < 8; i++) {
        buffer[index++] = (uint8_t)(bits & 0xFF);
        bits >>= 8;
    }
    
    md5_transform(state, buffer);
    
    for (int i = 0, j = 0; i < 4; i++, j += 4) {
        digest[j] = (uint8_t)(state[i] & 0xFF);
        digest[j+1] = (uint8_t)((state[i] >> 8) & 0xFF);
        digest[j+2] = (uint8_t)((state[i] >> 16) & 0xFF);
        digest[j+3] = (uint8_t)((state[i] >> 24) & 0xFF);
    }
}

/* ------------------------------------------------------------------------- */
/* Offline UUID Helper                                                        */
/* ------------------------------------------------------------------------- */

int protocol_26_3_get_offline_uuid_from_store(AccountStore *store, UUID out_uuid) {
    if (!store || !out_uuid) return -1;
    
    Account active;
    if (account_store_get_active(store, &active) != 0) return -1;
    
    return protocol_26_3_compute_offline_uuid(active.username, out_uuid);
}

/* ------------------------------------------------------------------------- */
/* Serialization (Encode Serverbound -> ByteBuf)                             */
/* ------------------------------------------------------------------------- */

int protocol_26_3_encode_handshake(ByteBuf *buf, const HandshakePacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    
    int32_t packet_id = 0x00;
    if (write_varint(buf, packet_id) != 0) return -1;
    if (write_varint(buf, pkt->protocol_version) != 0) return -1;
    if (write_string255(buf, &pkt->server_address) != 0) return -1;
    if (!bytebuf_write_u16(buf, pkt->server_port)) return -1;
    if (write_varint(buf, pkt->next_state) != 0) return -1;
    return 0;
}

int protocol_26_3_encode_status_request(ByteBuf *buf, const StatusRequestPacket *pkt) {
    (void)pkt;
    if (!buf) return PROTOCOL_26_3_EINVAL;
    if (write_varint(buf, 0x00) != 0) return -1;
    return 0;
}

int protocol_26_3_encode_ping_request(ByteBuf *buf, const PingRequestPacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    if (write_varint(buf, 0x01) != 0) return -1;
    if (!bytebuf_write_i64(buf, pkt->time)) return -1;
    return 0;
}

int protocol_26_3_encode_login_start(ByteBuf *buf, const LoginStartPacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    
    if (write_varint(buf, 0x00) != 0) return -1;
    if (write_string255(buf, &pkt->username) != 0) return -1;
    if (write_uuid(buf, pkt->uuid) != 0) return -1;
    return 0;
}

int protocol_26_3_encode_encryption_response(ByteBuf *buf, const EncryptionResponsePacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    
    if (write_varint(buf, 0x01) != 0) return -1;
    if (write_byte_array(buf, pkt->shared_secret, pkt->shared_secret_len) != 0) return -1;
    if (write_byte_array(buf, pkt->verify_token, pkt->verify_token_len) != 0) return -1;
    return 0;
}

int protocol_26_3_encode_login_plugin_response(ByteBuf *buf, const LoginPluginResponsePacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    
    if (write_varint(buf, 0x02) != 0) return -1;
    if (write_varint(buf, pkt->message_id) != 0) return -1;
    if (!bytebuf_write_u8(buf, pkt->successful)) return -1;
    if (pkt->data && pkt->data_len > 0) {
        if (write_byte_array(buf, pkt->data, pkt->data_len) != 0) return -1;
    } else {
        if (write_varint(buf, 0) != 0) return -1;
    }
    return 0;
}

int protocol_26_3_encode_login_acknowledged(ByteBuf *buf, const LoginAcknowledgedPacket *pkt) {
    (void)pkt;
    if (!buf) return PROTOCOL_26_3_EINVAL;
    if (write_varint(buf, 0x03) != 0) return -1;
    return 0;
}

int protocol_26_3_encode_cookie_response(ByteBuf *buf, const CookieResponsePacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    
    if (write_varint(buf, 0x04) != 0) return -1;
    if (write_string255(buf, &pkt->key) != 0) return -1;
    if (write_byte_array(buf, pkt->payload, pkt->payload_len) != 0) return -1;
    return 0;
}

int protocol_26_3_encode_client_information(ByteBuf *buf, const ClientInformationPacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    
    if (write_varint(buf, 0x00) != 0) return -1;
    if (write_string255(buf, &pkt->locale) != 0) return -1;
    if (!bytebuf_write_i8(buf, pkt->view_distance)) return -1;
    if (!bytebuf_write_i8(buf, pkt->chat_mode)) return -1;
    if (!bytebuf_write_u8(buf, pkt->chat_colors)) return -1;
    if (!bytebuf_write_u8(buf, pkt->displayed_skin_parts)) return -1;
    if (write_varint(buf, pkt->main_hand) != 0) return -1;
    if (!bytebuf_write_u8(buf, pkt->enable_text_filtering)) return -1;
    if (!bytebuf_write_u8(buf, pkt->allow_server_listings)) return -1;
    return 0;
}

int protocol_26_3_encode_config_cookie_response(ByteBuf *buf, const ConfigCookieResponsePacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    
    if (write_varint(buf, 0x01) != 0) return -1;
    if (write_string255(buf, &pkt->key) != 0) return -1;
    if (write_byte_array(buf, pkt->payload, pkt->payload_len) != 0) return -1;
    return 0;
}

int protocol_26_3_encode_plugin_response(ByteBuf *buf, const PluginResponsePacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    
    if (write_varint(buf, 0x02) != 0) return -1;
    if (write_varint(buf, pkt->message_id) != 0) return -1;
    if (!bytebuf_write_u8(buf, pkt->successful)) return -1;
    if (pkt->data && pkt->data_len > 0) {
        if (write_byte_array(buf, pkt->data, pkt->data_len) != 0) return -1;
    } else {
        if (write_varint(buf, 0) != 0) return -1;
    }
    return 0;
}

int protocol_26_3_encode_acknowledge_finish(ByteBuf *buf, const AcknowledgeFinishConfigurationPacket *pkt) {
    (void)pkt;
    if (!buf) return PROTOCOL_26_3_EINVAL;
    if (write_varint(buf, 0x03) != 0) return -1;
    return 0;
}

int protocol_26_3_encode_config_keep_alive(ByteBuf *buf, const ConfigKeepAlivePacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    if (write_varint(buf, 0x04) != 0) return -1;
    if (!bytebuf_write_i64(buf, pkt->id)) return -1;
    return 0;
}

int protocol_26_3_encode_config_pong(ByteBuf *buf, const ConfigPongPacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    if (write_varint(buf, 0x05) != 0) return -1;
    if (!bytebuf_write_i64(buf, pkt->id)) return -1;
    return 0;
}

int protocol_26_3_encode_login_start(ByteBuf *buf, const LoginStartPacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    
    if (write_varint(buf, 0x00) != 0) return -1;
    if (write_string255(buf, &pkt->username) != 0) return -1;
    if (write_uuid(buf, pkt->uuid) != 0) return -1;
    return 0;
}

int protocol_26_3_encode_confirm_teleportation(ByteBuf *buf, const ConfirmTeleportationPacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    if (write_varint(buf, 0x00) != 0) return -1;
    if (write_varint(buf, pkt->teleport_id) != 0) return -1;
    return 0;
}

int protocol_26_3_encode_attack(ByteBuf *buf, const AttackPacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    if (write_varint(buf, 0x01) != 0) return -1;
    if (write_varint(buf, pkt->entity_id) != 0) return -1;
    if (write_varint(buf, pkt->hand) != 0) return -1;
    return 0;
}

/* Additional encode functions for play packets */
int protocol_26_3_encode_set_player_position(ByteBuf *buf, const SetPlayerPositionPacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    if (write_varint(buf, 0x11) != 0) return -1;
    if (!bytebuf_write_double(buf, pkt->x)) return -1;
    if (!bytebuf_write_double(buf, pkt->y)) return -1;
    if (!bytebuf_write_double(buf, pkt->z)) return -1;
    if (!bytebuf_write_u8(buf, pkt->on_ground)) return -1;
    return 0;
}

int protocol_26_3_encode_set_player_rotation(ByteBuf *buf, const SetPlayerRotationPacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    if (write_varint(buf, 0x12) != 0) return -1;
    if (!bytebuf_write_float(buf, pkt->yaw)) return -1;
    if (!bytebuf_write_float(buf, pkt->pitch)) return -1;
    if (!bytebuf_write_u8(buf, pkt->on_ground)) return -1;
    return 0;
}

int protocol_26_3_encode_set_player_position_and_rotation(ByteBuf *buf, const SetPlayerPositionAndRotationPacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    if (write_varint(buf, 0x13) != 0) return -1;
    if (!bytebuf_write_double(buf, pkt->x)) return -1;
    if (!bytebuf_write_double(buf, pkt->y)) return -1;
    if (!bytebuf_write_double(buf, pkt->z)) return -1;
    if (!bytebuf_write_float(buf, pkt->yaw)) return -1;
    if (!bytebuf_write_float(buf, pkt->pitch)) return -1;
    if (!bytebuf_write_u8(buf, pkt->on_ground)) return -1;
    return 0;
}

int protocol_26_3_encode_player_action(ByteBuf *buf, const PlayerActionPacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    if (write_varint(buf, 0x14) != 0) return -1;
    if (write_varint(buf, pkt->status) != 0) return -1;
    if (write_position(buf, &pkt->position) != 0) return -1;
    if (!bytebuf_write_u8(buf, pkt->face)) return -1;
    if (write_varint(buf, pkt->sequence) != 0) return -1;
    return 0;
}

int protocol_26_3_encode_player_block_placement(ByteBuf *buf, const PlayerBlockPlacementPacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    if (write_varint(buf, 0x15) != 0) return -1;
    if (write_varint(buf, pkt->hand) != 0) return -1;
    if (write_position(buf, &pkt->position) != 0) return -1;
    if (!bytebuf_write_u8(buf, pkt->face)) return -1;
    if (!bytebuf_write_float(buf, pkt->cursor_x)) return -1;
    if (!bytebuf_write_float(buf, pkt->cursor_y)) return -1;
    if (!bytebuf_write_float(buf, pkt->cursor_z)) return -1;
    if (write_varint(buf, pkt->sequence) != 0) return -1;
    return 0;
}

int protocol_26_3_encode_held_item_change(ByteBuf *buf, const HeldItemChangePacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    if (write_varint(buf, 0x16) != 0) return -1;
    if (!bytebuf_write_i16(buf, pkt->slot)) return -1;
    return 0;
}

int protocol_26_3_encode_confirm_teleportation(ByteBuf *buf, const ConfirmTeleportationPacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    if (write_varint(buf, 0x00) != 0) return -1;
    if (write_varint(buf, pkt->teleport_id) != 0) return -1;
    return 0;
}

int protocol_26_3_encode_attack(ByteBuf *buf, const AttackPacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    if (write_varint(buf, 0x01) != 0) return -1;
    if (write_varint(buf, pkt->entity_id) != 0) return -1;
    if (write_varint(buf, pkt->hand) != 0) return -1;
    return 0;
}

int protocol_26_3_encode_chat_command(ByteBuf *buf, const ChatCommandPacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    if (write_varint(buf, 0x04) != 0) return -1;
    if (write_string32767(buf, &pkt->command) != 0) return -1;
    if (!bytebuf_write_i64(buf, pkt->timestamp)) return -1;
    if (!bytebuf_write_i64(buf, pkt->salt)) return -1;
    if (write_varint(buf, pkt->argument_count) != 0) return -1;
    return 0;
}

int protocol_26_3_encode_chat_message(ByteBuf *buf, const ChatMessageServerboundPacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    if (write_varint(buf, 0x05) != 0) return -1;
    if (write_string32767(buf, &pkt->message) != 0) return -1;
    if (!bytebuf_write_i64(buf, pkt->timestamp)) return -1;
    if (!bytebuf_write_i64(buf, pkt->salt)) return -1;
    return 0;
}

int protocol_26_3_encode_client_command(ByteBuf *buf, const ClientCommandPacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    if (write_varint(buf, 0x06) != 0) return -1;
    if (write_varint(buf, pkt->action_id) != 0) return -1;
    return 0;
}

int protocol_26_3_encode_client_information_play(ByteBuf *buf, const ClientInformationPacketPlay *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    if (write_varint(buf, 0x07) != 0) return -1;
    if (write_string255(buf, &pkt->locale) != 0) return -1;
    if (!bytebuf_write_i8(buf, pkt->view_distance)) return -1;
    if (!bytebuf_write_i8(buf, pkt->chat_mode)) return -1;
    if (!bytebuf_write_u8(buf, pkt->chat_colors)) return -1;
    if (!bytebuf_write_u8(buf, pkt->displayed_skin_parts)) return -1;
    if (write_varint(buf, pkt->main_hand) != 0) return -1;
    if (!bytebuf_write_u8(buf, pkt->enable_text_filtering)) return -1;
    if (!bytebuf_write_u8(buf, pkt->allow_server_listings)) return -1;
    return 0;
}

int protocol_26_3_encode_client_status(ByteBuf *buf, const ClientStatusPacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    if (write_varint(buf, 0x08) != 0) return -1;
    if (write_varint(buf, pkt->action_id) != 0) return -1;
    return 0;
}

int protocol_26_3_encode_player_action(ByteBuf *buf, const PlayerActionPacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    if (write_varint(buf, 0x14) != 0) return -1;
    if (write_varint(buf, pkt->status) != 0) return -1;
    if (write_position(buf, &pkt->position) != 0) return -1;
    if (!bytebuf_write_u8(buf, pkt->face)) return -1;
    if (write_varint(buf, pkt->sequence) != 0) return -1;
    return 0;
}

int protocol_26_3_encode_player_block_placement(ByteBuf *buf, const PlayerBlockPlacementPacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    if (write_varint(buf, 0x15) != 0) return -1;
    if (write_varint(buf, pkt->hand) != 0) return -1;
    if (write_position(buf, &pkt->position) != 0) return -1;
    if (!bytebuf_write_u8(buf, pkt->face)) return -1;
    if (!bytebuf_write_float(buf, pkt->cursor_x)) return -1;
    if (!bytebuf_write_float(buf, pkt->cursor_y)) return -1;
    if (!bytebuf_write_float(buf, pkt->cursor_z)) return -1;
    if (write_varint(buf, pkt->sequence) != 0) return -1;
    return 0;
}

int protocol_26_3_encode_held_item_change(ByteBuf *buf, const HeldItemChangePacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    if (write_varint(buf, 0x16) != 0) return -1;
    if (!bytebuf_write_i16(buf, pkt->slot)) return -1;
    return 0;
}

int protocol_26_3_encode_confirm_teleportation(ByteBuf *buf, const ConfirmTeleportationPacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    if (write_varint(buf, 0x00) != 0) return -1;
    if (write_varint(buf, pkt->teleport_id) != 0) return -1;
    return 0;
}

int protocol_26_3_encode_attack(ByteBuf *buf, const AttackPacket *pkt) {
    if (!buf || !pkt) return PROTOCOL_26_3_EINVAL;
    if (write_varint(buf, 0x01) != 0) return -1;
    if (write_varint(buf, pkt->entity_id) != 0) return -1;
    if (write_varint(buf, pkt->hand) != 0) return -1;
    return 0;
}

/* ------------------------------------------------------------------------- */
/* Deserialization (Decode Clientbound <- ByteBuf)                           */
/* ------------------------------------------------------------------------- */

static int read_uuid_safe(ByteBuf *buf, UUID out_uuid) {
    return bytebuf_read_bytes(buf, out_uuid, 16);
}

static int decode_status_response(ByteBuf *buf, void **out_pkt) {
    StatusResponsePacket *pkt = calloc(1, sizeof(StatusResponsePacket));
    if (!pkt) return -1;
    if (read_string32767(buf, &pkt->json_response) != 0) {
        free(pkt);
        return -1;
    }
    *out_pkt = pkt;
    return 0;
}

static int decode_pong_response(ByteBuf *buf, void **out_pkt) {
    PongResponsePacket *pkt = calloc(1, sizeof(PongResponsePacket));
    if (!pkt) return -1;
    if (!bytebuf_read_i64(buf, &pkt->time)) {
        free(pkt);
        return -1;
    }
    *out_pkt = pkt;
    return 0;
}

static int decode_login_disconnect(ByteBuf *buf, void **out_pkt) {
    LoginDisconnectPacket *pkt = calloc(1, sizeof(LoginDisconnectPacket));
    if (!pkt) return -1;
    if (read_string32767(buf, &pkt->reason) != 0) {
        free(pkt);
        return -1;
    }
    *out_pkt = pkt;
    return 0;
}

static int decode_encryption_request(ByteBuf *buf, void **out_pkt) {
    EncryptionRequestPacket *pkt = calloc(1, sizeof(EncryptionRequestPacket));
    if (!pkt) return -1;
    
    if (read_string255(buf, &pkt->server_id) != 0) {
        free(pkt);
        return -1;
    }
    
    int32_t key_len;
    if (read_varint(buf, &pkt->public_key_len) != 0) { free(pkt); return -1; }
    if (pkt->public_key_len < 0) { free(pkt); return -1; }
    pkt->public_key = malloc(pkt->public_key_len);
    if (!pkt->public_key) { free(pkt); return -1; }
    if (bytebuf_read_bytes(buf, pkt->public_key, pkt->public_key_len) != (int)pkt->public_key_len) {
        free(pkt->public_key);
        free(pkt);
        return -1;
    }
    
    if (read_varint(buf, &pkt->verify_token_len) != 0) { free(pkt->public_key); free(pkt); return -1; }
    if (pkt->verify_token_len < 0) { free(pkt->public_key); free(pkt); return -1; }
    pkt->verify_token = malloc(pkt->verify_token_len);
    if (!pkt->verify_token) { free(pkt->public_key); free(pkt); return -1; }
    if (bytebuf_read_bytes(buf, pkt->verify_token, pkt->verify_token_len) != (int)pkt->verify_token_len) {
        free(pkt->public_key);
        free(pkt->verify_token);
        free(pkt);
        return -1;
    }
    
    *out_pkt = pkt;
    return 0;
}

static int decode_login_success(ByteBuf *buf, void **out_pkt) {
    LoginSuccessPacket *pkt = calloc(1, sizeof(LoginSuccessPacket));
    if (!pkt) return -1;
    
    if (read_uuid_safe(buf, pkt->uuid) != 0) { free(pkt); return -1; }
    if (read_string255(buf, &pkt->username) != 0) { free(pkt); return -1; }
    
    /* Skip properties array for offline mode */
    int32_t prop_count;
    if (read_varint(buf, &prop_count) != 0) { free(pkt); return -1; }
    for (int i = 0; i < prop_count; i++) {
        String255 name, value, sig;
        if (read_string255(buf, &name) != 0 || read_string255(buf, &value) != 0) {
            free(pkt);
            return -1;
        }
        int8_t has_sig;
        if (!bytebuf_read_u8(buf, &has_sig)) { free(pkt); return -1; }
        if (has_sig) {
            if (read_string255(buf, &sig) != 0) { free(pkt); return -1; }
        }
    }
    
    *out_pkt = pkt;
    return 0;
}

static int decode_set_compression(ByteBuf *buf, void **out_pkt) {
    SetCompressionPacket *pkt = calloc(1, sizeof(SetCompressionPacket));
    if (!pkt) return -1;
    if (read_varint(buf, &pkt->threshold) != 0) {
        free(pkt);
        return -1;
    }
    *out_pkt = pkt;
    return 0;
}

static int decode_login_plugin_request(ByteBuf *buf, void **out_pkt) {
    LoginPluginRequestPacket *pkt = calloc(1, sizeof(LoginPluginRequestPacket));
    if (!pkt) return -1;
    
    if (read_varint(buf, &pkt->message_id) != 0) { free(pkt); return -1; }
    if (read_string255(buf, &pkt->channel) != 0) { free(pkt); return -1; }
    if (read_byte_array(buf, &pkt->data, &pkt->data_len) != 0) { free(pkt); return -1; }
    
    *out_pkt = pkt;
    return 0;
}

static int decode_cookie_request(ByteBuf *buf, void **out_pkt) {
    CookieRequestPacket *pkt = calloc(1, sizeof(CookieRequestPacket));
    if (!pkt) return -1;
    if (read_string255(buf, &pkt->key) != 0) { free(pkt); return -1; }
    *out_pkt = pkt;
    return 0;
}

static int decode_play_keep_alive(ByteBuf *buf, void **out_pkt) {
    PlayKeepAlivePacket *pkt = calloc(1, sizeof(PlayKeepAlivePacket));
    if (!pkt) return -1;
    if (!bytebuf_read_i64(buf, &pkt->id)) { free(pkt); return -1; }
    *out_pkt = pkt;
    return 0;
}

static int decode_chat_message(ByteBuf *buf, void **out_pkt) {
    ChatMessagePacket *pkt = calloc(1, sizeof(ChatMessagePacket));
    if (!pkt) return -1;
    if (read_string32767(buf, &pkt->json_content) != 0) { free(pkt); return -1; }
    if (!bytebuf_read_i8(buf, &pkt->position)) { free(pkt); return -1; }
    if (read_uuid_safe(buf, &pkt->sender) != 0) { free(pkt); return -1; }
    *out_pkt = pkt;
    return 0;
}

static int decode_play_disconnect(ByteBuf *buf, void **out_pkt) {
    PlayDisconnectPacket *pkt = calloc(1, sizeof(PlayDisconnectPacket));
    if (!pkt) return -1;
    if (read_string32767(buf, &pkt->reason) != 0) { free(pkt); return -1; }
    *out_pkt = pkt;
    return 0;
}

static int decode_synchronize_player_position(ByteBuf *buf, void **out_pkt) {
    SynchronizePlayerPositionPacket *pkt = calloc(1, sizeof(SynchronizePlayerPositionPacket));
    if (!pkt) return -1;
    if (!bytebuf_read_double(buf, &pkt->x)) { free(pkt); return -1; }
    if (!bytebuf_read_double(buf, &pkt->y)) { free(pkt); return -1; }
    if (!bytebuf_read_double(buf, &pkt->z)) { free(pkt); return -1; }
    if (!bytebuf_read_float(buf, &pkt->yaw)) { free(pkt); return -1; }
    if (!bytebuf_read_float(buf, &pkt->pitch)) { free(pkt); return -1; }
    if (!bytebuf_read_u8(buf, &pkt->flags)) { free(pkt); return -1; }
    if (read_varint(buf, &pkt->teleport_id) != 0) { free(pkt); return -1; }
    if (!bytebuf_read_u8(buf, &pkt->dismount)) { free(pkt); return -1; }
    *out_pkt = pkt;
    return 0;
}

static int decode_chat_message(ByteBuf *buf, void **out_pkt) {
    ChatMessagePacket *pkt = calloc(1, sizeof(ChatMessagePacket));
    if (!pkt) return -1;
    if (read_string32767(buf, &pkt->json_content) != 0) { free(pkt); return -1; }
    if (!bytebuf_read_i8(buf, &pkt->position)) { free(pkt); return -1; }
    if (read_uuid_safe(buf, &pkt->sender) != 0) { free(pkt); return -1; }
    *out_pkt = pkt;
    return 0;
}

static int decode_play_disconnect(ByteBuf *buf, void **out_pkt) {
    PlayDisconnectPacket *pkt = calloc(1, sizeof(PlayDisconnectPacket));
    if (!pkt) return -1;
    if (read_string32767(buf, &pkt->reason) != 0) { free(pkt); return -1; }
    *out_pkt = pkt;
    return 0;
}

/* ------------------------------------------------------------------------- */
/* Decoder Dispatch Table                                                    */
/* ------------------------------------------------------------------------- */

typedef int (*DecoderFunc)(ByteBuf*, void**);

typedef struct {
    ConnState state;
    int32_t packet_id;
    DecoderFunc func;
} DecoderEntry;

static const DecoderEntry DECODERS[] = {
    { CONN_STATUS, 0x00, decode_status_response },
    { CONN_STATUS, 0x01, decode_pong_response },
    { CONN_LOGIN, 0x00, decode_login_disconnect },
    { CONN_LOGIN, 0x01, decode_encryption_request },
    { CONN_LOGIN, 0x02, decode_login_success },
    { CONN_LOGIN, 0x03, decode_set_compression },
    { CONN_LOGIN, 0x04, decode_login_plugin_request },
    { CONN_LOGIN, 0x05, decode_cookie_request },
    { CONN_PLAY, 0x1F, decode_play_keep_alive },
    { CONN_PLAY, 0x0E, decode_chat_message },
    { CONN_PLAY, 0x1A, decode_play_disconnect },
    { CONN_PLAY, 0x31, decode_synchronize_player_position },
    { CONN_PLAY, 0x0E, decode_chat_message },
    { CONN_PLAY, 0x1A, decode_play_disconnect },
    /* Add more decoders as needed */
};

static const size_t DECODER_COUNT = sizeof(DECODERS) / sizeof(DECODERS[0]);

/* ------------------------------------------------------------------------- */
/* Public Decode API                                                         */
/* ------------------------------------------------------------------------- */

int protocol_26_3_decode_packet(ByteBuf *buf, ConnState state, int32_t packet_id, void **out_pkt) {
    if (!buf || !out_pkt) return PROTOCOL_26_3_EINVAL;
    
    for (size_t i = 0; i < DECODER_COUNT; i++) {
        if (DECODERS[i].state == state && DECODERS[i].packet_id == packet_id) {
            return DECODERS[i].func(buf, out_pkt);
        }
    }
    
    /* Unknown packet - skip it safely */
    return PROTOCOL_26_3_EBADPACKETID;
}

int protocol_26_3_skip_unknown_packet(ByteBuf *buf, ConnState state, int32_t packet_id, int32_t packet_length) {
    (void)state;
    (void)packet_id;
    
    if (!buf) return PROTOCOL_26_3_EINVAL;
    
    /* packet_length includes the packet ID (already read) + payload */
    /* We need to skip the remaining payload bytes */
    size_t to_skip = (size_t)packet_length;
    if (to_skip > bytebuf_readable_bytes(buf)) {
        return PROTOCOL_26_3_EUNEXPECTED_EOF;
    }
    
    buf->read_pos += to_skip;
    return 0;
}

/* ------------------------------------------------------------------------- */
/* Offline UUID from AccountStore                                            */
/* ------------------------------------------------------------------------- */

int protocol_26_3_get_offline_uuid_from_store(AccountStore *store, UUID out_uuid) {
    if (!store || !out_uuid) return -1;
    
    Account active;
    if (account_store_get_active(store, &active) != 0) return -1;
    
    return protocol_26_3_compute_offline_uuid(active.username, out_uuid);
}

/* ------------------------------------------------------------------------- */
/* Login Start with Offline UUID Integration                                 */
/* ------------------------------------------------------------------------- */

int protocol_26_3_create_login_start_from_store(AccountStore *store, ByteBuf *buf) {
    if (!store || !buf) return -1;
    
    Account active;
    if (account_store_get_active(store, &active) != 0) return -1;
    
    UUID uuid;
    if (protocol_26_3_compute_offline_uuid(active.username, uuid) != 0) return -1;
    
    LoginStartPacket pkt = {
        .username = {0},
        .uuid = {0}
    };
    
    size_t len = strlen(active.username);
    if (len > 255) return -1;
    memcpy(pkt.username.data, active.username, len);
    pkt.username.len = (uint16_t)len;
    memcpy(pkt.uuid, uuid, 16);
    
    return protocol_26_3_encode_login_start(buf, &pkt);
}