#include "protocol.h"
#include "endian_portable.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <assert.h>
#include <zlib.h>

/* ------------------------------------------------------------------------- */
/* Internal Constants                                                        */
/* ------------------------------------------------------------------------- */

#define PROTOCOL_DEFAULT_MAX_PACKET_SIZE (2 * 1024 * 1024)  /* 2 MB */
#define PROTOCOL_DEFAULT_READ_BUFFER_SIZE (16 * 1024)        /* 16 KB */
#define PROTOCOL_DEFAULT_COMPRESSION_THRESHOLD 256

/* Valid state transitions (from -> to) */
static const bool VALID_TRANSITIONS[5][5] = {
    /* From HANDSHAKING */  {false, true,  true,  false, false},
    /* From STATUS      */  {false, false, false, false, false},  /* Terminal */
    /* From LOGIN       */  {false, false, false, true,  true  },  /* Config or Play (legacy) */
    /* From CONFIGURATION */ {false, false, false, false, true  },
    /* From PLAY        */  {false, false, false, false, false},  /* Terminal */
};

/* Packet ID validity tables (min/max per state/direction) */
static const struct {
    ProtocolState state;
    PacketDirection dir;
    int32_t min_id;
    int32_t max_id;
} PACKET_ID_RANGES[] = {
    {PROTOCOL_STATE_HANDSHAKING,  PACKET_DIR_SERVERBOUND, 0x00, 0x00},
    {PROTOCOL_STATE_STATUS,       PACKET_DIR_CLIENTBOUND, 0x00, 0x01},
    {PROTOCOL_STATE_STATUS,       PACKET_DIR_SERVERBOUND, 0x00, 0x01},
    {PROTOCOL_STATE_LOGIN,        PACKET_DIR_CLIENTBOUND, 0x00, 0x04},
    {PROTOCOL_STATE_LOGIN,        PACKET_DIR_SERVERBOUND, 0x00, 0x03},
    {PROTOCOL_STATE_CONFIGURATION, PACKET_DIR_CLIENTBOUND, 0x00, 0x04},
    {PROTOCOL_STATE_CONFIGURATION, PACKET_DIR_SERVERBOUND, 0x00, 0x03},
    {PROTOCOL_STATE_PLAY,         PACKET_DIR_CLIENTBOUND, 0x00, 0x7F},
    {PROTOCOL_STATE_PLAY,         PACKET_DIR_SERVERBOUND, 0x00, 0x7F},
};

/* ------------------------------------------------------------------------- */
/* Internal Protocol Context                                                 */
/* ------------------------------------------------------------------------- */

struct ProtocolContext {
    NetSocket* socket;              /* Not owned */
    ProtocolConfig config;
    ProtocolState state;
    bool compression_enabled;
    int compression_threshold;

    /* Zlib compression streams */
    z_stream compress_stream;       /* For compressing outgoing packets */
    z_stream decompress_stream;     /* For decompressing incoming packets */
    bool compress_stream_valid;
    bool decompress_stream_valid;
    uint8_t* compress_buffer;       /* Temporary buffer for compression */
    size_t compress_buffer_size;
    uint8_t* decompress_buffer;     /* Temporary buffer for decompression */
    size_t decompress_buffer_size;

    /* Read buffer for partial packet handling */
    uint8_t* read_buffer;
    size_t read_buffer_size;
    size_t read_buffer_pos;         /* Valid data starts here */
    size_t read_buffer_len;         /* Valid data length */

    /* Player state (PLAY) */
    PlayerState player_state;

    /* Packet sequence counter */
    int32_t packet_sequence;

    /* Stats */
    uint64_t packets_sent;
    uint64_t packets_received;
    uint64_t bytes_sent;
    uint64_t bytes_received;
};

/* ------------------------------------------------------------------------- */
/* Default Configuration                                                     */
/* ------------------------------------------------------------------------- */

const ProtocolConfig PROTOCOL_DEFAULT_CONFIG = {
    .max_packet_size = PROTOCOL_DEFAULT_MAX_PACKET_SIZE,
    .read_buffer_size = PROTOCOL_DEFAULT_READ_BUFFER_SIZE,
    .enable_compression = false,
    .compression_threshold = PROTOCOL_DEFAULT_COMPRESSION_THRESHOLD,
    .strict_protocol = true
};

/* ------------------------------------------------------------------------- */
/* Internal Helpers                                                          */
/* ------------------------------------------------------------------------- */

static int protocol_ensure_read_buffer(ProtocolContext* ctx, size_t needed)
{
    if (!ctx->read_buffer) {
        ctx->read_buffer = malloc(ctx->config.read_buffer_size);
        if (!ctx->read_buffer) return PROTOCOL_ERROR;
        ctx->read_buffer_size = ctx->config.read_buffer_size;
        ctx->read_buffer_pos = 0;
        ctx->read_buffer_len = 0;
    }

    /* Shift existing data to front if needed */
    if (ctx->read_buffer_pos > 0 && ctx->read_buffer_len > 0) {
        memmove(ctx->read_buffer, ctx->read_buffer + ctx->read_buffer_pos, ctx->read_buffer_len);
        ctx->read_buffer_pos = 0;
    }

    /* Grow if needed */
    size_t available = ctx->read_buffer_size - ctx->read_buffer_len;
    if (available < needed) {
        size_t new_size = ctx->read_buffer_size * 2;
        while (new_size - ctx->read_buffer_len < needed) {
            new_size *= 2;
        }
        uint8_t* new_buf = realloc(ctx->read_buffer, new_size);
        if (!new_buf) return PROTOCOL_ERROR;
        ctx->read_buffer = new_buf;
        ctx->read_buffer_size = new_size;
    }

    return PROTOCOL_OK;
}

static int protocol_fill_read_buffer(ProtocolContext* ctx, size_t min_bytes)
{
    while (ctx->read_buffer_len < min_bytes) {
        size_t space = ctx->read_buffer_size - (ctx->read_buffer_pos + ctx->read_buffer_len);
        if (space == 0) {
            /* Buffer full - shift or grow */
            if (protocol_ensure_read_buffer(ctx, min_bytes) != PROTOCOL_OK) {
                return PROTOCOL_ERROR;
            }
            space = ctx->read_buffer_size - (ctx->read_buffer_pos + ctx->read_buffer_len);
        }

        size_t to_read = space;
        size_t received = 0;
        int result = net_socket_recv(ctx->socket, ctx->read_buffer + ctx->read_buffer_pos + ctx->read_buffer_len,
                                     to_read, &received);

        if (result == NET_SOCKET_EOF) {
            return PROTOCOL_EUNEXPECTED_EOF;
        }
        if (result == NET_SOCKET_EAGAIN) {
            return PROTOCOL_EAGAIN;
        }
        if (result != NET_SOCKET_OK) {
            return PROTOCOL_ERROR;
        }

        ctx->read_buffer_len += received;
        ctx->bytes_received += received;

        if (received == 0) {
            return PROTOCOL_EUNEXPECTED_EOF;
        }
    }
    return PROTOCOL_OK;
}

static int protocol_read_varint_from_buffer(ProtocolContext* ctx, int32_t* out_val, size_t* out_bytes_read)
{
    uint32_t result = 0;
    int shift = 0;
    size_t bytes_read = 0;

    while (bytes_read < 5) {
        if (ctx->read_buffer_len == 0) {
            int fill_result = protocol_fill_read_buffer(ctx, 1);
            if (fill_result != PROTOCOL_OK) return fill_result;
        }

        uint8_t byte = ctx->read_buffer[ctx->read_buffer_pos];
        ctx->read_buffer_pos++;
        ctx->read_buffer_len--;
        bytes_read++;

        result |= (uint32_t)(byte & 0x7F) << shift;

        if ((byte & 0x80) == 0) {
            *out_val = (int32_t)result;
            if (out_bytes_read) *out_bytes_read = bytes_read;
            return PROTOCOL_OK;
        }

        shift += 7;
    }

    /* Skip remaining continuation bytes */
    while (bytes_read < 10) {
        if (ctx->read_buffer_len == 0) {
            int fill_result = protocol_fill_read_buffer(ctx, 1);
            if (fill_result != PROTOCOL_OK) return fill_result;
        }
        uint8_t byte = ctx->read_buffer[ctx->read_buffer_pos];
        ctx->read_buffer_pos++;
        ctx->read_buffer_len--;
        bytes_read++;
        if ((byte & 0x80) == 0) break;
    }

    return PROTOCOL_EOVERFLOW;
}

static int protocol_consume_read_buffer(ProtocolContext* ctx, size_t bytes)
{
    if (bytes > ctx->read_buffer_len) return PROTOCOL_EINVAL;
    ctx->read_buffer_pos += bytes;
    ctx->read_buffer_len -= bytes;
    return PROTOCOL_OK;
}

static int protocol_read_exact_from_buffer(ProtocolContext* ctx, void* out_data, size_t len)
{
    uint8_t* dst = (uint8_t*)out_data;
    size_t remaining = len;

    while (remaining > 0) {
        if (ctx->read_buffer_len == 0) {
            int fill_result = protocol_fill_read_buffer(ctx, 1);
            if (fill_result != PROTOCOL_OK) return fill_result;
        }

        size_t to_copy = ctx->read_buffer_len < remaining ? ctx->read_buffer_len : remaining;
        memcpy(dst, ctx->read_buffer + ctx->read_buffer_pos, to_copy);
        ctx->read_buffer_pos += to_copy;
        ctx->read_buffer_len -= to_copy;
        dst += to_copy;
        remaining -= to_copy;
    }
    return PROTOCOL_OK;
}

/* ------------------------------------------------------------------------- */
/* State Management                                                          */
/* ------------------------------------------------------------------------- */

bool protocol_is_valid_transition(ProtocolState from, ProtocolState to)
{
    if (from >= 5 || to >= 5) return false;
    return VALID_TRANSITIONS[from][to];
}

int protocol_set_state(ProtocolContext* ctx, ProtocolState new_state)
{
    if (!ctx) return PROTOCOL_EINVAL;

    if (ctx->config.strict_protocol && !protocol_is_valid_transition(ctx->state, new_state)) {
        return PROTOCOL_EBADSTATE;
    }

    ctx->state = new_state;
    return PROTOCOL_OK;
}

ProtocolState protocol_get_state(const ProtocolContext* ctx)
{
    return ctx ? ctx->state : PROTOCOL_STATE_HANDSHAKING;
}

/* ------------------------------------------------------------------------- */
/* Context Lifecycle                                                         */
/* ------------------------------------------------------------------------- */

/* Initialize zlib compression stream */
static int protocol_init_compress_stream(ProtocolContext* ctx)
{
    if (ctx->compress_stream_valid) return PROTOCOL_OK;

    ctx->compress_stream.zalloc = Z_NULL;
    ctx->compress_stream.zfree = Z_NULL;
    ctx->compress_stream.opaque = Z_NULL;
    int result = deflateInit(&ctx->compress_stream, Z_DEFAULT_COMPRESSION);
    if (result != Z_OK) {
        return PROTOCOL_ECOMPRESSION;
    }

    /* Allocate compression buffer (max packet size + some overhead) */
    ctx->compress_buffer_size = ctx->config.max_packet_size + 1024;
    ctx->compress_buffer = malloc(ctx->compress_buffer_size);
    if (!ctx->compress_buffer) {
        deflateEnd(&ctx->compress_stream);
        return PROTOCOL_ECOMPRESSION;
    }

    ctx->compress_stream_valid = true;
    return PROTOCOL_OK;
}

/* Initialize zlib decompression stream */
static int protocol_init_decompress_stream(ProtocolContext* ctx)
{
    if (ctx->decompress_stream_valid) return PROTOCOL_OK;

    ctx->decompress_stream.zalloc = Z_NULL;
    ctx->decompress_stream.zfree = Z_NULL;
    ctx->decompress_stream.opaque = Z_NULL;
    int result = inflateInit(&ctx->decompress_stream);
    if (result != Z_OK) {
        return PROTOCOL_ECOMPRESSION;
    }

    /* Allocate decompression buffer */
    ctx->decompress_buffer_size = ctx->config.max_packet_size + 1024;
    ctx->decompress_buffer = malloc(ctx->decompress_buffer_size);
    if (!ctx->decompress_buffer) {
        inflateEnd(&ctx->decompress_stream);
        return PROTOCOL_ECOMPRESSION;
    }

    ctx->decompress_stream_valid = true;
    return PROTOCOL_OK;
}

void protocol_cleanup_compress_stream(ProtocolContext* ctx)
{
    if (ctx->compress_stream_valid) {
        deflateEnd(&ctx->compress_stream);
        ctx->compress_stream_valid = false;
    }
    if (ctx->compress_buffer) {
        free(ctx->compress_buffer);
        ctx->compress_buffer = NULL;
        ctx->compress_buffer_size = 0;
    }
}

void protocol_cleanup_decompress_stream(ProtocolContext* ctx)
{
    if (ctx->decompress_stream_valid) {
        inflateEnd(&ctx->decompress_stream);
        ctx->decompress_stream_valid = false;
    }
    if (ctx->decompress_buffer) {
        free(ctx->decompress_buffer);
        ctx->decompress_buffer = NULL;
        ctx->decompress_buffer_size = 0;
    }
}

/* Decompress data using zlib */
static int protocol_decompress(ProtocolContext* ctx, const uint8_t* in_data, size_t in_len,
                                uint8_t* out_data, size_t out_capacity, size_t* out_len)
{
    if (!ctx->decompress_stream_valid) {
        int result = protocol_init_decompress_stream(ctx);
        if (result != PROTOCOL_OK) return result;
    }

    ctx->decompress_stream.next_in = (Bytef*)in_data;
    ctx->decompress_stream.avail_in = (uInt)in_len;
    ctx->decompress_stream.next_out = (Bytef*)out_data;
    ctx->decompress_stream.avail_out = (uInt)out_capacity;

    int result = inflate(&ctx->decompress_stream, Z_SYNC_FLUSH);
    if (result != Z_OK && result != Z_STREAM_END) {
        return PROTOCOL_ECOMPRESSION;
    }

    *out_len = ctx->decompress_stream.total_out;
    return PROTOCOL_OK;
}

/* Compress data using zlib */
static int protocol_compress(ProtocolContext* ctx, const uint8_t* in_data, size_t in_len,
                              uint8_t* out_data, size_t out_capacity, size_t* out_len)
{
    if (!ctx->compress_stream_valid) {
        int result = protocol_init_compress_stream(ctx);
        if (result != PROTOCOL_OK) return result;
    }

    /* Reset the stream for new compression */
    deflateReset(&ctx->compress_stream);

    ctx->compress_stream.next_in = (Bytef*)in_data;
    ctx->compress_stream.avail_in = (uInt)in_len;
    ctx->compress_stream.next_out = (Bytef*)out_data;
    ctx->compress_stream.avail_out = (uInt)out_capacity;

    int result = deflate(&ctx->compress_stream, Z_SYNC_FLUSH);
    if (result != Z_OK) {
        return PROTOCOL_ECOMPRESSION;
    }

    *out_len = ctx->compress_stream.total_out;
    return PROTOCOL_OK;
}

int protocol_create(NetSocket* socket, const ProtocolConfig* config, ProtocolContext** out_ctx)
{
    if (!socket || !out_ctx) return PROTOCOL_EINVAL;

    ProtocolContext* ctx = calloc(1, sizeof(ProtocolContext));
    if (!ctx) return PROTOCOL_ERROR;

    ctx->socket = socket;
    ctx->config = config ? *config : PROTOCOL_DEFAULT_CONFIG;
    ctx->state = PROTOCOL_STATE_HANDSHAKING;
    ctx->compression_enabled = false;
    ctx->compression_threshold = ctx->config.compression_threshold;
    ctx->read_buffer = NULL;
    ctx->read_buffer_size = 0;
    ctx->read_buffer_pos = 0;
    ctx->read_buffer_len = 0;
    ctx->compress_stream_valid = false;
    ctx->decompress_stream_valid = false;
    ctx->compress_buffer = NULL;
    ctx->compress_buffer_size = 0;
    ctx->decompress_buffer = NULL;
    ctx->decompress_buffer_size = 0;

    /* Allocate read buffer */
    ctx->read_buffer = malloc(ctx->config.read_buffer_size);
    if (!ctx->read_buffer) {
        free(ctx);
        return PROTOCOL_ERROR;
    }
    ctx->read_buffer_size = ctx->config.read_buffer_size;

    ctx->packet_sequence = 0;

    *out_ctx = ctx;
    return PROTOCOL_OK;
}

void protocol_destroy(ProtocolContext* ctx)
{
    if (!ctx) return;

    protocol_cleanup_compress_stream(ctx);
    protocol_cleanup_decompress_stream(ctx);
    free(ctx->read_buffer);
    free(ctx);
}

NetSocket* protocol_get_socket(ProtocolContext* ctx)
{
    return ctx ? ctx->socket : NULL;
}

/* ------------------------------------------------------------------------- */
/* Packet Reading                                                            */
/* ------------------------------------------------------------------------- */

/* Read a complete packet, handling compression if enabled */
static int protocol_read_packet_internal(ProtocolContext* ctx, PacketHeader* out_header, ByteBuf** out_payload)
{
    if (!ctx) return PROTOCOL_EINVAL;

    /* Read packet length (VarInt) */
    int32_t packet_length = 0;
    size_t length_bytes = 0;
    int result = protocol_read_varint_from_buffer(ctx, &packet_length, &length_bytes);
    if (result != PROTOCOL_OK) return result;

    if (packet_length < 1) return PROTOCOL_EPROTOCOL;  /* Must have at least packet ID */
    if (packet_length > (int32_t)ctx->config.max_packet_size) return PROTOCOL_EOVERFLOW;

    /* Read compressed payload */
    ByteBuf* compressed_payload = NULL;
    if (packet_length > 0) {
        result = bytebuf_create((size_t)packet_length, &compressed_payload);
        if (result != 0) return PROTOCOL_ERROR;

        result = protocol_read_exact_from_buffer(ctx, compressed_payload->data, (size_t)packet_length);
        if (result != PROTOCOL_OK) {
            bytebuf_destroy(compressed_payload);
            return result;
        }
        compressed_payload->write_pos = (size_t)packet_length;
    } else {
        result = bytebuf_create(0, &compressed_payload);
        if (result != 0) return PROTOCOL_ERROR;
    }

    ByteBuf* payload = compressed_payload;

    /* If compression is enabled, decompress the payload */
    if (ctx->compression_enabled) {
        /* First VarInt in decompressed data is the uncompressed packet length (or 0) */
        size_t decompressed_len = 0;
        result = protocol_decompress(ctx, compressed_payload->data, compressed_payload->write_pos,
                                      ctx->decompress_buffer, ctx->decompress_buffer_size, &decompressed_len);
        if (result != PROTOCOL_OK) {
            bytebuf_destroy(compressed_payload);
            return result;
        }

        /* Parse the decompressed data: [VarInt uncompressed_len] [VarInt packet_id] [payload] */
        ByteBuf* decompressed_buf = NULL;
        result = bytebuf_wrap(ctx->decompress_buffer, decompressed_len, &decompressed_buf);
        if (result != 0) {
            bytebuf_destroy(compressed_payload);
            return PROTOCOL_ERROR;
        }

        /* Read uncompressed length (VarInt) - if 0, packet is uncompressed */
        int32_t uncompressed_len = 0;
        size_t uncomp_len_bytes = 0;
        result = bytebuf_read_varint(decompressed_buf, &uncompressed_len);
        if (result != 0) {
            bytebuf_destroy(compressed_payload);
            bytebuf_destroy(decompressed_buf);
            return result;
        }

        /* Read packet ID */
        int32_t packet_id = 0;
        result = bytebuf_read_varint(decompressed_buf, &packet_id);
        if (result != 0) {
            bytebuf_destroy(compressed_payload);
            bytebuf_destroy(decompressed_buf);
            return result;
        }

        /* Remaining is payload */
        size_t payload_len = bytebuf_readable_bytes(decompressed_buf);
        ByteBuf* payload = NULL;
        result = bytebuf_create(payload_len, &payload);
        if (result != 0) {
            bytebuf_destroy(compressed_payload);
            bytebuf_destroy(decompressed_buf);
            return PROTOCOL_ERROR;
        }
        result = bytebuf_read_bytes(decompressed_buf, payload->data, payload_len);
        if (result != 0) {
            bytebuf_destroy(compressed_payload);
            bytebuf_destroy(decompressed_buf);
            bytebuf_destroy(payload);
            return result;
        }
        payload->write_pos = payload_len;

        bytebuf_destroy(compressed_payload);
        bytebuf_destroy(decompressed_buf);

        /* Validate packet ID */
        if (ctx->config.strict_protocol) {
            result = protocol_validate_packet_id(ctx, packet_id, PACKET_DIR_SERVERBOUND);
            if (result != PROTOCOL_OK) {
                bytebuf_destroy(payload);
                return result;
            }
        }

        if (out_header) {
            out_header->packet_length = packet_length;
            out_header->packet_id = packet_id;
            out_header->state = ctx->state;
            out_header->direction = PACKET_DIR_SERVERBOUND;
        }

        if (out_payload) {
            *out_payload = payload;
        } else {
            bytebuf_destroy(payload);
        }

        ctx->packets_received++;
        return PROTOCOL_OK;
    }

    /* No compression - parse normally */
    /* Read packet ID (VarInt) */
    int32_t packet_id = 0;
    size_t id_bytes = 0;
    result = protocol_read_varint_from_buffer(ctx, &packet_id, &id_bytes);
    if (result != PROTOCOL_OK) {
        bytebuf_destroy(payload);
        return result;
    }

    /* Calculate payload length */
    int32_t payload_length = packet_length - (int32_t)(length_bytes + id_bytes);
    if (payload_length < 0) {
        bytebuf_destroy(payload);
        return PROTOCOL_EPROTOCOL;
    }

    /* Validate packet ID for current state (serverbound = receiving) */
    if (ctx->config.strict_protocol) {
        result = protocol_validate_packet_id(ctx, packet_id, PACKET_DIR_SERVERBOUND);
        if (result != PROTOCOL_OK) {
            bytebuf_destroy(payload);
            return result;
        }
    }

    /* Payload is already in the buffer (we read packet_length bytes which includes ID + payload) */
    /* But we already consumed the packet ID from the buffer, so we need to adjust */
    /* Actually, we read the packet_length bytes into compressed_payload, then parsed the ID from it */
    /* So the payload in compressed_payload starts after the ID */

    /* We need to extract the payload from compressed_payload after the ID */
    /* The compressed_payload contains: [VarInt packet_id] [payload] */
    /* We already read the packet_id, so the rest is payload */

    /* Actually, let's re-read from the original buffer since we consumed it */
    /* This is a bit tricky - we already read the compressed payload into a buffer */
    /* Let's just use the payload we already have */

    ByteBuf* final_payload = NULL;
    if (payload_length > 0) {
        result = bytebuf_create((size_t)payload_length, &final_payload);
        if (result != 0) {
            bytebuf_destroy(payload);
            return PROTOCOL_ERROR;
        }
        /* Copy payload from compressed_payload (after the ID bytes) */
        size_t id_varint_size = bytebuf_varint_size(packet_id);
        memcpy(final_payload->data, compressed_payload->data + id_varint_size, payload_length);
        final_payload->write_pos = (size_t)payload_length;
    } else {
        result = bytebuf_create(0, &final_payload);
        if (result != 0) {
            bytebuf_destroy(payload);
            return PROTOCOL_ERROR;
        }
    }

    bytebuf_destroy(payload);  /* The compressed_payload */

    if (out_header) {
        out_header->packet_length = packet_length;
        out_header->packet_id = packet_id;
        out_header->state = ctx->state;
        out_header->direction = PACKET_DIR_SERVERBOUND;
    }

    if (out_payload) {
        *out_payload = final_payload;
    } else {
        bytebuf_destroy(final_payload);
    }

    ctx->packets_received++;
    return PROTOCOL_OK;
}

int protocol_read_packet(ProtocolContext* ctx, PacketHeader* out_header, ByteBuf** out_payload)
{
    return protocol_read_packet_internal(ctx, out_header, out_payload);
}

int protocol_try_read_packet(ProtocolContext* ctx, PacketHeader* out_header, ByteBuf** out_payload)
{
    if (!ctx) return PROTOCOL_EINVAL;

    /* Save buffer state for rollback */
    size_t saved_pos = ctx->read_buffer_pos;
    size_t saved_len = ctx->read_buffer_len;

    int result = protocol_read_packet(ctx, out_header, out_payload);

    if (result == PROTOCOL_EAGAIN || result == PROTOCOL_EUNEXPECTED_EOF) {
        /* Restore buffer state */
        ctx->read_buffer_pos = saved_pos;
        ctx->read_buffer_len = saved_len;
    }

    return result;
}

int protocol_read_packet_blocking(ProtocolContext* ctx, PacketHeader* out_header, ByteBuf** out_payload)
{
    return protocol_read_packet(ctx, out_header, out_payload);
}

/* ------------------------------------------------------------------------- */
/* Packet Writing                                                            */
/* ------------------------------------------------------------------------- */

static int protocol_write_varint_to_socket(NetSocket* socket, int32_t val)
{
    uint8_t encoded[5];
    size_t count = 0;
    uint32_t uval = (uint32_t)val;

    do {
        if (count >= 5) return PROTOCOL_EOVERFLOW;
        uint8_t byte = uval & 0x7F;
        uval >>= 7;
        if (uval != 0) byte |= 0x80;
        encoded[count++] = byte;
    } while (uval != 0);

    size_t sent = 0;
    return net_socket_send_all(socket, encoded, count);
}

/* Write packet with optional compression */
static int protocol_write_packet_internal(ProtocolContext* ctx, int32_t packet_id, const ByteBuf* payload)
{
    if (!ctx || !payload) return PROTOCOL_EINVAL;

    /* Validate packet ID for current state (clientbound = sending) */
    if (ctx->config.strict_protocol) {
        int result = protocol_validate_packet_id(ctx, packet_id, PACKET_DIR_CLIENTBOUND);
        if (result != PROTOCOL_OK) return result;
    }

    /* Calculate packet length: packet_id (VarInt) + payload */
    size_t id_size = bytebuf_varint_size(packet_id);
    size_t payload_len = bytebuf_size(payload);
    size_t total_len = id_size + payload_len;

    if (total_len > ctx->config.max_packet_size) return PROTOCOL_EOVERFLOW;

    /* Check if we should compress */
    bool should_compress = ctx->compression_enabled && 
                           (int32_t)total_len >= ctx->compression_threshold;

    if (should_compress) {
        /* Build uncompressed packet: [VarInt packet_id] [payload] */
        ByteBuf* uncompressed = NULL;
        int result = bytebuf_create(total_len, &uncompressed);
        if (result != 0) return PROTOCOL_ERROR;

        result = bytebuf_write_varint(uncompressed, packet_id);
        if (result != 0) { bytebuf_destroy(uncompressed); return PROTOCOL_ERROR; }

        result = bytebuf_write_bytes(uncompressed, bytebuf_read_ptr(payload, NULL), payload_len);
        if (result != 0) { bytebuf_destroy(uncompressed); return PROTOCOL_ERROR; }

        /* Compress the packet */
        size_t compressed_len = 0;
        result = protocol_compress(ctx, uncompressed->data, uncompressed->write_pos,
                                    ctx->compress_buffer, ctx->compress_buffer_size, &compressed_len);
        if (result != PROTOCOL_OK) {
            bytebuf_destroy(uncompressed);
            return result;
        }

        /* Write compressed packet: [VarInt compressed_length] [compressed_data] */
        result = protocol_write_varint_to_socket(ctx->socket, (int32_t)compressed_len);
        if (result != NET_SOCKET_OK) {
            bytebuf_destroy(uncompressed);
            return PROTOCOL_ERROR;
        }

        result = net_socket_send_all(ctx->socket, ctx->compress_buffer, compressed_len);
        if (result != NET_SOCKET_OK) {
            bytebuf_destroy(uncompressed);
            return PROTOCOL_ERROR;
        }

        bytebuf_destroy(uncompressed);
        ctx->packets_sent++;
        ctx->bytes_sent += compressed_len + bytebuf_varint_size((int32_t)compressed_len);
        return PROTOCOL_OK;
    } else {
        /* No compression - write normally */
        /* Write packet length (VarInt) */
        int result = protocol_write_varint_to_socket(ctx->socket, (int32_t)total_len);
        if (result != NET_SOCKET_OK) return PROTOCOL_ERROR;

        /* Write packet ID (VarInt) */
        result = protocol_write_varint_to_socket(ctx->socket, packet_id);
        if (result != NET_SOCKET_OK) return PROTOCOL_ERROR;

        /* Write payload */
        if (payload_len > 0) {
            result = net_socket_send_all(ctx->socket, bytebuf_read_ptr(payload, NULL), payload_len);
            if (result != NET_SOCKET_OK) return PROTOCOL_ERROR;
        }

        ctx->packets_sent++;
        ctx->bytes_sent += total_len + bytebuf_varint_size((int32_t)total_len);
        return PROTOCOL_OK;
    }
}

int protocol_write_packet(ProtocolContext* ctx, int32_t packet_id, const ByteBuf* payload)
{
    return protocol_write_packet_internal(ctx, packet_id, payload);
}

int protocol_write_packet_with(ProtocolContext* ctx, int32_t packet_id,
                                int (*write_payload)(ByteBuf*, void*), void* user_data)
{
    if (!ctx || !write_payload) return PROTOCOL_EINVAL;

    ByteBuf* payload = NULL;
    int result = bytebuf_create(256, &payload);
    if (result != 0) return PROTOCOL_ERROR;

    result = write_payload(payload, user_data);
    if (result != 0) {
        bytebuf_destroy(payload);
        return PROTOCOL_ERROR;
    }

    result = protocol_write_packet(ctx, packet_id, payload);
    bytebuf_destroy(payload);
    return result;
}

int protocol_flush(ProtocolContext* ctx)
{
    if (!ctx) return PROTOCOL_EINVAL;
    /* NetSocket is unbuffered by default; no-op unless we add buffering */
    return PROTOCOL_OK;
}

/* ------------------------------------------------------------------------- */
/* Compression                                                               */
/* ------------------------------------------------------------------------- */

int protocol_set_compression(ProtocolContext* ctx, bool enable, int threshold)
{
    if (!ctx) return PROTOCOL_EINVAL;

    if (enable && !ctx->compression_enabled) {
        /* Initialize compression streams when enabling */
        int result = protocol_init_compress_stream(ctx);
        if (result != PROTOCOL_OK) return result;
        result = protocol_init_decompress_stream(ctx);
        if (result != PROTOCOL_OK) {
            protocol_cleanup_compress_stream(ctx);
            return result;
        }
    } else if (!enable && ctx->compression_enabled) {
        /* Cleanup when disabling */
        protocol_cleanup_compress_stream(ctx);
        protocol_cleanup_decompress_stream(ctx);
    }

    ctx->compression_enabled = enable;
    ctx->compression_threshold = threshold;
    return PROTOCOL_OK;
}

bool protocol_is_compression_enabled(const ProtocolContext* ctx)
{
    return ctx ? ctx->compression_enabled : false;
}

int protocol_get_compression_threshold(const ProtocolContext* ctx)
{
    return ctx ? ctx->compression_threshold : 0;
}

/* ------------------------------------------------------------------------- */
/* Packet ID Validation                                                      */
/* ------------------------------------------------------------------------- */

int protocol_validate_packet_id(const ProtocolContext* ctx, int32_t packet_id, PacketDirection direction)
{
    if (!ctx) return PROTOCOL_EINVAL;

    ProtocolState state = ctx->state;

    for (size_t i = 0; i < sizeof(PACKET_ID_RANGES)/sizeof(PACKET_ID_RANGES[0]); i++) {
        if (PACKET_ID_RANGES[i].state == state && PACKET_ID_RANGES[i].dir == direction) {
            if (packet_id >= PACKET_ID_RANGES[i].min_id && packet_id <= PACKET_ID_RANGES[i].max_id) {
                return PROTOCOL_OK;
            }
            return PROTOCOL_EBADPACKETID;
        }
    }

    /* No range defined for this state/direction - allow if not strict */
    if (!ctx->config.strict_protocol) return PROTOCOL_OK;
    return PROTOCOL_EBADPACKETID;
}

/* ------------------------------------------------------------------------- */
/* Packet Codecs - Handshake & Status                                        */
/* ------------------------------------------------------------------------- */

/* Helper struct for handshake args */
typedef struct {
    int32_t protocol_version;
    const char* server_address;
    uint16_t server_port;
    int32_t next_state;
} HandshakeArgs;

/* Callback for writing handshake payload */
static int protocol_write_handshake_cb(ByteBuf* buf, void* user_data)
{
    HandshakeArgs* args = (HandshakeArgs*)user_data;
    int result = bytebuf_write_varint(buf, args->protocol_version);
    if (result != 0) return result;
    result = bytebuf_write_string(buf, args->server_address);
    if (result != 0) return result;
    result = bytebuf_write_u16(buf, args->server_port);
    if (result != 0) return result;
    return bytebuf_write_varint(buf, args->next_state);
}

/**
 * @brief Write Handshake packet (serverbound, state=HANDSHAKING).
 *
 * Packet ID: 0x00
 * Fields: protocol_version (VarInt), server_address (String), server_port (Unsigned Short), next_state (VarInt)
 *
 * @param ctx Protocol context (must be in HANDSHAKING state).
 * @param protocol_version Minecraft protocol version (e.g., 765 for 1.20.4).
 * @param server_address Server hostname or IP (string).
 * @param server_port Server port (host byte order).
 * @param next_state Next state: 1=STATUS, 2=LOGIN.
 * @return 0 on success, non-zero on error.
 */
int protocol_write_handshake(ProtocolContext* ctx, int32_t protocol_version,
                              const char* server_address, uint16_t server_port,
                              int32_t next_state)
{
    if (!ctx) return PROTOCOL_EINVAL;
    if (ctx->state != PROTOCOL_STATE_HANDSHAKING) return PROTOCOL_EBADSTATE;

    HandshakeArgs args = {
        .protocol_version = protocol_version,
        .server_address = server_address,
        .server_port = server_port,
        .next_state = next_state
    };

    return protocol_write_packet_with(ctx, PKT_HANDSHAKE_HANDSHAKE,
                                       protocol_write_handshake_cb, &args);
}

/**
 * @brief Write Status Request packet (serverbound, state=STATUS).
 *
 * Packet ID: 0x00
 * Fields: none
 *
 * @param ctx Protocol context (must be in STATUS state).
 * @return 0 on success, non-zero on error.
 */
int protocol_write_status_request(ProtocolContext* ctx)
{
    if (!ctx) return PROTOCOL_EINVAL;
    if (ctx->state != PROTOCOL_STATE_STATUS) return PROTOCOL_EBADSTATE;

    ByteBuf* payload = NULL;
    int result = bytebuf_create(0, &payload);
    if (result != 0) return PROTOCOL_ERROR;

    result = protocol_write_packet(ctx, PKT_STATUS_REQUEST, payload);
    bytebuf_destroy(payload);
    return result;
}

/* Callback for writing ping request payload */
static int protocol_write_ping_request_cb(ByteBuf* buf, void* user_data)
{
    int64_t* payload = (int64_t*)user_data;
    return bytebuf_write_i64(buf, *payload);
}

/**
 * @brief Write Ping Request packet (serverbound, state=STATUS).
 *
 * Packet ID: 0x01
 * Fields: payload (Long) - timestamp in milliseconds
 *
 * @param ctx Protocol context (must be in STATUS state).
 * @param payload Timestamp to send (typically current time in ms).
 * @return 0 on success, non-zero on error.
 */
int protocol_write_ping_request(ProtocolContext* ctx, int64_t payload)
{
    if (!ctx) return PROTOCOL_EINVAL;
    if (ctx->state != PROTOCOL_STATE_STATUS) return PROTOCOL_EBADSTATE;

    return protocol_write_packet_with(ctx, PKT_STATUS_PING,
                                       protocol_write_ping_request_cb, &payload);
}

/**
 * @brief Parse Status Response packet (clientbound, state=STATUS).
 *
 * Packet ID: 0x00
 * Fields: json_response (String) - MOTD JSON
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @param out_json Buffer to receive JSON string (must be large enough).
 * @param max_len Size of out_json buffer.
 * @param out_len Pointer to receive actual JSON length (may be NULL).
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_status_response(ProtocolContext* ctx, const ByteBuf* payload,
                                    char* out_json, size_t max_len, size_t* out_len)
{
    (void)ctx;
    if (!payload || !out_json || max_len == 0) return PROTOCOL_EINVAL;

    return bytebuf_read_string((ByteBuf*)payload, out_json, max_len, out_len);
}

/**
 * @brief Parse Pong Response packet (clientbound, state=STATUS).
 *
 * Packet ID: 0x01
 * Fields: payload (Long) - same timestamp sent in Ping Request
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @param out_payload Pointer to receive payload value.
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_pong_response(ProtocolContext* ctx, const ByteBuf* payload, int64_t* out_payload)
{
    (void)ctx;
    if (!payload || !out_payload) return PROTOCOL_EINVAL;

    return bytebuf_read_i64((ByteBuf*)payload, out_payload);
}

/* ------------------------------------------------------------------------- */
/* Packet Codecs - Login                                                     */
/* ------------------------------------------------------------------------- */

/* Callback for writing Login Start payload */
static int protocol_write_login_start_cb(ByteBuf* buf, void* user_data)
{
    struct {
        const char* username;
        const ByteBufUUID* UUID16;
    }* args = (void*)user_data;

    int result = bytebuf_write_string(buf, args->username);
    if (result != 0) return result;
    return bytebuf_write_uuid(buf, args->UUID16);
}

/**
 * @brief Write Login Start packet (serverbound, state=LOGIN).
 *
 * Packet ID: 0x00
 * Fields: name (String), UUID16 (UUID16)
 *
 * @param ctx Protocol context (must be in LOGIN state).
 * @param username Player username (1-16 chars, alphanumeric/underscore).
 * @param UUID16 Player UUID16 (offline-mode UUID16 v3 from "OfflinePlayer:<username>").
 * @return 0 on success, non-zero on error.
 */
int protocol_write_login_start(ProtocolContext* ctx, const char* username, const ByteBufUUID* UUID16)
{
    if (!ctx) return PROTOCOL_EINVAL;
    if (ctx->state != PROTOCOL_STATE_LOGIN) return PROTOCOL_EBADSTATE;
    if (!username || !UUID16) return PROTOCOL_EINVAL;

    struct {
        const char* username;
        const ByteBufUUID* UUID16;
    } args = { .username = username, .UUID16 = UUID16 };

    return protocol_write_packet_with(ctx, PKT_LOGIN_LOGIN_START,
                                       protocol_write_login_start_cb, &args);
}

/**
 * @brief Write Login Acknowledge packet (serverbound, state=LOGIN or CONFIGURATION).
 *
 * Packet ID: 0x03 (LOGIN) / 0x02 (CONFIGURATION)
 * Fields: none (empty packet)
 *
 * @param ctx Protocol context (must be in LOGIN or CONFIGURATION state).
 * @return 0 on success, non-zero on error.
 */
int protocol_write_login_acknowledge(ProtocolContext* ctx)
{
    if (!ctx) return PROTOCOL_EINVAL;
    if (ctx->state != PROTOCOL_STATE_LOGIN && ctx->state != PROTOCOL_STATE_CONFIGURATION) {
        return PROTOCOL_EBADSTATE;
    }

    ByteBuf* payload = NULL;
    int result = bytebuf_create(0, &payload);
    if (result != 0) return PROTOCOL_ERROR;

    int packet_id = (ctx->state == PROTOCOL_STATE_LOGIN) ? PKT_LOGIN_ACKNOWLEDGED : PKT_CONFIG_ACKNOWLEDGE_FINISH;
    result = protocol_write_packet(ctx, packet_id, payload);
    bytebuf_destroy(payload);
    return result;
}

/**
 * @brief Parse Set Compression packet (clientbound, state=LOGIN).
 *
 * Packet ID: 0x03
 * Fields: threshold (VarInt) - max size before compression (negative = disable)
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @param out_threshold Pointer to receive threshold value.
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_set_compression(ProtocolContext* ctx, const ByteBuf* payload, int32_t* out_threshold)
{
    (void)ctx;
    if (!payload || !out_threshold) return PROTOCOL_EINVAL;

    return bytebuf_read_varint((ByteBuf*)payload, out_threshold);
}

/**
 * @brief Parse Login Success packet (clientbound, state=LOGIN).
 *
 * Packet ID: 0x02
 * Fields: UUID16 (UUID16), username (String), properties (array, optional)
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @param out_uuid Pointer to receive UUID16 (may be NULL).
 * @param out_username Buffer to receive username (may be NULL, max 17 bytes).
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_login_success(ProtocolContext* ctx, const ByteBuf* payload,
                                  ByteBufUUID* out_uuid, char* out_username)
{
    (void)ctx;
    if (!payload) return PROTOCOL_EINVAL;

    ByteBuf* buf = (ByteBuf*)payload;
    ByteBufUUID UUID16 = {0};
    char username[17] = {0};

    int result = bytebuf_read_uuid(buf, &UUID16);
    if (result != 0) return result;

    result = bytebuf_read_string(buf, username, sizeof(username), NULL);
    if (result != 0) return result;

    /* Skip properties array (we don't use it for offline mode) */
    /* Format: VarInt count, then for each: name (String), value (String), signature (String, optional) */
    int32_t prop_count = 0;
    result = bytebuf_read_varint(buf, &prop_count);
    if (result != 0) return result;

    for (int i = 0; i < prop_count; i++) {
        char prop_name[256], prop_value[256], prop_sig[512];
        bytebuf_read_string(buf, prop_name, sizeof(prop_name), NULL);
        bytebuf_read_string(buf, prop_value, sizeof(prop_value), NULL);
        bytebuf_read_string(buf, prop_sig, sizeof(prop_sig), NULL);  /* Optional, but we read anyway */
    }

    if (out_uuid) *out_uuid = UUID16;
    if (out_username) strncpy(out_username, username, 16);

    return PROTOCOL_OK;
}

/**
 * @brief Parse Disconnect packet (clientbound, any state).
 *
 * Packet ID: 0x00 (LOGIN), 0x03 (CONFIGURATION), 0x1A (PLAY)
 * Fields: reason (String - JSON chat component)
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @param out_reason Buffer to receive JSON reason string (may be NULL).
 * @param max_len Size of out_reason buffer.
 * @param out_len Pointer to receive actual length (may be NULL).
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_disconnect(ProtocolContext* ctx, const ByteBuf* payload,
                               char* out_reason, size_t max_len, size_t* out_len)
{
    (void)ctx;
    if (!payload || max_len == 0) return PROTOCOL_EINVAL;

    return bytebuf_read_string((ByteBuf*)payload, out_reason, max_len, out_len);
}

/**
 * @brief Parse Encryption Request packet (clientbound, state=LOGIN).
 *
 * Packet ID: 0x01
 * Fields: server_id (String, empty for offline), public_key (ByteArray), verify_token (ByteArray)
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @param out_server_id Buffer for server ID (may be NULL).
 * @param max_server_id_len Size of server_id buffer.
 * @param out_public_key Pointer to receive public key ByteBuf (owned by caller, may be NULL).
 * @param out_verify_token Pointer to receive verify token ByteBuf (owned by caller, may be NULL).
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_encryption_request(ProtocolContext* ctx, const ByteBuf* payload,
                                       char* out_server_id, size_t max_server_id_len,
                                       ByteBuf** out_public_key, ByteBuf** out_verify_token)
{
    (void)ctx;
    if (!payload) return PROTOCOL_EINVAL;

    ByteBuf* buf = (ByteBuf*)payload;

    /* Server ID (empty string for offline mode) */
    if (out_server_id && max_server_id_len > 0) {
        int result = bytebuf_read_string(buf, out_server_id, max_server_id_len, NULL);
        if (result != 0) return result;
    } else {
        /* Skip server_id */
        int32_t len = 0;
        bytebuf_read_varint(buf, &len);
        bytebuf_advance_read(buf, len);
    }

    /* Public Key (ByteArray: VarInt length + bytes) */
    if (out_public_key) {
        int32_t key_len = 0;
        int result = bytebuf_read_varint(buf, &key_len);
        if (result != 0) return result;
        if (key_len < 0) return PROTOCOL_EINVAL;

        result = bytebuf_create((size_t)key_len, out_public_key);
        if (result != 0) return result;
        result = bytebuf_read_bytes(buf, (*out_public_key)->data, (size_t)key_len);
        if (result != 0) { bytebuf_destroy(*out_public_key); return result; }
        (*out_public_key)->write_pos = (size_t)key_len;
    } else {
        /* Skip public key */
        int32_t key_len = 0;
        bytebuf_read_varint(buf, &key_len);
        bytebuf_advance_read(buf, key_len);
    }

    /* Verify Token (ByteArray: VarInt length + bytes) */
    if (out_verify_token) {
        int32_t token_len = 0;
        int result = bytebuf_read_varint(buf, &token_len);
        if (result != 0) return result;
        if (token_len < 0) return PROTOCOL_EINVAL;

        result = bytebuf_create((size_t)token_len, out_verify_token);
        if (result != 0) return result;
        result = bytebuf_read_bytes(buf, (*out_verify_token)->data, (size_t)token_len);
        if (result != 0) { bytebuf_destroy(*out_verify_token); return result; }
        (*out_verify_token)->write_pos = (size_t)token_len;
    } else {
        /* Skip verify token */
        int32_t token_len = 0;
        bytebuf_read_varint(buf, &token_len);
        bytebuf_advance_read(buf, token_len);
    }

    return PROTOCOL_OK;
}

/* ------------------------------------------------------------------------- */
/* Packet Codecs - Configuration                                             */
/* ------------------------------------------------------------------------- */

/* Callback for writing Client Information payload */
static int protocol_write_client_information_cb(ByteBuf* buf, void* user_data)
{
    struct {
        const char* locale;
        int8_t view_distance;
        int8_t chat_mode;
        bool chat_colors;
        uint8_t skin_parts;
        int32_t main_hand;
        bool text_filtering;
        bool server_listings;
    }* args = (void*)user_data;

    int result = bytebuf_write_string(buf, args->locale);
    if (result != 0) return result;
    result = bytebuf_write_i8(buf, args->view_distance);
    if (result != 0) return result;
    result = bytebuf_write_i8(buf, args->chat_mode);
    if (result != 0) return result;
    result = bytebuf_write_bool(buf, args->chat_colors);
    if (result != 0) return result;
    result = bytebuf_write_u8(buf, args->skin_parts);
    if (result != 0) return result;
    result = bytebuf_write_varint(buf, args->main_hand);
    if (result != 0) return result;
    result = bytebuf_write_bool(buf, args->text_filtering);
    if (result != 0) return result;
    return bytebuf_write_bool(buf, args->server_listings);
}

/**
 * @brief Write Client Information packet (serverbound, state=CONFIGURATION).
 *
 * Packet ID: 0x00
 * Fields: locale (String), view_distance (Byte), chat_mode (Byte),
 *         chat_colors (Boolean), displayed_skin_parts (Unsigned Byte),
 *         main_hand (VarInt), enable_text_filtering (Boolean),
 *         allow_server_listings (Boolean)
 *
 * @param ctx Protocol context (must be in CONFIGURATION state).
 * @param locale Language locale (e.g., "en_us").
 * @param view_distance View distance in chunks (2-32).
 * @param chat_mode Chat mode: 0=Enabled, 1=Commands Only, 2=Hidden.
 * @param chat_colors Whether chat colors are enabled.
 * @param skin_parts Bitmask of displayed skin parts.
 * @param main_hand 0=Left, 1=Right.
 * @param text_filtering Whether text filtering is enabled.
 * @param server_listings Whether to allow server listings.
 * @return 0 on success, non-zero on error.
 */
int protocol_write_client_information(ProtocolContext* ctx,
                                       const char* locale, int8_t view_distance,
                                       int8_t chat_mode, bool chat_colors,
                                       uint8_t skin_parts, int32_t main_hand,
                                       bool text_filtering, bool server_listings)
{
    if (!ctx) return PROTOCOL_EINVAL;
    if (ctx->state != PROTOCOL_STATE_CONFIGURATION) return PROTOCOL_EBADSTATE;
    if (!locale) return PROTOCOL_EINVAL;

    struct {
        const char* locale;
        int8_t view_distance;
        int8_t chat_mode;
        bool chat_colors;
        uint8_t skin_parts;
        int32_t main_hand;
        bool text_filtering;
        bool server_listings;
    } args = {
        .locale = locale,
        .view_distance = view_distance,
        .chat_mode = chat_mode,
        .chat_colors = chat_colors,
        .skin_parts = skin_parts,
        .main_hand = main_hand,
        .text_filtering = text_filtering,
        .server_listings = server_listings
    };

    return protocol_write_packet_with(ctx, PKT_CONFIG_CLIENT_INFORMATION,
                                       protocol_write_client_information_cb, &args);
}

/* Callback for writing Plugin Response payload */
static int protocol_write_plugin_response_cb(ByteBuf* buf, void* user_data)
{
    struct {
        int32_t message_id;
        bool successful;
        const uint8_t* data;
        size_t data_len;
    }* args = (void*)user_data;

    int result = bytebuf_write_varint(buf, args->message_id);
    if (result != 0) return result;
    result = bytebuf_write_bool(buf, args->successful);
    if (result != 0) return result;
    if (args->data && args->data_len > 0) {
        result = bytebuf_write_varint(buf, (int32_t)args->data_len);
        if (result != 0) return result;
        return bytebuf_write_bytes(buf, args->data, args->data_len);
    } else {
        /* No data - write length 0 */
        return bytebuf_write_varint(buf, 0);
    }
}

/**
 * @brief Write Plugin Response packet (serverbound, state=CONFIGURATION).
 *
 * Packet ID: 0x01
 * Fields: message_id (VarInt), successful (Boolean), data (ByteArray, optional)
 *
 * @param ctx Protocol context (must be in CONFIGURATION state).
 * @param message_id ID from Plugin Request.
 * @param successful Whether the request was handled successfully.
 * @param data Optional response data (NULL if none).
 * @param data_len Length of response data.
 * @return 0 on success, non-zero on error.
 */
int protocol_write_plugin_response(ProtocolContext* ctx, int32_t message_id,
                                    bool successful, const uint8_t* data, size_t data_len)
{
    if (!ctx) return PROTOCOL_EINVAL;
    if (ctx->state != PROTOCOL_STATE_CONFIGURATION) return PROTOCOL_EBADSTATE;

    struct {
        int32_t message_id;
        bool successful;
        const uint8_t* data;
        size_t data_len;
    } args = {
        .message_id = message_id,
        .successful = successful,
        .data = data,
        .data_len = data_len
    };

    return protocol_write_packet_with(ctx, PKT_CONFIG_PLUGIN_RESPONSE,
                                       protocol_write_plugin_response_cb, &args);
}

/**
 * @brief Write Acknowledge Finish Configuration packet (serverbound, state=CONFIGURATION).
 *
 * Packet ID: 0x02
 * Fields: none (empty packet)
 *
 * @param ctx Protocol context (must be in CONFIGURATION state).
 * @return 0 on success, non-zero on error.
 */
int protocol_write_acknowledge_finish_configuration(ProtocolContext* ctx)
{
    if (!ctx) return PROTOCOL_EINVAL;
    if (ctx->state != PROTOCOL_STATE_CONFIGURATION) return PROTOCOL_EBADSTATE;

    ByteBuf* payload = NULL;
    int result = bytebuf_create(0, &payload);
    if (result != 0) return PROTOCOL_ERROR;

    result = protocol_write_packet(ctx, PKT_CONFIG_ACKNOWLEDGE_FINISH, payload);
    bytebuf_destroy(payload);
    return result;
}

/* Callback for writing Keep Alive payload */
static int protocol_write_keep_alive_cb(ByteBuf* buf, void* user_data)
{
    int64_t* id = (int64_t*)user_data;
    return bytebuf_write_i64(buf, *id);
}

/**
 * @brief Write Keep Alive packet (serverbound, state=CONFIGURATION or PLAY).
 *
 * Packet ID: 0x03 (CONFIGURATION) / 0x0F (PLAY)
 * Fields: keep_alive_id (Long)
 *
 * @param ctx Protocol context (must be in CONFIGURATION or PLAY state).
 * @param keep_alive_id The ID to echo back (from server's Keep Alive).
 * @return 0 on success, non-zero on error.
 */
int protocol_write_keep_alive(ProtocolContext* ctx, int64_t keep_alive_id)
{
    if (!ctx) return PROTOCOL_EINVAL;
    if (ctx->state != PROTOCOL_STATE_CONFIGURATION && ctx->state != PROTOCOL_STATE_PLAY) {
        return PROTOCOL_EBADSTATE;
    }

    int packet_id = (ctx->state == PROTOCOL_STATE_CONFIGURATION) ? PKT_CONFIG_KEEP_ALIVE : PKT_PLAY_KEEP_ALIVE;

    return protocol_write_packet_with(ctx, packet_id,
                                       protocol_write_keep_alive_cb, &keep_alive_id);
}

/**
 * @brief Parse Registry Data packet (clientbound, state=CONFIGURATION).
 *
 * Packet ID: 0x00
 * Fields: registry_id (String), entries (Array of {name (String), data (NBT)})
 *
 * This is a complex packet with NBT data. This function provides basic parsing
 * to skip over it and extract the registry ID for logging.
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @param out_registry_id Buffer to receive registry ID (may be NULL, max 256 bytes).
 * @param max_id_len Size of registry_id buffer.
 * @param out_entry_count Pointer to receive entry count (may be NULL).
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_registry_data(ProtocolContext* ctx, const ByteBuf* payload,
                                  char* out_registry_id, size_t max_id_len,
                                  int32_t* out_entry_count)
{
    (void)ctx;
    if (!payload) return PROTOCOL_EINVAL;

    ByteBuf* buf = (ByteBuf*)payload;

    /* Read registry ID */
    if (out_registry_id && max_id_len > 0) {
        int result = bytebuf_read_string(buf, out_registry_id, max_id_len, NULL);
        if (result != 0) return result;
    } else {
        /* Skip registry ID */
        int32_t len = 0;
        bytebuf_read_varint(buf, &len);
        bytebuf_advance_read(buf, len);
    }

    /* Read entry count */
    int32_t entry_count = 0;
    int result = bytebuf_read_varint(buf, &entry_count);
    if (result != 0) return result;

    if (out_entry_count) *out_entry_count = entry_count;

    /* Skip entries (each: name String + NBT data) */
    /* For simplicity, we just skip the raw bytes since NBT parsing is complex */
    /* In a full implementation, you'd parse NBT here */
    for (int i = 0; i < entry_count; i++) {
        /* Skip name */
        int32_t name_len = 0;
        bytebuf_read_varint(buf, &name_len);
        bytebuf_advance_read(buf, name_len);

        /* Skip NBT data - this is complex, just try to skip a reasonable amount */
        /* NBT starts with a tag ID byte, then name, then data */
        /* We'll just skip until we can't read more or hit end */
        while (bytebuf_readable_bytes(buf) > 0) {
            uint8_t tag_id;
            if (bytebuf_read_u8(buf, &tag_id) != 0) break;
            if (tag_id == 0) break;  /* TAG_End */
            /* Skip name */
            int32_t n = 0;
            bytebuf_read_varint(buf, &n);
            bytebuf_advance_read(buf, n);
            /* For a real implementation, recursively skip NBT data */
            /* This is a simplified version */
        }
    }

    return PROTOCOL_OK;
}

/**
 * @brief Parse Finish Configuration packet (clientbound, state=CONFIGURATION).
 *
 * Packet ID: 0x01
 * Fields: none (empty packet)
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet (should be empty).
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_finish_configuration(ProtocolContext* ctx, const ByteBuf* payload)
{
    (void)ctx;
    (void)payload;
    /* Empty packet - nothing to parse */
    return PROTOCOL_OK;
}

/**
 * @brief Parse Plugin Request packet (clientbound, state=CONFIGURATION).
 *
 * Packet ID: 0x02
 * Fields: message_id (VarInt), channel (String), data (ByteArray)
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @param out_message_id Pointer to receive message ID.
 * @param out_channel Buffer to receive channel name (may be NULL, max 256 bytes).
 * @param max_channel_len Size of channel buffer.
 * @param out_data Pointer to receive data ByteBuf (owned by caller, may be NULL).
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_plugin_request(ProtocolContext* ctx, const ByteBuf* payload,
                                   int32_t* out_message_id,
                                   char* out_channel, size_t max_channel_len,
                                   ByteBuf** out_data)
{
    (void)ctx;
    if (!payload || !out_message_id) return PROTOCOL_EINVAL;

    ByteBuf* buf = (ByteBuf*)payload;

    int result = bytebuf_read_varint(buf, out_message_id);
    if (result != 0) return result;

    if (out_channel && max_channel_len > 0) {
        result = bytebuf_read_string(buf, out_channel, max_channel_len, NULL);
        if (result != 0) return result;
    } else {
        /* Skip channel */
        int32_t len = 0;
        bytebuf_read_varint(buf, &len);
        bytebuf_advance_read(buf, len);
    }

    if (out_data) {
        int32_t data_len = 0;
        result = bytebuf_read_varint(buf, &data_len);
        if (result != 0) return result;
        if (data_len < 0) return PROTOCOL_EINVAL;

        result = bytebuf_create((size_t)data_len, out_data);
        if (result != 0) return result;
        result = bytebuf_read_bytes(buf, (*out_data)->data, (size_t)data_len);
        if (result != 0) { bytebuf_destroy(*out_data); return result; }
        (*out_data)->write_pos = (size_t)data_len;
    } else {
        /* Skip data */
        int32_t data_len = 0;
        bytebuf_read_varint(buf, &data_len);
        bytebuf_advance_read(buf, data_len);
    }

    return PROTOCOL_OK;
}

/**
 * @brief Parse Disconnect packet (clientbound, state=CONFIGURATION).
 *
 * Packet ID: 0x03
 * Fields: reason (String - JSON chat component)
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @param out_reason Buffer to receive JSON reason string (may be NULL).
 * @param max_len Size of out_reason buffer.
 * @param out_len Pointer to receive actual length (may be NULL).
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_config_disconnect(ProtocolContext* ctx, const ByteBuf* payload,
                                      char* out_reason, size_t max_len, size_t* out_len)
{
    (void)ctx;
    if (!payload || max_len == 0) return PROTOCOL_EINVAL;

    return bytebuf_read_string((ByteBuf*)payload, out_reason, max_len, out_len);
}

/**
 * @brief Parse Keep Alive packet (clientbound, state=CONFIGURATION).
 *
 * Packet ID: 0x04
 * Fields: keep_alive_id (Long)
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @param out_keep_alive_id Pointer to receive keep alive ID.
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_config_keep_alive(ProtocolContext* ctx, const ByteBuf* payload, int64_t* out_keep_alive_id)
{
    (void)ctx;
    if (!payload || !out_keep_alive_id) return PROTOCOL_EINVAL;

    return bytebuf_read_i64((ByteBuf*)payload, out_keep_alive_id);
}

/* ------------------------------------------------------------------------- */
/* Player State Accessors                                                    */
/* ------------------------------------------------------------------------- */

PlayerState* protocol_get_player_state(ProtocolContext* ctx)
{
    if (!ctx || ctx->state != PROTOCOL_STATE_PLAY) return NULL;
    return &ctx->player_state;
}

const PlayerState* protocol_get_const_player_state(const ProtocolContext* ctx)
{
    if (!ctx || ctx->state != PROTOCOL_STATE_PLAY) return NULL;
    return &ctx->player_state;
}

/* ------------------------------------------------------------------------- */
/* Packet Codecs - Play (Clientbound)                                        */
/* ------------------------------------------------------------------------- */

/**
 * @brief Parse Keep Alive packet (clientbound, state=PLAY).
 *
 * Packet ID: 0x1F
 * Fields: keep_alive_id (Long)
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @param out_keep_alive_id Pointer to receive keep alive ID.
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_play_keep_alive(ProtocolContext* ctx, const ByteBuf* payload, int64_t* out_keep_alive_id)
{
    (void)ctx;
    if (!payload || !out_keep_alive_id) return PROTOCOL_EINVAL;

    return bytebuf_read_i64((ByteBuf*)payload, out_keep_alive_id);
}

/* Callback for protocol_write_play_keep_alive */
static int protocol_write_keep_alive_payload(ByteBuf* buf, void* user_data)
{
    int64_t* id = (int64_t*)user_data;
    return bytebuf_write_i64(buf, *id);
}

/* Callback for protocol_write_teleport_confirm */
static int protocol_write_teleport_confirm_payload(ByteBuf* buf, void* user_data)
{
    int32_t* id = (int32_t*)user_data;
    return bytebuf_write_varint(buf, *id);
}

/**
 * @brief Write Keep Alive response packet (serverbound, state=PLAY).
 *
 * Packet ID: 0x0F
 * Fields: keep_alive_id (Long) - must match server's ID
 *
 * @param ctx Protocol context (must be in PLAY state).
 * @param keep_alive_id The ID to echo back.
 * @return 0 on success, non-zero on error.
 */
int protocol_write_play_keep_alive(ProtocolContext* ctx, int64_t keep_alive_id)
{
    if (!ctx) return PROTOCOL_EINVAL;
    if (ctx->state != PROTOCOL_STATE_PLAY) return PROTOCOL_EBADSTATE;

    return protocol_write_packet_with(ctx, PKT_PLAY_KEEP_ALIVE,
        protocol_write_keep_alive_payload, &keep_alive_id);
}

/**
 * @brief Parse Synchronize Player Position packet (clientbound, state=PLAY).
 *
 * Packet ID: 0x31
 * Fields: x (Double), y (Double), z (Double), yaw (Float), pitch (Float),
 *         flags (Unsigned Byte), teleport_id (VarInt), dismount (Boolean)
 *
 * Updates internal PlayerState and returns teleport_id for confirmation.
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @param out_teleport_id Pointer to receive teleport ID (for confirmation).
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_synchronize_player_position(ProtocolContext* ctx, const ByteBuf* payload, int32_t* out_teleport_id)
{
    if (!ctx || !payload || !out_teleport_id) return PROTOCOL_EINVAL;

    ByteBuf* buf = (ByteBuf*)payload;
    PlayerState* player = &ctx->player_state;

    /* Position */
    int result = bytebuf_read_double(buf, &player->x);
    if (result != 0) return result;
    result = bytebuf_read_double(buf, &player->y);
    if (result != 0) return result;
    result = bytebuf_read_double(buf, &player->z);
    if (result != 0) return result;

    /* Rotation */
    result = bytebuf_read_float(buf, &player->yaw);
    if (result != 0) return result;
    result = bytebuf_read_float(buf, &player->pitch);
    if (result != 0) return result;

    /* Flags (byte) */
    uint8_t flags = 0;
    result = bytebuf_read_u8(buf, &flags);
    if (result != 0) return result;
    player->on_ground = (flags & 0x01) != 0;

    /* Teleport ID */
    result = bytebuf_read_varint(buf, out_teleport_id);
    if (result != 0) return result;
    player->teleport_id = *out_teleport_id;
    player->teleport_pending = true;

    /* Dismount (boolean) */
    bool dismount = false;
    result = bytebuf_read_bool(buf, &dismount);
    if (result != 0) return result;

    player->state_valid = true;
    player->last_update_tick++;  /* Simple tick counter */

    return PROTOCOL_OK;
}

/**
 * @brief Write Teleport Confirm packet (serverbound, state=PLAY).
 *
 * Packet ID: 0x00
 * Fields: teleport_id (VarInt) - ID from Synchronize Player Position
 *
 * @param ctx Protocol context (must be in PLAY state).
 * @param teleport_id Teleport ID to confirm.
 * @return 0 on success, non-zero on error.
 */
int protocol_write_teleport_confirm(ProtocolContext* ctx, int32_t teleport_id)
{
    if (!ctx) return PROTOCOL_EINVAL;
    if (ctx->state != PROTOCOL_STATE_PLAY) return PROTOCOL_EBADSTATE;

    return protocol_write_packet_with(ctx, PKT_PLAY_TELEPORT_CONFIRM,
        protocol_write_teleport_confirm_payload, &teleport_id);
}

/**
 * @brief Parse Spawn Player packet (clientbound, state=PLAY).
 *
 * Packet ID: 0x01
 * Fields: entity_id (VarInt), UUID16 (UUID16), x (Double), y (Double), z (Double),
 *         yaw (Float), pitch (Float)
 *
 * Updates internal PlayerState if this is our player.
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @param out_entity_id Pointer to receive entity ID (may be NULL).
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_spawn_player(ProtocolContext* ctx, const ByteBuf* payload, int32_t* out_entity_id)
{
    if (!ctx || !payload) return PROTOCOL_EINVAL;

    ByteBuf* buf = (ByteBuf*)payload;
    PlayerState* player = &ctx->player_state;

    int32_t entity_id = 0;
    int result = bytebuf_read_varint(buf, &entity_id);
    if (result != 0) return result;

    if (out_entity_id) *out_entity_id = entity_id;

    /* If this is our player (first spawn or matching entity_id), update state */
    if (!player->state_valid || player->entity_id == entity_id) {
        player->entity_id = entity_id;

        /* UUID16 */
        result = bytebuf_read_uuid(buf, &player->UUID16);
        if (result != 0) return result;

        /* Position */
        result = bytebuf_read_double(buf, &player->x);
        if (result != 0) return result;
        result = bytebuf_read_double(buf, &player->y);
        if (result != 0) return result;
        result = bytebuf_read_double(buf, &player->z);
        if (result != 0) return result;

        /* Rotation */
        result = bytebuf_read_float(buf, &player->yaw);
        if (result != 0) return result;
        result = bytebuf_read_float(buf, &player->pitch);
        if (result != 0) return result;

        player->state_valid = true;
        player->last_update_tick++;
    } else {
        /* Skip UUID16 and position/rotation for other players */
        int32_t skip_len = 16 + 8 + 8 + 8 + 4 + 4; /* UUID16 + 3 doubles + 2 floats */
        bytebuf_advance_read(buf, skip_len);
    }

    return PROTOCOL_OK;
}

/**
 * @brief Parse Set Player Health packet (clientbound, state=PLAY).
 *
 * Packet ID: 0x41 (approximate, varies by version)
 * Fields: health (Float), food (VarInt), food_saturation (Float)
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_set_health(ProtocolContext* ctx, const ByteBuf* payload)
{
    if (!ctx || !payload) return PROTOCOL_EINVAL;

    ByteBuf* buf = (ByteBuf*)payload;
    PlayerState* player = &ctx->player_state;

    int result = bytebuf_read_float(buf, &player->health);
    if (result != 0) return result;

    int32_t food = 0;
    result = bytebuf_read_varint(buf, &food);
    if (result != 0) return result;
    player->food = (float)food;

    result = bytebuf_read_float(buf, &player->food_saturation);
    if (result != 0) return result;

    return PROTOCOL_OK;
}

/**
 * @brief Parse Respawn packet (clientbound, state=PLAY).
 *
 * Packet ID: varies by version
 * Fields: dimension (Int), difficulty (Byte), game_mode (Unsigned Byte),
 *         level_type (String), seed (Long, optional), ...
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_respawn(ProtocolContext* ctx, const ByteBuf* payload)
{
    if (!ctx || !payload) return PROTOCOL_EINVAL;

    ByteBuf* buf = (ByteBuf*)payload;
    PlayerState* player = &ctx->player_state;

    int32_t dimension = 0;
    int result = bytebuf_read_i32(buf, &dimension);
    if (result != 0) return result;
    player->dimension = dimension;

    uint8_t difficulty = 0;
    result = bytebuf_read_u8(buf, &difficulty);
    if (result != 0) return result;

    uint8_t game_mode = 0;
    result = bytebuf_read_u8(buf, &game_mode);
    if (result != 0) return result;
    player->game_mode = (int32_t)game_mode;

    /* Level type (string) - skip or read */
    char level_type[64];
    result = bytebuf_read_string(buf, level_type, sizeof(level_type), NULL);
    if (result != 0) return result;

    /* Reset position */
    player->x = player->y = player->z = 0;
    player->yaw = player->pitch = 0;
    player->on_ground = true;
    player->health = 20.0f;
    player->food = 20.0f;
    player->food_saturation = 5.0f;

    player->state_valid = true;
    player->last_update_tick++;

    return PROTOCOL_OK;
}

/* ------------------------------------------------------------------------- */
/* Packet Codecs - Play (Clientbound) - Chunk & Block Updates                */
/* ------------------------------------------------------------------------- */

/* ------------------------------------------------------------------------- */
/* Paletted/Bit-packed Data Helpers                                          */
/* ------------------------------------------------------------------------- */

static int protocol_read_palette(ByteBuf* buf, uint32_t** out_palette, int32_t* out_size)
{
    int32_t palette_size = 0;
    int result = bytebuf_read_varint(buf, &palette_size);
    if (result != 0) return result;
    
    if (palette_size < 0 || palette_size > 4096) {
        return PROTOCOL_EPROTOCOL;
    }
    
    uint32_t* palette = malloc(palette_size * sizeof(uint32_t));
    if (!palette) return PROTOCOL_ERROR;
    
    for (int32_t i = 0; i < palette_size; i++) {
        int32_t val = 0;
        result = bytebuf_read_varint(buf, &val);
        if (result != 0) {
            free(palette);
            return result;
        }
        palette[i] = (uint32_t)val;
    }
    
    *out_palette = palette;
    *out_size = palette_size;
    return PROTOCOL_OK;
}

static int protocol_read_bitpacked_data(ByteBuf* buf, int bits_per_block, int block_count,
                                         uint64_t** out_data, size_t* out_data_len)
{
    if (bits_per_block < 4) bits_per_block = 4;
    if (bits_per_block > 16) bits_per_block = 16;  /* Reasonable max for block states */
    
    /* Calculate how many longs we need */
    int bits_per_long = 64;
    int blocks_per_long = bits_per_long / bits_per_block;
    int total_longs = (block_count + blocks_per_long - 1) / blocks_per_long;
    
    uint64_t* data = malloc(total_longs * sizeof(uint64_t));
    if (!data) return PROTOCOL_ERROR;
    
    int result = bytebuf_read_bytes(buf, (uint8_t*)data, total_longs * sizeof(uint64_t));
    if (result != 0) {
        free(data);
        return result;
    }
    
    /* Handle endianness - network is big-endian, convert to host */
    for (int i = 0; i < total_longs; i++) {
        data[i] = be64toh(data[i]);
    }
    
    *out_data = data;
    *out_data_len = total_longs;
    return PROTOCOL_OK;
}

/* Decode bit-packed data into block state IDs */
static void decode_bitpacked_section(const uint64_t* data, size_t data_len,
                                      int bits_per_block, int block_count,
                                      const uint32_t* palette, int palette_size,
                                      BlockID* out_blocks)
{
    int blocks_per_long = 64 / bits_per_block;
    uint64_t mask = (bits_per_block == 64) ? ~0ULL : ((1ULL << bits_per_block) - 1);
    
    for (int i = 0; i < block_count; i++) {
        int long_idx = i / (64 / bits_per_block);
        int bit_offset = (i % blocks_per_long) * bits_per_block;
        
        uint64_t val = (data[long_idx] >> bit_offset) & mask;
        if (val < (uint32_t)palette_size) {
            out_blocks[i] = (BlockID)palette[val];
        } else {
            out_blocks[i] = BLOCK_AIR;  /* Invalid palette index */
        }
    }
}

void chunk_data_packet_free(ChunkDataPacket* packet)
{
    if (!packet) return;
    
    for (int i = 0; i < packet->section_count; i++) {
        ChunkSectionData* section = &packet->sections[i];
        free(section->palette);
        free(section->data);
    }
    free(packet->sections);
    
    if (packet->heightmap_names) {
        for (int i = 0; i < packet->heightmaps_len; i++) {
            free(packet->heightmap_names[i]);
        }
        free(packet->heightmap_names);
    }
    free(packet->heightmap_data);
    
    free(packet);
}

/* ------------------------------------------------------------------------- */
/* Chunk Data Packet (0x1E)                                                  */
/* ------------------------------------------------------------------------- */

int protocol_parse_chunk_data(ProtocolContext* ctx, const ByteBuf* payload, ChunkDataPacket** out_packet)
{
    if (!ctx || !payload || !out_packet) return PROTOCOL_EINVAL;
    
    ByteBuf* buf = (ByteBuf*)payload;
    ChunkDataPacket* packet = calloc(1, sizeof(ChunkDataPacket));
    if (!packet) return PROTOCOL_ERROR;
    
    int result = 0;
    
    /* Chunk X and Z (Int) */
    result = bytebuf_read_i32(buf, &packet->chunk_x);
    if (result != 0) goto error;
    result = bytebuf_read_i32(buf, &packet->chunk_z);
    if (result != 0) goto error;
    
    /* Heightmaps (NBT compound) - simplified: skip for now */
    /* In real implementation, parse NBT compound with heightmap data */
    /* For now, read as a byte array and skip */
    int32_t heightmaps_len = 0;
    result = bytebuf_read_varint(buf, &heightmaps_len);
    if (result != 0) goto error;
    
    /* Skip heightmaps NBT data (variable length) */
    /* In a real implementation, parse the NBT properly */
    for (int i = 0; i < heightmaps_len; i++) {
        char name[64];
        int result2 = bytebuf_read_string(buf, name, sizeof(name), NULL);
        if (result2 != 0) { result = result2; goto error; }
        
        int32_t data_len = 0;
        result2 = bytebuf_read_varint(buf, &data_len);
        if (result2 != 0) { result = result2; goto error; }
        
        bytebuf_advance_read(buf, data_len);
    }
    
    /* Chunk sections (Array) */
    int32_t section_count = 0;
    result = bytebuf_read_varint(buf, &section_count);
    if (result != 0) goto error;
    
    packet->section_count = section_count;
    if (section_count > 0) {
        packet->sections = calloc(section_count, sizeof(ChunkSectionData));
        if (!packet->sections) { result = PROTOCOL_ERROR; goto error; }
    }
    
    for (int s = 0; s < section_count; s++) {
        ChunkSectionData* section = &packet->sections[s];
        
        /* Y coordinate (Byte) */
        int8_t y = 0;
        result = bytebuf_read_i8(buf, &y);
        if (result != 0) goto error;
        section->y = y;
        
        /* Non-air blocks present (Boolean) */
        uint8_t non_air = 0;
        result = bytebuf_read_u8(buf, &non_air);
        if (result != 0) goto error;
        section->non_air_blocks_present = non_air;
        
        if (!section->non_air_blocks_present) {
            /* Empty section - no palette or data */
            continue;
        }
        
        /* Bits per block (Byte) */
        uint8_t bits_per_block = 0;
        result = bytebuf_read_u8(buf, &bits_per_block);
        if (result != 0) goto error;
        section->bits_per_block = bits_per_block;
        if (section->bits_per_block < 4) section->bits_per_block = 4;
        
        /* Palette (VarInt array) */
        result = protocol_read_palette(buf, &section->palette, &section->palette_size);
        if (result != 0) goto error;
        
        /* Data length (VarInt) - number of Longs */
        int32_t data_len = 0;
        result = bytebuf_read_varint(buf, &data_len);
        if (result != 0) goto error;
        
        /* Data array (Long array) */
        result = protocol_read_bitpacked_data(buf, section->bits_per_block, CHUNK_VOLUME,
                                               &section->data, &section->data_len);
        if (result != 0) goto error;
        
        section->block_count = CHUNK_VOLUME;  /* Full section */
    }
    
    /* Block entities (Array) - skip for now */
    int32_t be_count = 0;
    result = bytebuf_read_varint(buf, &be_count);
    if (result != 0) goto error;
    packet->block_entity_count = be_count;
    
    for (int i = 0; i < be_count; i++) {
        /* Skip block entity NBT data */
        /* In real implementation, parse block entity data */
        int32_t tag_len = 0;
        int temp = bytebuf_read_varint(buf, &tag_len);
        if (temp != 0) { result = temp; goto error; }
        bytebuf_advance_read(buf, tag_len);
    }
    
    *out_packet = packet;
    return PROTOCOL_OK;
    
error:
    chunk_data_packet_free(packet);
    return result;
}

/* ------------------------------------------------------------------------- */
/* Block Update Packet (0x0B)                                                */
/* ------------------------------------------------------------------------- */

int protocol_parse_block_update(ProtocolContext* ctx, const ByteBuf* payload,
                                 int32_t* out_x, int32_t* out_y, int32_t* out_z,
                                 int32_t* out_block_id)
{
    if (!ctx || !payload || !out_x || !out_y || !out_z || !out_block_id) {
        return PROTOCOL_EINVAL;
    }
    
    ByteBuf* buf = (ByteBuf*)payload;
    int result = 0;
    
    /* Position (Position type: x: 26 bits, y: 12 bits, z: 26 bits) */
    int64_t pos = 0;
    int result_pos = bytebuf_read_i64(buf, &pos);
    if (result_pos != 0) return result_pos;
    
    /* Decode Position: x: 26 bits, z: 26 bits, y: 12 bits */
    /* x = pos >> 38, y = pos & 0xFFF, z = (pos >> 12) & 0x3FFFFFF */
    *out_x = (int32_t)(pos >> 38);
    *out_y = (int32_t)(pos & 0xFFF);
    *out_z = (int32_t)((pos >> 12) & 0x3FFFFFF);
    
    /* Block ID (VarInt) */
    int result_id = bytebuf_read_varint(buf, out_block_id);
    if (result_id != 0) return result_id;
    
    return PROTOCOL_OK;
}

/* ------------------------------------------------------------------------- */
/* Multi-Block Change Packet (0x0F)                                          */
/* ------------------------------------------------------------------------- */

int protocol_parse_multi_block_change(ProtocolContext* ctx, const ByteBuf* payload,
                                       int32_t* out_chunk_x, int32_t* out_chunk_z,
                                       MultiBlockChangeRecord** out_records,
                                       int32_t* out_record_count)
{
    if (!ctx || !payload || !out_chunk_x || !out_chunk_z || !out_records || !out_record_count) {
        return PROTOCOL_EINVAL;
    }
    
    ByteBuf* buf = (ByteBuf*)payload;
    int result = 0;
    
    /* Chunk X and Z (Int) */
    result = bytebuf_read_i32(buf, out_chunk_x);
    if (result != 0) return result;
    result = bytebuf_read_i32(buf, out_chunk_z);
    if (result != 0) return result;
    
    /* Records array length (VarInt) */
    int32_t record_count = 0;
    result = bytebuf_read_varint(buf, &record_count);
    if (result != 0) return result;
    
    if (record_count < 0 || record_count > 4096) {
        return PROTOCOL_EPROTOCOL;
    }
    
    MultiBlockChangeRecord* records = calloc(record_count, sizeof(MultiBlockChangeRecord));
    if (!records) return PROTOCOL_ERROR;
    
    for (int i = 0; i < record_count; i++) {
        /* Position (Position type) */
        int64_t pos = 0;
        int pos_result = bytebuf_read_i64(buf, &pos);
        if (pos_result != 0) {
            free(records);
            return pos_result;
        }
        
        records[i].x = (int32_t)(pos >> 38);
        records[i].y = (int32_t)(pos & 0xFFF);
        records[i].z = (int32_t)((pos >> 12) & 0x3FFFFFF);
        
        /* Block ID (VarInt) */
        int id_result = bytebuf_read_varint(buf, &records[i].block_id);
        if (id_result != 0) {
            free(records);
            return id_result;
        }
    }
    
    *out_records = records;
    *out_record_count = record_count;
    return PROTOCOL_OK;
}

/* Callback for writing Player Position payload */
static int protocol_write_player_position_cb(ByteBuf* buf, void* user_data)
{
    struct {
        double x, y, z;
        bool on_ground;
    }* args = (void*)user_data;

    int result = bytebuf_write_double(buf, args->x);
    if (result != 0) return result;
    result = bytebuf_write_double(buf, args->y);
    if (result != 0) return result;
    result = bytebuf_write_double(buf, args->z);
    if (result != 0) return result;
    return bytebuf_write_bool(buf, args->on_ground);
}

/**
 * @brief Write Player Position packet (serverbound, state=PLAY).
 *
 * Packet ID: 0x11
 * Fields: x (Double), y (Double), z (Double), on_ground (Boolean)
 *
 * @param ctx Protocol context (must be in PLAY state).
 * @param x X coordinate.
 * @param y Y coordinate.
 * @param z Z coordinate.
 * @param on_ground Whether player is on ground.
 * @return 0 on success, non-zero on error.
 */
int protocol_write_player_position(ProtocolContext* ctx, double x, double y, double z, bool on_ground)
{
    if (!ctx) return PROTOCOL_EINVAL;
    if (ctx->state != PROTOCOL_STATE_PLAY) return PROTOCOL_EBADSTATE;

    struct { double x, y, z; bool on_ground; } args = { x, y, z, on_ground };

    return protocol_write_packet_with(ctx, PKT_PLAY_PLAYER_POSITION,
                                       protocol_write_player_position_cb, &args);
}

/* Callback for writing Player Rotation payload */
static int protocol_write_player_rotation_cb(ByteBuf* buf, void* user_data)
{
    struct {
        float yaw, pitch;
        bool on_ground;
    }* args = (void*)user_data;

    int result = bytebuf_write_float(buf, args->yaw);
    if (result != 0) return result;
    result = bytebuf_write_float(buf, args->pitch);
    if (result != 0) return result;
    return bytebuf_write_bool(buf, args->on_ground);
}

/**
 * @brief Write Player Rotation packet (serverbound, state=PLAY).
 *
 * Packet ID: 0x12
 * Fields: yaw (Float), pitch (Float), on_ground (Boolean)
 *
 * @param ctx Protocol context (must be in PLAY state).
 * @param yaw Yaw in degrees.
 * @param pitch Pitch in degrees.
 * @param on_ground Whether player is on ground.
 * @return 0 on success, non-zero on error.
 */
int protocol_write_player_rotation(ProtocolContext* ctx, float yaw, float pitch, bool on_ground)
{
    if (!ctx) return PROTOCOL_EINVAL;
    if (ctx->state != PROTOCOL_STATE_PLAY) return PROTOCOL_EBADSTATE;

    struct { float yaw, pitch; bool on_ground; } args = { yaw, pitch, on_ground };

    return protocol_write_packet_with(ctx, PKT_PLAY_PLAYER_ROTATION,
                                       protocol_write_player_rotation_cb, &args);
}

/* Callback for writing Player Position and Rotation payload */
static int protocol_write_player_pos_rot_cb(ByteBuf* buf, void* user_data)
{
    struct {
        double x, y, z;
        float yaw, pitch;
        bool on_ground;
    }* args = (void*)user_data;

    int result = bytebuf_write_double(buf, args->x);
    if (result != 0) return result;
    result = bytebuf_write_double(buf, args->y);
    if (result != 0) return result;
    result = bytebuf_write_double(buf, args->z);
    if (result != 0) return result;
    result = bytebuf_write_float(buf, args->yaw);
    if (result != 0) return result;
    result = bytebuf_write_float(buf, args->pitch);
    if (result != 0) return result;
    return bytebuf_write_bool(buf, args->on_ground);
}

/**
 * @brief Write Player Position and Rotation packet (serverbound, state=PLAY).
 *
 * Packet ID: 0x13
 * Fields: x (Double), y (Double), z (Double), yaw (Float), pitch (Float), on_ground (Boolean)
 *
 * @param ctx Protocol context (must be in PLAY state).
 * @param x X coordinate.
 * @param y Y coordinate.
 * @param z Z coordinate.
 * @param yaw Yaw in degrees.
 * @param pitch Pitch in degrees.
 * @param on_ground Whether player is on ground.
 * @return 0 on success, non-zero on error.
 */
int protocol_write_player_position_and_rotation(ProtocolContext* ctx, double x, double y, double z, float yaw, float pitch, bool on_ground)
{
    if (!ctx) return PROTOCOL_EINVAL;
    if (ctx->state != PROTOCOL_STATE_PLAY) return PROTOCOL_EBADSTATE;

    struct { double x, y, z; float yaw, pitch; bool on_ground; } args = { x, y, z, yaw, pitch, on_ground };

    return protocol_write_packet_with(ctx, PKT_PLAY_PLAYER_POS_ROT,
                                       protocol_write_player_pos_rot_cb, &args);
}

/* Callback for writing Player Digging payload */
static int protocol_write_player_digging_cb(ByteBuf* buf, void* user_data)
{
    struct {
        int32_t status;
        int32_t x, y, z;
        int8_t face;
        int32_t sequence;
    }* args = (void*)user_data;

    int result = bytebuf_write_varint(buf, args->status);
    if (result != 0) return result;

    /* Position is a packed integer: x (26 bits), y (12 bits), z (26 bits) */
    int64_t pos = ((int64_t)(args->x & 0x3FFFFFF) << 38) |
                  ((int64_t)(args->y & 0xFFF) << 26) |
                  (int64_t)(args->z & 0x3FFFFFF);
    result = bytebuf_write_i64(buf, pos);
    if (result != 0) return result;

    result = bytebuf_write_i8(buf, args->face);
    if (result != 0) return result;
    return bytebuf_write_varint(buf, args->sequence);
}

/**
 * @brief Write Player Digging packet (serverbound, state=PLAY).
 *
 * Packet ID: 0x1A
 * Fields: status (VarInt), position (Position), face (Byte), sequence (VarInt)
 *
 * @param ctx Protocol context (must be in PLAY state).
 * @param status Digging status: 0=Started, 1=Cancelled, 2=Finished, 3=Drop item, 4=Drop stack, 5=Shoot arrow.
 * @param x Block X coordinate.
 * @param y Block Y coordinate.
 * @param z Block Z coordinate.
 * @param face Block face (0-5).
 * @param sequence Sequence number.
 * @return 0 on success, non-zero on error.
 */
int protocol_write_player_digging(ProtocolContext* ctx, int32_t status, int32_t x, int32_t y, int32_t z, int8_t face)
{
    if (!ctx) return PROTOCOL_EINVAL;
    if (ctx->state != PROTOCOL_STATE_PLAY) return PROTOCOL_EBADSTATE;

    int32_t sequence = ctx->packet_sequence++;

    struct { int32_t status; int32_t x, y, z; int8_t face; int32_t sequence; } args = { status, x, y, z, face, sequence };

    return protocol_write_packet_with(ctx, PKT_PLAY_PLAYER_DIGGING,
                                       protocol_write_player_digging_cb, &args);
}

/* Callback for writing Player Block Placement payload */
static int protocol_write_player_block_placement_cb(ByteBuf* buf, void* user_data)
{
    struct {
        int32_t hand;
        int32_t x, y, z;
        int8_t face;
        float cursor_x, cursor_y, cursor_z;
        int32_t sequence;
    }* args = (void*)user_data;

    int result = bytebuf_write_varint(buf, args->hand);
    if (result != 0) return result;

    int64_t pos = ((int64_t)(args->x & 0x3FFFFFF) << 38) |
                  ((int64_t)(args->y & 0xFFF) << 26) |
                  (int64_t)(args->z & 0x3FFFFFF);
    result = bytebuf_write_i64(buf, pos);
    if (result != 0) return result;

    result = bytebuf_write_i8(buf, args->face);
    if (result != 0) return result;
    result = bytebuf_write_float(buf, args->cursor_x);
    if (result != 0) return result;
    result = bytebuf_write_float(buf, args->cursor_y);
    if (result != 0) return result;
    result = bytebuf_write_float(buf, args->cursor_z);
    if (result != 0) return result;
    return bytebuf_write_varint(buf, args->sequence);
}

/**
 * @brief Write Player Block Placement packet (serverbound, state=PLAY).
 *
 * Packet ID: 0x1B
 * Fields: hand (VarInt), position (Position), face (Byte), cursor_x (Float), cursor_y (Float), cursor_z (Float), sequence (VarInt)
 *
 * @param ctx Protocol context (must be in PLAY state).
 * @param hand Hand: 0=Main hand, 1=Off hand.
 * @param x Block X coordinate.
 * @param y Block Y coordinate.
 * @param z Block Z coordinate.
 * @param face Block face (0-5).
 * @param cursor_x Cursor X position on block (0-1).
 * @param cursor_y Cursor Y position on block (0-1).
 * @param cursor_z Cursor Z position on block (0-1).
 * @param sequence Sequence number.
 * @return 0 on success, non-zero on error.
 */
int protocol_write_player_block_placement(ProtocolContext* ctx, int32_t hand, int32_t x, int32_t y, int32_t z, int8_t face, float cursor_x, float cursor_y, float cursor_z)
{
    if (!ctx) return PROTOCOL_EINVAL;
    if (ctx->state != PROTOCOL_STATE_PLAY) return PROTOCOL_EBADSTATE;

    int32_t sequence = ctx->packet_sequence++;

    struct { int32_t hand; int32_t x, y, z; int8_t face; float cursor_x, cursor_y, cursor_z; int32_t sequence; } args = { hand, x, y, z, face, cursor_x, cursor_y, cursor_z, sequence };

    return protocol_write_packet_with(ctx, PKT_PLAY_PLAYER_BLOCK_PLACEMENT,
                                       protocol_write_player_block_placement_cb, &args);
}

/* Callback for writing Held Item Change payload */
static int protocol_write_held_item_change_cb(ByteBuf* buf, void* user_data)
{
    int16_t* slot = (int16_t*)user_data;
    return bytebuf_write_i16(buf, *slot);
}

/**
 * @brief Write Held Item Change packet (serverbound, state=PLAY).
 *
 * Packet ID: 0x1C
 * Fields: slot (Short) - hotbar slot 0-8
 *
 * @param ctx Protocol context (must be in PLAY state).
 * @param slot Hotbar slot (0-8).
 * @return 0 on success, non-zero on error.
 */
int protocol_write_held_item_change(ProtocolContext* ctx, int16_t slot)
{
    if (!ctx) return PROTOCOL_EINVAL;
    if (ctx->state != PROTOCOL_STATE_PLAY) return PROTOCOL_EBADSTATE;

    return protocol_write_packet_with(ctx, PKT_PLAY_HELD_ITEM_CHANGE,
                                       protocol_write_held_item_change_cb, &slot);
}

/* Callback for writing Chat Command payload */
static int protocol_write_chat_command_cb(ByteBuf* buf, void* user_data)
{
    const char* command = (const char*)user_data;

    int result = bytebuf_write_string(buf, command);
    if (result != 0) return result;

    /* Timestamp, salt, argument count - simplified */
    result = bytebuf_write_i64(buf, 0);  /* timestamp */
    if (result != 0) return result;
    result = bytebuf_write_i64(buf, 0);  /* salt */
    if (result != 0) return result;
    return bytebuf_write_varint(buf, 0);  /* argument count */
}

/**
 * @brief Write Chat Command packet (serverbound, state=PLAY).
 *
 * Packet ID: 0x03
 * Fields: command (String), timestamp (Long), salt (Long), argument_count (VarInt), ...
 *
 * @param ctx Protocol context (must be in PLAY state).
 * @param command Chat command (e.g., "/gamemode creative").
 * @return 0 on success, non-zero on error.
 */
int protocol_write_chat_command(ProtocolContext* ctx, const char* command)
{
    if (!ctx) return PROTOCOL_EINVAL;
    if (ctx->state != PROTOCOL_STATE_PLAY) return PROTOCOL_EBADSTATE;
    if (!command) return PROTOCOL_EINVAL;

    return protocol_write_packet_with(ctx, PKT_PLAY_CHAT_COMMAND,
                                       protocol_write_chat_command_cb, (void*)command);
}

/* ------------------------------------------------------------------------- */
/* Utility                                                                   */
/* ------------------------------------------------------------------------- */

const char* protocol_state_name(ProtocolState state)
{
    switch (state) {
        case PROTOCOL_STATE_HANDSHAKING:    return "HANDSHAKING";
        case PROTOCOL_STATE_STATUS:         return "STATUS";
        case PROTOCOL_STATE_LOGIN:          return "LOGIN";
        case PROTOCOL_STATE_CONFIGURATION:  return "CONFIGURATION";
        case PROTOCOL_STATE_PLAY:           return "PLAY";
        default:                            return "UNKNOWN";
    }
}

const char* protocol_direction_name(PacketDirection dir)
{
    switch (dir) {
        case PACKET_DIR_CLIENTBOUND: return "CLIENTBOUND";
        case PACKET_DIR_SERVERBOUND: return "SERVERBOUND";
        default: return "UNKNOWN";
    }
}

const char* protocol_packet_id_name(ProtocolState state, PacketDirection dir, int32_t packet_id)
{
    static char unknown_buf[32];

    if (state == PROTOCOL_STATE_HANDSHAKING && dir == PACKET_DIR_SERVERBOUND) {
        if (packet_id == PKT_HANDSHAKE_HANDSHAKE) return "HANDSHAKE";
    }
    else if (state == PROTOCOL_STATE_STATUS) {
        if (dir == PACKET_DIR_CLIENTBOUND) {
            if (packet_id == PKT_STATUS_RESPONSE) return "STATUS_RESPONSE";
            if (packet_id == PKT_STATUS_PONG) return "STATUS_PONG";
        } else {
            if (packet_id == PKT_STATUS_REQUEST) return "STATUS_REQUEST";
            if (packet_id == PKT_STATUS_PING) return "STATUS_PING";
        }
    }
    else if (state == PROTOCOL_STATE_LOGIN) {
        if (dir == PACKET_DIR_CLIENTBOUND) {
            if (packet_id == PKT_LOGIN_DISCONNECT) return "LOGIN_DISCONNECT";
            if (packet_id == PKT_LOGIN_ENCRYPTION_REQUEST) return "LOGIN_ENCRYPTION_REQUEST";
            if (packet_id == PKT_LOGIN_SUCCESS) return "LOGIN_SUCCESS";
            if (packet_id == PKT_LOGIN_SET_COMPRESSION) return "LOGIN_SET_COMPRESSION";
            if (packet_id == PKT_LOGIN_PLUGIN_REQUEST) return "LOGIN_PLUGIN_REQUEST";
        } else {
            if (packet_id == PKT_LOGIN_LOGIN_START) return "LOGIN_START";
            if (packet_id == PKT_LOGIN_ENCRYPTION_RESPONSE) return "LOGIN_ENCRYPTION_RESPONSE";
            if (packet_id == PKT_LOGIN_PLUGIN_RESPONSE) return "LOGIN_PLUGIN_RESPONSE";
            if (packet_id == PKT_LOGIN_ACKNOWLEDGED) return "LOGIN_ACKNOWLEDGED";
        }
    }
    else if (state == PROTOCOL_STATE_CONFIGURATION) {
        if (dir == PACKET_DIR_CLIENTBOUND) {
            if (packet_id == PKT_CONFIG_REGISTRY_DATA) return "CONFIG_REGISTRY_DATA";
            if (packet_id == PKT_CONFIG_FINISH_CONFIGURATION) return "CONFIG_FINISH";
            if (packet_id == PKT_CONFIG_PLUGIN_REQUEST) return "CONFIG_PLUGIN_REQUEST";
            if (packet_id == PKT_CONFIG_DISCONNECT) return "CONFIG_DISCONNECT";
            if (packet_id == PKT_CONFIG_KEEP_ALIVE) return "CONFIG_KEEP_ALIVE";
        } else {
            if (packet_id == PKT_CONFIG_CLIENT_INFORMATION) return "CONFIG_CLIENT_INFO";
            if (packet_id == PKT_CONFIG_PLUGIN_RESPONSE) return "CONFIG_PLUGIN_RESPONSE";
            if (packet_id == PKT_CONFIG_ACKNOWLEDGE_FINISH) return "CONFIG_ACK_FINISH";
            if (packet_id == PKT_CONFIG_KEEP_ALIVE) return "CONFIG_KEEP_ALIVE";
        }
    }
    else if (state == PROTOCOL_STATE_PLAY) {
        if (dir == PACKET_DIR_CLIENTBOUND) {
            if (packet_id == PKT_PLAY_SPAWN_ENTITY) return "SPAWN_ENTITY";
            if (packet_id == PKT_PLAY_SPAWN_PLAYER) return "SPAWN_PLAYER";
            if (packet_id == PKT_PLAY_ENTITY_ANIMATION) return "ENTITY_ANIMATION";
            if (packet_id == PKT_PLAY_CHUNK_DATA) return "CHUNK_DATA";
            if (packet_id == PKT_PLAY_PLAYER_POSITION) return "PLAYER_POSITION";
            if (packet_id == PKT_PLAY_KEEP_ALIVE) return "PLAY_KEEP_ALIVE";
            if (packet_id == PKT_PLAY_CHAT_MESSAGE) return "CHAT_MESSAGE";
            if (packet_id == PKT_PLAY_DISCONNECT) return "PLAY_DISCONNECT";
            if (packet_id == PKT_PLAY_ENTITY_DESTROY) return "ENTITY_DESTROY";
            if (packet_id == PKT_PLAY_PLAYER_INFO) return "PLAYER_INFO";
        } else {
            if (packet_id == PKT_PLAY_TELEPORT_CONFIRM) return "TELEPORT_CONFIRM";
            if (packet_id == PKT_PLAY_CHAT_COMMAND) return "CHAT_COMMAND";
            if (packet_id == PKT_PLAY_CLIENT_INFORMATION) return "CLIENT_INFORMATION";
            if (packet_id == PKT_PLAY_KEEP_ALIVE) return "PLAY_KEEP_ALIVE";
            if (packet_id == PKT_PLAY_PLAYER_POSITION) return "PLAYER_POSITION";
            if (packet_id == PKT_PLAY_PLAYER_ROTATION) return "PLAYER_ROTATION";
            if (packet_id == PKT_PLAY_PLAYER_POS_ROT) return "PLAYER_POS_ROT";
            if (packet_id == PKT_PLAY_PLAYER_DIGGING) return "PLAYER_DIGGING";
            if (packet_id == PKT_PLAY_PLAYER_BLOCK_PLACEMENT) return "BLOCK_PLACEMENT";
            if (packet_id == PKT_PLAY_HELD_ITEM_CHANGE) return "HELD_ITEM_CHANGE";
            if (packet_id == PKT_PLAY_ANIMATION) return "ANIMATION";
            if (packet_id == PKT_PLAY_ENTITY_ACTION) return "ENTITY_ACTION";
        }
    }

    snprintf(unknown_buf, sizeof(unknown_buf), "UNKNOWN(0x%02X)", packet_id);
    return unknown_buf;
}
