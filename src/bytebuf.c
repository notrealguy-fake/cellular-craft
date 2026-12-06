#include "bytebuf.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdint.h>

/* ------------------------------------------------------------------------- */
/* Internal constants and helpers                                            */
/* ------------------------------------------------------------------------- */

#define BYTEBUF_DEFAULT_CAPACITY 256
#define BYTEBUF_MAX_VARINT_BYTES 5
#define BYTEBUF_MAX_VARLONG_BYTES 10

/* Error codes (internal) */
#define BB_OK 0
#define BB_EOF -1
#define BB_OVERFLOW -2
#define BB_INVALID -3
#define BB_OOM -4

/* ------------------------------------------------------------------------- */
/* Buffer Management                                                         */
/* ------------------------------------------------------------------------- */

int bytebuf_create(size_t initial_capacity, ByteBuf** out_buf)
{
    if (!out_buf) return BB_INVALID;

    size_t cap = initial_capacity > 0 ? initial_capacity : BYTEBUF_DEFAULT_CAPACITY;
    uint8_t* data = malloc(cap);
    if (!data) return BB_OOM;

    ByteBuf* buf = malloc(sizeof(ByteBuf));
    if (!buf) {
        free(data);
        return BB_OOM;
    }

    buf->data = data;
    buf->capacity = cap;
    buf->read_pos = 0;
    buf->write_pos = 0;
    buf->owns_data = true;

    *out_buf = buf;
    return BB_OK;
}

int bytebuf_wrap(uint8_t* data, size_t size, ByteBuf** out_buf)
{
    if (!out_buf || !data || size == 0) return BB_INVALID;

    ByteBuf* buf = malloc(sizeof(ByteBuf));
    if (!buf) return BB_OOM;

    buf->data = data;
    buf->capacity = size;
    buf->read_pos = 0;
    buf->write_pos = size;  /* Entire buffer is readable */
    buf->owns_data = false;

    *out_buf = buf;
    return BB_OK;
}

void bytebuf_destroy(ByteBuf* buf)
{
    if (!buf) return;

    if (buf->owns_data && buf->data) {
        free(buf->data);
    }
    free(buf);
}

void bytebuf_clear(ByteBuf* buf)
{
    if (!buf) return;
    buf->read_pos = 0;
    buf->write_pos = 0;
}

int bytebuf_ensure_capacity(ByteBuf* buf, size_t additional)
{
    if (!buf) return BB_INVALID;
    if (!buf->owns_data) return BB_INVALID;  /* Cannot grow wrapped buffer */

    size_t needed = buf->write_pos + additional;
    if (needed <= buf->capacity) return BB_OK;

    /* Grow exponentially: 2x current or needed, whichever is larger */
    size_t new_cap = buf->capacity * 2;
    if (new_cap < needed) new_cap = needed;
    if (new_cap < BYTEBUF_DEFAULT_CAPACITY) new_cap = BYTEBUF_DEFAULT_CAPACITY;

    uint8_t* new_data = realloc(buf->data, new_cap);
    if (!new_data) return BB_OOM;

    buf->data = new_data;
    buf->capacity = new_cap;
    return BB_OK;
}

size_t bytebuf_readable_bytes(const ByteBuf* buf)
{
    if (!buf) return 0;
    return (buf->write_pos > buf->read_pos) ? (buf->write_pos - buf->read_pos) : 0;
}

size_t bytebuf_writable_bytes(const ByteBuf* buf)
{
    if (!buf) return 0;
    return (buf->capacity > buf->write_pos) ? (buf->capacity - buf->write_pos) : 0;
}

size_t bytebuf_size(const ByteBuf* buf)
{
    if (!buf) return 0;
    return buf->write_pos;
}

const uint8_t* bytebuf_read_ptr(const ByteBuf* buf, size_t* out_len)
{
    if (!buf || buf->read_pos >= buf->write_pos) {
        if (out_len) *out_len = 0;
        return NULL;
    }
    if (out_len) *out_len = buf->write_pos - buf->read_pos;
    return buf->data + buf->read_pos;
}

uint8_t* bytebuf_write_ptr(ByteBuf* buf, size_t* out_len)
{
    if (!buf || buf->write_pos >= buf->capacity) {
        if (out_len) *out_len = 0;
        return NULL;
    }
    if (out_len) *out_len = buf->capacity - buf->write_pos;
    return buf->data + buf->write_pos;
}

int bytebuf_advance_read(ByteBuf* buf, size_t n)
{
    if (!buf) return BB_INVALID;
    if (buf->read_pos + n > buf->write_pos) return BB_EOF;
    buf->read_pos += n;
    return BB_OK;
}

int bytebuf_set_read_pos(ByteBuf* buf, size_t pos)
{
    if (!buf) return BB_INVALID;
    if (pos > buf->write_pos) return BB_EOF;
    buf->read_pos = pos;
    return BB_OK;
}

int bytebuf_advance_write(ByteBuf* buf, size_t n)
{
    if (!buf) return BB_INVALID;
    if (buf->write_pos + n > buf->capacity) return BB_OVERFLOW;
    buf->write_pos += n;
    return BB_OK;
}

/* ------------------------------------------------------------------------- */
/* Primitive Read/Write (Big-Endian)                                         */
/* ------------------------------------------------------------------------- */

int bytebuf_read_u8(ByteBuf* buf, uint8_t* out_val)
{
    if (!buf || !out_val) return BB_INVALID;
    if (buf->read_pos >= buf->write_pos) return BB_EOF;
    *out_val = buf->data[buf->read_pos++];
    return BB_OK;
}

int bytebuf_write_u8(ByteBuf* buf, uint8_t val)
{
    if (!buf) return BB_INVALID;
    if (bytebuf_ensure_capacity(buf, 1) != BB_OK) return BB_OOM;
    buf->data[buf->write_pos++] = val;
    return BB_OK;
}

int bytebuf_read_i8(ByteBuf* buf, int8_t* out_val)
{
    uint8_t uval;
    int result = bytebuf_read_u8(buf, &uval);
    if (result == BB_OK && out_val) *out_val = (int8_t)uval;
    return result;
}

int bytebuf_write_i8(ByteBuf* buf, int8_t val)
{
    return bytebuf_write_u8(buf, (uint8_t)val);
}

int bytebuf_read_bool(ByteBuf* buf, bool* out_val)
{
    uint8_t uval;
    int result = bytebuf_read_u8(buf, &uval);
    if (result == BB_OK && out_val) *out_val = (uval != 0);
    return result;
}

int bytebuf_write_bool(ByteBuf* buf, bool val)
{
    return bytebuf_write_u8(buf, val ? 1 : 0);
}

int bytebuf_read_u16(ByteBuf* buf, uint16_t* out_val)
{
    if (!buf || !out_val) return BB_INVALID;
    if (buf->read_pos + 2 > buf->write_pos) return BB_EOF;
    uint16_t val = ((uint16_t)buf->data[buf->read_pos] << 8) |
                    (uint16_t)buf->data[buf->read_pos + 1];
    buf->read_pos += 2;
    *out_val = val;
    return BB_OK;
}

int bytebuf_write_u16(ByteBuf* buf, uint16_t val)
{
    if (!buf) return BB_INVALID;
    if (bytebuf_ensure_capacity(buf, 2) != BB_OK) return BB_OOM;
    buf->data[buf->write_pos++] = (uint8_t)(val >> 8);
    buf->data[buf->write_pos++] = (uint8_t)(val & 0xFF);
    return BB_OK;
}

int bytebuf_read_i16(ByteBuf* buf, int16_t* out_val)
{
    uint16_t uval;
    int result = bytebuf_read_u16(buf, &uval);
    if (result == BB_OK && out_val) *out_val = (int16_t)uval;
    return result;
}

int bytebuf_write_i16(ByteBuf* buf, int16_t val)
{
    return bytebuf_write_u16(buf, (uint16_t)val);
}

int bytebuf_read_u32(ByteBuf* buf, uint32_t* out_val)
{
    if (!buf || !out_val) return BB_INVALID;
    if (buf->read_pos + 4 > buf->write_pos) return BB_EOF;
    uint32_t val = ((uint32_t)buf->data[buf->read_pos] << 24) |
                    ((uint32_t)buf->data[buf->read_pos + 1] << 16) |
                    ((uint32_t)buf->data[buf->read_pos + 2] << 8) |
                    (uint32_t)buf->data[buf->read_pos + 3];
    buf->read_pos += 4;
    *out_val = val;
    return BB_OK;
}

int bytebuf_write_u32(ByteBuf* buf, uint32_t val)
{
    if (!buf) return BB_INVALID;
    if (bytebuf_ensure_capacity(buf, 4) != BB_OK) return BB_OOM;
    buf->data[buf->write_pos++] = (uint8_t)(val >> 24);
    buf->data[buf->write_pos++] = (uint8_t)(val >> 16);
    buf->data[buf->write_pos++] = (uint8_t)(val >> 8);
    buf->data[buf->write_pos++] = (uint8_t)(val & 0xFF);
    return BB_OK;
}

int bytebuf_read_i32(ByteBuf* buf, int32_t* out_val)
{
    uint32_t uval;
    int result = bytebuf_read_u32(buf, &uval);
    if (result == BB_OK && out_val) *out_val = (int32_t)uval;
    return result;
}

int bytebuf_write_i32(ByteBuf* buf, int32_t val)
{
    return bytebuf_write_u32(buf, (uint32_t)val);
}

int bytebuf_read_u64(ByteBuf* buf, uint64_t* out_val)
{
    if (!buf || !out_val) return BB_INVALID;
    if (buf->read_pos + 8 > buf->write_pos) return BB_EOF;
    uint64_t val = ((uint64_t)buf->data[buf->read_pos] << 56) |
                    ((uint64_t)buf->data[buf->read_pos + 1] << 48) |
                    ((uint64_t)buf->data[buf->read_pos + 2] << 40) |
                    ((uint64_t)buf->data[buf->read_pos + 3] << 32) |
                    ((uint64_t)buf->data[buf->read_pos + 4] << 24) |
                    ((uint64_t)buf->data[buf->read_pos + 5] << 16) |
                    ((uint64_t)buf->data[buf->read_pos + 6] << 8) |
                    (uint64_t)buf->data[buf->read_pos + 7];
    buf->read_pos += 8;
    *out_val = val;
    return BB_OK;
}

int bytebuf_write_u64(ByteBuf* buf, uint64_t val)
{
    if (!buf) return BB_INVALID;
    if (bytebuf_ensure_capacity(buf, 8) != BB_OK) return BB_OOM;
    buf->data[buf->write_pos++] = (uint8_t)(val >> 56);
    buf->data[buf->write_pos++] = (uint8_t)(val >> 48);
    buf->data[buf->write_pos++] = (uint8_t)(val >> 40);
    buf->data[buf->write_pos++] = (uint8_t)(val >> 32);
    buf->data[buf->write_pos++] = (uint8_t)(val >> 24);
    buf->data[buf->write_pos++] = (uint8_t)(val >> 16);
    buf->data[buf->write_pos++] = (uint8_t)(val >> 8);
    buf->data[buf->write_pos++] = (uint8_t)(val & 0xFF);
    return BB_OK;
}

int bytebuf_read_i64(ByteBuf* buf, int64_t* out_val)
{
    uint64_t uval;
    int result = bytebuf_read_u64(buf, &uval);
    if (result == BB_OK && out_val) *out_val = (int64_t)uval;
    return result;
}

int bytebuf_write_i64(ByteBuf* buf, int64_t val)
{
    return bytebuf_write_u64(buf, (uint64_t)val);
}

int bytebuf_read_float(ByteBuf* buf, float* out_val)
{
    if (!buf || !out_val) return BB_INVALID;
    uint32_t bits;
    int result = bytebuf_read_u32(buf, &bits);
    if (result == BB_OK) {
        memcpy(out_val, &bits, sizeof(float));
    }
    return result;
}

int bytebuf_write_float(ByteBuf* buf, float val)
{
    if (!buf) return BB_INVALID;
    uint32_t bits;
    memcpy(&bits, &val, sizeof(float));
    return bytebuf_write_u32(buf, bits);
}

int bytebuf_read_double(ByteBuf* buf, double* out_val)
{
    if (!buf || !out_val) return BB_INVALID;
    uint64_t bits;
    int result = bytebuf_read_u64(buf, &bits);
    if (result == BB_OK) {
        memcpy(out_val, &bits, sizeof(double));
    }
    return result;
}

int bytebuf_write_double(ByteBuf* buf, double val)
{
    if (!buf) return BB_INVALID;
    uint64_t bits;
    memcpy(&bits, &val, sizeof(double));
    return bytebuf_write_u64(buf, bits);
}

/* ------------------------------------------------------------------------- */
/* VarInt / VarLong (LEB128)                                                 */
/* ------------------------------------------------------------------------- */

size_t bytebuf_varint_size(int32_t val)
{
    uint32_t uval = (uint32_t)val;
    size_t size = 1;
    while (uval >= 0x80) {
        uval >>= 7;
        size++;
    }
    return size;
}

size_t bytebuf_varlong_size(int64_t val)
{
    uint64_t uval = (uint64_t)val;
    size_t size = 1;
    while (uval >= 0x80) {
        uval >>= 7;
        size++;
    }
    return size;
}

int bytebuf_write_varint(ByteBuf* buf, int32_t val)
{
    if (!buf) return BB_INVALID;
    if (val < 0) return BB_INVALID;  /* Minecraft VarInt is unsigned */

    uint32_t uval = (uint32_t)val;
    uint8_t encoded[BYTEBUF_MAX_VARINT_BYTES];
    size_t count = 0;

    do {
        if (count >= BYTEBUF_MAX_VARINT_BYTES) return BB_OVERFLOW;
        uint8_t byte = uval & 0x7F;
        uval >>= 7;
        if (uval != 0) byte |= 0x80;
        encoded[count++] = byte;
    } while (uval != 0);

    if (bytebuf_ensure_capacity(buf, count) != BB_OK) return BB_OOM;
    memcpy(buf->data + buf->write_pos, encoded, count);
    buf->write_pos += count;
    return BB_OK;
}

int bytebuf_read_varint(ByteBuf* buf, int32_t* out_val)
{
    if (!buf || !out_val) return BB_INVALID;

    uint32_t result = 0;
    int shift = 0;
    size_t bytes_read = 0;

    while (bytes_read < BYTEBUF_MAX_VARINT_BYTES) {
        uint8_t byte;
        if (buf->read_pos >= buf->write_pos) return BB_EOF;
        byte = buf->data[buf->read_pos++];
        bytes_read++;

        result |= (uint32_t)(byte & 0x7F) << shift;

        if ((byte & 0x80) == 0) {
            *out_val = (int32_t)result;
            return BB_OK;
        }

        shift += 7;
    }

    /* Max bytes exceeded - skip remaining continuation bytes if any */
    while (buf->read_pos < buf->write_pos) {
        uint8_t byte = buf->data[buf->read_pos];
        if ((byte & 0x80) == 0) {
            buf->read_pos++;
            break;
        }
        buf->read_pos++;
    }

    return BB_OVERFLOW;
}

int bytebuf_write_varlong(ByteBuf* buf, int64_t val)
{
    if (!buf) return BB_INVALID;
    if (val < 0) return BB_INVALID;  /* Minecraft VarLong is unsigned */

    uint64_t uval = (uint64_t)val;
    uint8_t encoded[BYTEBUF_MAX_VARLONG_BYTES];
    size_t count = 0;

    do {
        if (count >= BYTEBUF_MAX_VARLONG_BYTES) return BB_OVERFLOW;
        uint8_t byte = uval & 0x7F;
        uval >>= 7;
        if (uval != 0) byte |= 0x80;
        encoded[count++] = byte;
    } while (uval != 0);

    if (bytebuf_ensure_capacity(buf, count) != BB_OK) return BB_OOM;
    memcpy(buf->data + buf->write_pos, encoded, count);
    buf->write_pos += count;
    return BB_OK;
}

int bytebuf_read_varlong(ByteBuf* buf, int64_t* out_val)
{
    if (!buf || !out_val) return BB_INVALID;

    uint64_t result = 0;
    int shift = 0;
    size_t bytes_read = 0;

    while (bytes_read < BYTEBUF_MAX_VARLONG_BYTES) {
        uint8_t byte;
        if (buf->read_pos >= buf->write_pos) return BB_EOF;
        byte = buf->data[buf->read_pos++];
        bytes_read++;

        result |= (uint64_t)(byte & 0x7F) << shift;

        if ((byte & 0x80) == 0) {
            *out_val = (int64_t)result;
            return BB_OK;
        }

        shift += 7;
    }

    /* Max bytes exceeded */
    while (buf->read_pos < buf->write_pos) {
        uint8_t byte = buf->data[buf->read_pos];
        if ((byte & 0x80) == 0) {
            buf->read_pos++;
            break;
        }
        buf->read_pos++;
    }

    return BB_OVERFLOW;
}

/* ------------------------------------------------------------------------- */
/* Strings (Length-Prefixed UTF-8)                                           */
/* ------------------------------------------------------------------------- */

size_t bytebuf_string_size(const char* str)
{
    if (!str) return bytebuf_varint_size(0);
    size_t len = strlen(str);
    return bytebuf_varint_size((int32_t)len) + len;
}

int bytebuf_write_string(ByteBuf* buf, const char* str)
{
    if (!buf || !str) return BB_INVALID;

    size_t len = strlen(str);
    int result = bytebuf_write_varint(buf, (int32_t)len);
    if (result != BB_OK) return result;

    if (bytebuf_ensure_capacity(buf, len) != BB_OK) return BB_OOM;
    memcpy(buf->data + buf->write_pos, str, len);
    buf->write_pos += len;
    return BB_OK;
}

int bytebuf_read_string(ByteBuf* buf, char* out_str, size_t max_len, size_t* out_len)
{
    if (!buf || !out_str || max_len == 0) return BB_INVALID;

    int32_t len;
    int result = bytebuf_read_varint(buf, &len);
    if (result != BB_OK) return result;

    if (len < 0) return BB_INVALID;
    if ((size_t)len + 1 > max_len) return BB_OVERFLOW;  /* +1 for NUL */

    if (buf->read_pos + len > buf->write_pos) return BB_EOF;

    memcpy(out_str, buf->data + buf->read_pos, len);
    buf->read_pos += len;
    out_str[len] = '\0';

    if (out_len) *out_len = (size_t)len;
    return BB_OK;
}

/* ------------------------------------------------------------------------- */
/* UUID16 (128-bit)                                                            */
/* ------------------------------------------------------------------------- */

int bytebuf_write_uuid(ByteBuf* buf, const ByteBufUUID* UUID16)
{
    if (!buf || !UUID16) return BB_INVALID;
    int result = bytebuf_write_i64(buf, UUID16->msb);
    if (result != BB_OK) return result;
    return bytebuf_write_i64(buf, UUID16->lsb);
}

int bytebuf_read_uuid(ByteBuf* buf, ByteBufUUID* out_uuid)
{
    if (!buf || !out_uuid) return BB_INVALID;
    int result = bytebuf_read_i64(buf, &out_uuid->msb);
    if (result != BB_OK) return result;
    return bytebuf_read_i64(buf, &out_uuid->lsb);
}

int bytebuf_parse_uuid(const char* str, ByteBufUUID* out_uuid)
{
    if (!str || !out_uuid) return BB_INVALID;

    /* Expected format: xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx (36 chars) */
    if (strlen(str) != 36) return BB_INVALID;

    uint64_t msb = 0, lsb = 0;
    int parsed = 0;

    /* Parse 8-4-4-4-12 format */
    const char* p = str;
    char* end;

    /* 8 chars (msb high 32 bits) */
    msb = (uint64_t)strtoull(p, &end, 16) << 32;
    if (end != p + 8 || *end != '-') return BB_INVALID;
    p = end + 1;

    /* 4 chars (msb mid-high 16 bits) */
    msb |= (uint64_t)strtoull(p, &end, 16) << 16;
    if (end != p + 4 || *end != '-') return BB_INVALID;
    p = end + 1;

    /* 4 chars (msb mid-low 16 bits) */
    msb |= (uint64_t)strtoull(p, &end, 16);
    if (end != p + 4 || *end != '-') return BB_INVALID;
    p = end + 1;

    /* 4 chars (lsb high 16 bits) */
    lsb = (uint64_t)strtoull(p, &end, 16) << 48;
    if (end != p + 4 || *end != '-') return BB_INVALID;
    p = end + 1;

    /* 12 chars (lsb low 48 bits) */
    lsb |= strtoull(p, &end, 16);
    if (end != p + 12) return BB_INVALID;

    out_uuid->msb = (int64_t)msb;
    out_uuid->lsb = (int64_t)lsb;
    return BB_OK;
}

int bytebuf_format_uuid(const ByteBufUUID* UUID16, char* out_str)
{
    if (!UUID16 || !out_str) return BB_INVALID;

    uint64_t msb = (uint64_t)UUID16->msb;
    uint64_t lsb = (uint64_t)UUID16->lsb;

    int written = snprintf(out_str, 37,
        "%08x-%04x-%04x-%04x-%012llx",
        (uint32_t)(msb >> 32),
        (uint16_t)(msb >> 16),
        (uint16_t)msb,
        (uint16_t)(lsb >> 48),
        (unsigned long long)(lsb & 0xFFFFFFFFFFFFULL));

    return (written == 36) ? BB_OK : BB_INVALID;
}

/* ------------------------------------------------------------------------- */
/* Raw Bytes                                                                 */
/* ------------------------------------------------------------------------- */

int bytebuf_read_bytes(ByteBuf* buf, uint8_t* out_data, size_t len)
{
    if (!buf || !out_data) return BB_INVALID;
    if (buf->read_pos + len > buf->write_pos) return BB_EOF;
    memcpy(out_data, buf->data + buf->read_pos, len);
    buf->read_pos += len;
    return BB_OK;
}

int bytebuf_write_bytes(ByteBuf* buf, const uint8_t* data, size_t len)
{
    if (!buf || !data) return BB_INVALID;
    if (bytebuf_ensure_capacity(buf, len) != BB_OK) return BB_OOM;
    memcpy(buf->data + buf->write_pos, data, len);
    buf->write_pos += len;
    return BB_OK;
}

/* ------------------------------------------------------------------------- */
/* Debug                                                                     */
/* ------------------------------------------------------------------------- */

void bytebuf_debug_hex(const ByteBuf* buf, char* out_str, size_t max_len)
{
    if (!buf || !out_str) return;

    size_t len = bytebuf_size(buf);
    if (max_len > 0 && len > max_len) len = max_len;

    char* p = out_str;
    size_t remaining = len * 3 + 1;  /* "XX " per byte + NUL */

    for (size_t i = 0; i < len && remaining > 3; i++) {
        int written = snprintf(p, remaining, "%02X ", buf->data[i]);
        if (written <= 0) break;
        p += written;
        remaining -= (size_t)written;
    }
    *p = '\0';
}
