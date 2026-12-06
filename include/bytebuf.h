#ifndef CELLULAR_CRAFT_BYTEBUF_H
#define CELLULAR_CRAFT_BYTEBUF_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @file bytebuf.h
 * @brief Bounds-checked byte buffer with Minecraft protocol serialization helpers.
 *
 * Implements Minecraft Java Edition data types:
 * - VarInt (max 5 bytes, zigzag not used - standard LEB128)
 * - VarLong (max 10 bytes)
 * - Big-endian int16/int32/int64/float/double
 * - Boolean (1 byte)
 * - Length-prefixed UTF-8 strings (VarInt length + bytes)
 * - UUID16 (128-bit, two int64s or 16 raw bytes)
 *
 * All read/write functions return 0 on success, non-zero on error
 * (bounds overflow, invalid VarInt length, etc.).
 *
 * Ownership model:
 * - ByteBuf created by bytebuf_create() or bytebuf_wrap().
 * - bytebuf_create() owns its buffer; bytebuf_wrap() does not.
 * - Caller must call bytebuf_destroy() for created buffers.
 * - No global state; all operations take explicit ByteBuf*.
 */

/**
 * @brief Byte buffer structure.
 */
typedef struct ByteBuf {
    uint8_t* data;        /* Buffer data (owned if owns_data=true) */
    size_t capacity;      /* Total allocated capacity */
    size_t read_pos;      /* Current read position */
    size_t write_pos;     /* Current write position */
    bool owns_data;       /* Whether buffer owns data (free on destroy) */
} ByteBuf;

/**
 * @brief Create a new byte buffer with initial capacity.
 *
 * @param initial_capacity Initial capacity in bytes (0 = default 256).
 * @param out_buf Pointer to receive created buffer.
 * @return 0 on success, non-zero on failure.
 */
int bytebuf_create(size_t initial_capacity, ByteBuf** out_buf);

/**
 * @brief Create a byte buffer wrapping existing memory (no ownership).
 *
 * The buffer will not free the data on destroy.
 * Capacity is fixed to the provided size.
 *
 * @param data Pointer to existing data.
 * @param size Size of data in bytes.
 * @param out_buf Pointer to receive created buffer.
 * @return 0 on success, non-zero on failure.
 */
int bytebuf_wrap(uint8_t* data, size_t size, ByteBuf** out_buf);

/**
 * @brief Destroy a byte buffer and free owned data.
 *
 * Safe to call on NULL.
 *
 * @param buf Buffer to destroy.
 */
void bytebuf_destroy(ByteBuf* buf);

/**
 * @brief Reset buffer positions to start (keeps data).
 *
 * @param buf Buffer to reset.
 */
void bytebuf_clear(ByteBuf* buf);

/**
 * @brief Ensure buffer has at least additional bytes of write capacity.
 *
 * Grows buffer exponentially (2x) if needed.
 *
 * @param buf Buffer to grow.
 * @param additional Minimum additional bytes needed.
 * @return 0 on success, non-zero on failure (OOM).
 */
int bytebuf_ensure_capacity(ByteBuf* buf, size_t additional);

/**
 * @brief Get number of readable bytes remaining.
 *
 * @param buf Buffer to query.
 * @return Bytes available for reading (write_pos - read_pos).
 */
size_t bytebuf_readable_bytes(const ByteBuf* buf);

/**
 * @brief Get number of writable bytes remaining without growing.
 *
 * @param buf Buffer to query.
 * @return Bytes available for writing (capacity - write_pos).
 */
size_t bytebuf_writable_bytes(const ByteBuf* buf);

/**
 * @brief Get total bytes written (write_pos).
 *
 * @param buf Buffer to query.
 * @return Number of bytes written.
 */
size_t bytebuf_size(const ByteBuf* buf);

/**
 * @brief Get pointer to readable data (for zero-copy reads).
 *
 * @param buf Buffer to query.
 * @param out_len Pointer to receive readable length (may be NULL).
 * @return Pointer to readable data, or NULL if empty.
 */
const uint8_t* bytebuf_read_ptr(const ByteBuf* buf, size_t* out_len);

/**
 * @brief Get pointer to writable data (for zero-copy writes).
 *
 * @param buf Buffer to query.
 * @param out_len Pointer to receive writable length (may be NULL).
 * @return Pointer to writable region, or NULL if full.
 */
uint8_t* bytebuf_write_ptr(ByteBuf* buf, size_t* out_len);

/**
 * @brief Advance read position by n bytes.
 *
 * @param buf Buffer to advance.
 * @param n Bytes to advance.
 * @return 0 on success, non-zero if would exceed write_pos.
 */
int bytebuf_advance_read(ByteBuf* buf, size_t n);

/**
 * @brief Set read position to absolute offset.
 *
 * @param buf Buffer to modify.
 * @param pos New read position (must be <= write_pos).
 * @return 0 on success, non-zero if pos > write_pos.
 */
int bytebuf_set_read_pos(ByteBuf* buf, size_t pos);

/**
 * @brief Advance write position by n bytes.
 *
 * @param buf Buffer to advance.
 * @param n Bytes to advance.
 * @return 0 on success, non-zero if would exceed capacity.
 */
int bytebuf_advance_write(ByteBuf* buf, size_t n);

/* ========================================================================= */
/* Primitive Read/Write (Big-Endian / Network Byte Order)                    */
/* ========================================================================= */

/** Read uint8_t (byte) */
int bytebuf_read_u8(ByteBuf* buf, uint8_t* out_val);

/** Write uint8_t (byte) */
int bytebuf_write_u8(ByteBuf* buf, uint8_t val);

/** Read int8_t */
int bytebuf_read_i8(ByteBuf* buf, int8_t* out_val);

/** Write int8_t */
int bytebuf_write_i8(ByteBuf* buf, int8_t val);

/** Read bool (1 byte: 0=false, 1=true) */
int bytebuf_read_bool(ByteBuf* buf, bool* out_val);

/** Write bool (1 byte: 0=false, 1=true) */
int bytebuf_write_bool(ByteBuf* buf, bool val);

/** Read big-endian int16_t */
int bytebuf_read_i16(ByteBuf* buf, int16_t* out_val);

/** Write big-endian int16_t */
int bytebuf_write_i16(ByteBuf* buf, int16_t val);

/** Read big-endian uint16_t */
int bytebuf_read_u16(ByteBuf* buf, uint16_t* out_val);

/** Write big-endian uint16_t */
int bytebuf_write_u16(ByteBuf* buf, uint16_t val);

/** Read big-endian int32_t */
int bytebuf_read_i32(ByteBuf* buf, int32_t* out_val);

/** Write big-endian int32_t */
int bytebuf_write_i32(ByteBuf* buf, int32_t val);

/** Read big-endian uint32_t */
int bytebuf_read_u32(ByteBuf* buf, uint32_t* out_val);

/** Write big-endian uint32_t */
int bytebuf_write_u32(ByteBuf* buf, uint32_t val);

/** Read big-endian int64_t */
int bytebuf_read_i64(ByteBuf* buf, int64_t* out_val);

/** Write big-endian int64_t */
int bytebuf_write_i64(ByteBuf* buf, int64_t val);

/** Read big-endian uint64_t */
int bytebuf_read_u64(ByteBuf* buf, uint64_t* out_val);

/** Write big-endian uint64_t */
int bytebuf_write_u64(ByteBuf* buf, uint64_t val);

/** Read big-endian float (IEEE 754) */
int bytebuf_read_float(ByteBuf* buf, float* out_val);

/** Write big-endian float (IEEE 754) */
int bytebuf_write_float(ByteBuf* buf, float val);

/** Read big-endian double (IEEE 754) */
int bytebuf_read_double(ByteBuf* buf, double* out_val);

/** Write big-endian double (IEEE 754) */
int bytebuf_write_double(ByteBuf* buf, double val);

/* ========================================================================= */
/* VarInt / VarLong (LEB128, max 5/10 bytes, no zigzag)                      */
/* ========================================================================= */

/**
 * @brief Read a VarInt (max 5 bytes, unsigned LEB128).
 *
 * Minecraft protocol: up to 5 bytes, continuation bit (0x80) on all but last.
 * Value must fit in int32_t (max 5 bytes = 35 bits, but protocol limits to 32).
 *
 * @param buf Buffer to read from.
 * @param out_val Pointer to receive decoded value.
 * @return 0 on success, non-zero on error (overflow, max bytes exceeded, EOF).
 */
int bytebuf_read_varint(ByteBuf* buf, int32_t* out_val);

/**
 * @brief Write a VarInt (unsigned LEB128, max 5 bytes).
 *
 * @param buf Buffer to write to.
 * @param val Value to encode (must be >= 0, fits in 32 bits).
 * @return 0 on success, non-zero on error (buffer full).
 */
int bytebuf_write_varint(ByteBuf* buf, int32_t val);

/**
 * @brief Read a VarLong (max 10 bytes, unsigned LEB128).
 *
 * @param buf Buffer to read from.
 * @param out_val Pointer to receive decoded value.
 * @return 0 on success, non-zero on error.
 */
int bytebuf_read_varlong(ByteBuf* buf, int64_t* out_val);

/**
 * @brief Write a VarLong (unsigned LEB128, max 10 bytes).
 *
 * @param buf Buffer to write to.
 * @param val Value to encode (must be >= 0, fits in 64 bits).
 * @return 0 on success, non-zero on error.
 */
int bytebuf_write_varlong(ByteBuf* buf, int64_t val);

/**
 * @brief Get encoded size of a VarInt without writing.
 *
 * @param val Value to measure.
 * @return Number of bytes (1-5).
 */
size_t bytebuf_varint_size(int32_t val);

/**
 * @brief Get encoded size of a VarLong without writing.
 *
 * @param val Value to measure.
 * @return Number of bytes (1-10).
 */
size_t bytebuf_varlong_size(int64_t val);

/* ========================================================================= */
/* Strings (Length-Prefixed UTF-8)                                           */
/* ========================================================================= */

/**
 * @brief Read a length-prefixed UTF-8 string.
 *
 * Length is encoded as VarInt. String must be valid UTF-8.
 * Output buffer is NUL-terminated.
 *
 * @param buf Buffer to read from.
 * @param out_str Buffer to receive string (must be at least max_len bytes).
 * @param max_len Maximum bytes to read (including NUL terminator).
 * @param out_len Pointer to receive actual string length (excluding NUL, may be NULL).
 * @return 0 on success, non-zero on error (EOF, invalid length, buffer too small, invalid UTF-8).
 */
int bytebuf_read_string(ByteBuf* buf, char* out_str, size_t max_len, size_t* out_len);

/**
 * @brief Write a length-prefixed UTF-8 string.
 *
 * Length is encoded as VarInt. String must be valid UTF-8.
 *
 * @param buf Buffer to write to.
 * @param str NUL-terminated string to write.
 * @return 0 on success, non-zero on error (buffer full).
 */
int bytebuf_write_string(ByteBuf* buf, const char* str);

/**
 * @brief Get encoded size of a string without writing.
 *
 * @param str NUL-terminated string.
 * @return Total bytes (VarInt length + string bytes).
 */
size_t bytebuf_string_size(const char* str);

/* ========================================================================= */
/* UUID16 (128-bit)                                                            */
/* ========================================================================= */

/**
 * @brief UUID16 structure (two int64s: most significant, least significant).
 */
typedef struct {
    int64_t msb;  /* Most significant 64 bits */
    int64_t lsb;  /* Least significant 64 bits */
} ByteBufUUID;

/**
 * @brief Read a UUID16 (16 bytes, big-endian, two int64s).
 *
 * Minecraft protocol: 16 bytes = two int64s (msb, lsb) in big-endian.
 *
 * @param buf Buffer to read from.
 * @param out_uuid Pointer to receive UUID16.
 * @return 0 on success, non-zero on error (EOF).
 */
int bytebuf_read_uuid(ByteBuf* buf, ByteBufUUID* out_uuid);

/**
 * @brief Write a UUID16 (16 bytes, big-endian, two int64s).
 *
 * @param buf Buffer to write to.
 * @param UUID16 UUID16 to write.
 * @return 0 on success, non-zero on error (buffer full).
 */
int bytebuf_write_uuid(ByteBuf* buf, const ByteBufUUID* UUID16);

/**
 * @brief Parse UUID16 string (xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx) to ByteBufUUID.
 *
 * @param str UUID16 string (36 chars + NUL).
 * @param out_uuid Pointer to receive parsed UUID16.
 * @return 0 on success, non-zero on invalid format.
 */
int bytebuf_parse_uuid(const char* str, ByteBufUUID* out_uuid);

/**
 * @brief Format UUID16 to string (xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx).
 *
 * @param UUID16 UUID16 to format.
 * @param out_str Buffer to receive string (at least 37 bytes).
 * @return 0 on success, non-zero on buffer too small.
 */
int bytebuf_format_uuid(const ByteBufUUID* UUID16, char* out_str);

/* ========================================================================= */
/* Byte Array / Raw Bytes                                                    */
/* ========================================================================= */

/**
 * @brief Read raw bytes into provided buffer.
 *
 * @param buf Buffer to read from.
 * @param out_data Destination buffer.
 * @param len Number of bytes to read.
 * @return 0 on success, non-zero on EOF.
 */
int bytebuf_read_bytes(ByteBuf* buf, uint8_t* out_data, size_t len);

/**
 * @brief Write raw bytes from provided buffer.
 *
 * @param buf Buffer to write to.
 * @param data Source data.
 * @param len Number of bytes to write.
 * @return 0 on success, non-zero on error (buffer full).
 */
int bytebuf_write_bytes(ByteBuf* buf, const uint8_t* data, size_t len);

/* ========================================================================= */
/* Utility / Debug                                                           */
/* ========================================================================= */

/**
 * @brief Dump buffer contents as hex string for debugging.
 *
 * @param buf Buffer to dump.
 * @param out_str Output buffer (must be large enough: size*3 + 1).
 * @param max_len Maximum bytes to dump (0 = all).
 */
void bytebuf_debug_hex(const ByteBuf* buf, char* out_str, size_t max_len);

#ifdef __cplusplus
}
#endif

#endif /* CELLULAR_CRAFT_BYTEBUF_H */
