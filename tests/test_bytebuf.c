#include "bytebuf.h"

#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

/* Test buffer create/destroy */
void test_create_destroy(void)
{
    ByteBuf* buf = NULL;
    assert(bytebuf_create(0, &buf) == 0);
    assert(buf != NULL);
    assert(bytebuf_size(buf) == 0);
    assert(bytebuf_readable_bytes(buf) == 0);
    assert(bytebuf_writable_bytes(buf) >= BYTEBUF_DEFAULT_CAPACITY);
    bytebuf_destroy(buf);

    /* Test with custom capacity */
    assert(bytebuf_create(100, &buf) == 0);
    assert(bytebuf_writable_bytes(buf) >= 100);
    bytebuf_destroy(buf);

    bytebuf_destroy(NULL);  /* Safe */
    printf("test_create_destroy passed\n");
}

/* Test buffer wrap */
void test_wrap(void)
{
    uint8_t data[16] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08,
                        0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10};
    ByteBuf* buf = NULL;

    assert(bytebuf_wrap(data, 16, &buf) == 0);
    assert(bytebuf_size(buf) == 16);
    assert(bytebuf_readable_bytes(buf) == 16);
    assert(bytebuf_writable_bytes(buf) == 0);  /* Wrapped buffers not writable */
    assert(buf->owns_data == false);

    bytebuf_destroy(buf);  /* Should not free data */
    assert(data[0] == 0x01);  /* Data intact */

    printf("test_wrap passed\n");
}

/* Test clear */
void test_clear(void)
{
    ByteBuf* buf = NULL;
    assert(bytebuf_create(0, &buf) == 0);
    bytebuf_write_u8(buf, 0xFF);
    bytebuf_write_u8(buf, 0xFE);
    assert(bytebuf_size(buf) == 2);

    bytebuf_clear(buf);
    assert(bytebuf_size(buf) == 0);
    assert(bytebuf_readable_bytes(buf) == 0);
    assert(bytebuf_writable_bytes(buf) >= BYTEBUF_DEFAULT_CAPACITY);

    bytebuf_destroy(buf);
    printf("test_clear passed\n");
}

/* Test ensure_capacity growth */
void test_ensure_capacity(void)
{
    ByteBuf* buf = NULL;
    assert(bytebuf_create(16, &buf) == 0);
    size_t initial_cap = buf->capacity;

    /* Fill buffer */
    for (int i = 0; i < 16; i++) {
        bytebuf_write_u8(buf, (uint8_t)i);
    }
    assert(buf->capacity == initial_cap);

    /* Write more - should grow */
    bytebuf_write_u8(buf, 0xFF);
    assert(buf->capacity > initial_cap);
    assert(bytebuf_size(buf) == 17);

    bytebuf_destroy(buf);
    printf("test_ensure_capacity passed\n");
}

/* Test read/write pointers */
void test_pointers(void)
{
    ByteBuf* buf = NULL;
    assert(bytebuf_create(32, &buf) == 0);

    /* Write some data */
    uint8_t test_data[] = {0x01, 0x02, 0x03, 0x04, 0x05};
    bytebuf_write_bytes(buf, test_data, 5);

    /* Read pointer */
    size_t readable = 0;
    const uint8_t* rptr = bytebuf_read_ptr(buf, &readable);
    assert(rptr != NULL);
    assert(readable == 5);
    assert(memcmp(rptr, test_data, 5) == 0);

    /* Advance read */
    bytebuf_advance_read(buf, 2);
    rptr = bytebuf_read_ptr(buf, &readable);
    assert(readable == 3);
    assert(memcmp(rptr, test_data + 2, 3) == 0);

    /* Write pointer */
    size_t writable = 0;
    uint8_t* wptr = bytebuf_write_ptr(buf, &writable);
    assert(wptr != NULL);
    assert(writable >= 27);  /* 32 - 5 */

    bytebuf_destroy(buf);
    printf("test_pointers passed\n");
}

/* Test basic primitives */
void test_primitives(void)
{
    ByteBuf* buf = NULL;
    assert(bytebuf_create(0, &buf) == 0);

    /* u8/i8 */
    bytebuf_write_u8(buf, 0xFF);
    bytebuf_write_i8(buf, -1);
    uint8_t u8;
    int8_t i8;
    bytebuf_read_u8(buf, &u8); assert(u8 == 0xFF);
    bytebuf_read_i8(buf, &i8); assert(i8 == -1);

    /* bool */
    bytebuf_write_bool(buf, true);
    bytebuf_write_bool(buf, false);
    bool b1, b2;
    bytebuf_read_bool(buf, &b1); assert(b1 == true);
    bytebuf_read_bool(buf, &b2); assert(b2 == false);

    /* u16/i16 */
    bytebuf_write_u16(buf, 0x1234);
    bytebuf_write_i16(buf, -100);
    uint16_t u16; int16_t i16;
    bytebuf_read_u16(buf, &u16); assert(u16 == 0x1234);
    bytebuf_read_i16(buf, &i16); assert(i16 == -100);

    /* u32/i32 */
    bytebuf_write_u32(buf, 0x12345678);
    bytebuf_write_i32(buf, -123456);
    uint32_t u32; int32_t i32;
    bytebuf_read_u32(buf, &u32); assert(u32 == 0x12345678);
    bytebuf_read_i32(buf, &i32); assert(i32 == -123456);

    /* u64/i64 */
    bytebuf_write_u64(buf, 0x123456789ABCDEF0ULL);
    bytebuf_write_i64(buf, -9876543210LL);
    uint64_t u64; int64_t i64;
    bytebuf_read_u64(buf, &u64); assert(u64 == 0x123456789ABCDEF0ULL);
    bytebuf_read_i64(buf, &i64); assert(i64 == -9876543210LL);

    /* float */
    float f_in = 3.14159f, f_out;
    bytebuf_write_float(buf, f_in);
    bytebuf_read_float(buf, &f_out);
    assert(fabsf(f_out - f_in) < 0.0001f);

    /* double */
    double d_in = 2.718281828459045, d_out;
    bytebuf_write_double(buf, d_in);
    bytebuf_read_double(buf, &d_out);
    assert(fabs(d_out - d_in) < 0.0000001);

    bytebuf_destroy(buf);
    printf("test_primitives passed\n");
}

/* Test VarInt */
void test_varint(void)
{
    ByteBuf* buf = NULL;
    assert(bytebuf_create(0, &buf) == 0);

    struct { int32_t val; size_t expected_size; } test_cases[] = {
        {0, 1},
        {1, 1},
        {127, 1},
        {128, 2},
        {255, 2},
        {2097151, 3},      /* 0x1FFFFF */
        {268435455, 4},    /* 0xFFFFFFF */
        {2147483647, 5},   /* INT32_MAX */
    };

    for (size_t i = 0; i < sizeof(test_cases)/sizeof(test_cases[0]); i++) {
        int32_t val = test_cases[i].val;
        size_t expected = test_cases[i].expected_size;

        assert(bytebuf_varint_size(val) == expected);
        assert(bytebuf_write_varint(buf, val) == 0);
    }

    /* Read back and verify */
    for (size_t i = 0; i < sizeof(test_cases)/sizeof(test_cases[0]); i++) {
        int32_t val = test_cases[i].val;
        int32_t read_val;
        assert(bytebuf_read_varint(buf, &read_val) == 0);
        assert(read_val == val);
    }

    /* Test overflow detection (6 bytes) */
    ByteBuf* overflow_buf = NULL;
    uint8_t overflow_data[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x01};  /* Invalid: 6 bytes */
    assert(bytebuf_wrap(overflow_data, 6, &overflow_buf) == 0);
    int32_t dummy;
    assert(bytebuf_read_varint(overflow_buf, &dummy) != 0);  /* Should fail */
    bytebuf_destroy(overflow_buf);

    /* Test negative value rejection */
    assert(bytebuf_write_varint(buf, -1) != 0);

    bytebuf_destroy(buf);
    printf("test_varint passed\n");
}

/* Test VarLong */
void test_varlong(void)
{
    ByteBuf* buf = NULL;
    assert(bytebuf_create(0, &buf) == 0);

    struct { int64_t val; size_t expected_size; } test_cases[] = {
        {0, 1},
        {1, 1},
        {127, 1},
        {128, 2},
        {0xFFFFFFFFFFFFFFFFULL, 10},  /* UINT64_MAX = 10 bytes */
    };

    for (size_t i = 0; i < sizeof(test_cases)/sizeof(test_cases[0]); i++) {
        int64_t val = test_cases[i].val;
        size_t expected = test_cases[i].expected_size;
        assert(bytebuf_varlong_size(val) == expected);
        assert(bytebuf_write_varlong(buf, val) == 0);
    }

    for (size_t i = 0; i < sizeof(test_cases)/sizeof(test_cases[0]); i++) {
        int64_t val = test_cases[i].val;
        int64_t read_val;
        assert(bytebuf_read_varlong(buf, &read_val) == 0);
        assert(read_val == val);
    }

    bytebuf_destroy(buf);
    printf("test_varlong passed\n");
}

/* Test strings */
void test_strings(void)
{
    ByteBuf* buf = NULL;
    assert(bytebuf_create(0, &buf) == 0);

    const char* test_strings[] = {
        "",
        "Hello",
        "Hello, World!",
        "Unicode: \xE2\x9C\x93",  /* UTF-8 checkmark */
        "123456789012345678901234567890",  /* 30 chars */
    };

    for (size_t i = 0; i < sizeof(test_strings)/sizeof(test_strings[0]); i++) {
        const char* s = test_strings[i];
        size_t expected = bytebuf_string_size(s);
        assert(bytebuf_write_string(buf, s) == 0);
        assert(bytebuf_size(buf) > 0);
    }

    for (size_t i = 0; i < sizeof(test_strings)/sizeof(test_strings[0]); i++) {
        char out[256];
        size_t len;
        assert(bytebuf_read_string(buf, out, sizeof(out), &len) == 0);
        assert(strcmp(out, test_strings[i]) == 0);
        assert(len == strlen(test_strings[i]));
    }

    /* Test buffer too small */
    ByteBuf* small_buf = NULL;
    assert(bytebuf_create(0, &small_buf) == 0);
    bytebuf_write_string(small_buf, "Hello World");  /* 11 chars + varint */
    char tiny[5];
    assert(bytebuf_read_string(small_buf, tiny, 5, NULL) != 0);  /* Buffer too small */
    bytebuf_destroy(small_buf);

    /* Test max_len = 0 */
    assert(bytebuf_read_string(buf, tiny, 0, NULL) != 0);

    bytebuf_destroy(buf);
    printf("test_strings passed\n");
}

/* Test UUID */
void test_uuid(void)
{
    ByteBuf* buf = NULL;
    assert(bytebuf_create(0, &buf) == 0);

    ByteBufUUID uuid1 = { .msb = 0x0123456789ABCDEF, .lsb = 0xFEDCBA9876543210 };
    ByteBufUUID uuid2 = {0};

    assert(bytebuf_write_uuid(buf, &uuid1) == 0);
    assert(bytebuf_size(buf) == 16);

    assert(bytebuf_read_uuid(buf, &uuid2) == 0);
    assert(uuid1.msb == uuid2.msb);
    assert(uuid1.lsb == uuid2.lsb);

    /* Test parse/format roundtrip */
    const char* uuid_str = "01234567-89ab-cdef-fedc-ba9876543210";
    ByteBufUUID uuid3 = {0};
    assert(bytebuf_parse_uuid(uuid_str, &uuid3) == 0);
    assert(uuid3.msb == 0x0123456789ABCDEF);
    assert(uuid3.lsb == 0xFEDCBA9876543210);

    char formatted[37];
    assert(bytebuf_format_uuid(&uuid3, formatted) == 0);
    assert(strcmp(formatted, uuid_str) == 0);

    /* Test invalid UUID strings */
    assert(bytebuf_parse_uuid("invalid", &uuid3) != 0);
    assert(bytebuf_parse_uuid("01234567-89ab-cdef-fedc-ba987654321", &uuid3) != 0);  /* Too short */
    assert(bytebuf_parse_uuid("01234567-89ab-cdef-fedc-ba98765432100", &uuid3) != 0); /* Too long */
    assert(bytebuf_parse_uuid("GGGGGGGG-89ab-cdef-fedc-ba9876543210", &uuid3) != 0);  /* Invalid hex */

    bytebuf_destroy(buf);
    printf("test_uuid passed\n");
}

/* Test raw bytes */
void test_raw_bytes(void)
{
    ByteBuf* buf = NULL;
    assert(bytebuf_create(0, &buf) == 0);

    uint8_t data[] = {0xDE, 0xAD, 0xBE, 0xEF, 0xCA, 0xFE, 0xBA, 0xBE};
    uint8_t out[8] = {0};

    assert(bytebuf_write_bytes(buf, data, 8) == 0);
    assert(bytebuf_read_bytes(buf, out, 8) == 0);
    assert(memcmp(data, out, 8) == 0);

    /* Partial read */
    bytebuf_clear(buf);
    bytebuf_write_bytes(buf, data, 8);
    assert(bytebuf_read_bytes(buf, out, 4) == 0);
    assert(memcmp(out, data, 4) == 0);
    assert(bytebuf_read_bytes(buf, out + 4, 4) == 0);
    assert(memcmp(out, data, 8) == 0);

    /* EOF on over-read */
    assert(bytebuf_read_bytes(buf, out, 1) != 0);

    bytebuf_destroy(buf);
    printf("test_raw_bytes passed\n");
}

/* Test bounds checking */
void test_bounds(void)
{
    ByteBuf* buf = NULL;
    assert(bytebuf_create(4, &buf) == 0);  /* Small buffer */

    /* Write past capacity - should grow */
    for (int i = 0; i < 10; i++) {
        assert(bytebuf_write_u8(buf, (uint8_t)i) == 0);
    }
    assert(buf->capacity >= 10);

    /* Read past end */
    bytebuf_clear(buf);
    bytebuf_write_u8(buf, 0x01);
    bytebuf_write_u8(buf, 0x02);
    uint8_t val;
    assert(bytebuf_read_u8(buf, &val) == 0); assert(val == 0x01);
    assert(bytebuf_read_u8(buf, &val) == 0); assert(val == 0x02);
    assert(bytebuf_read_u8(buf, &val) != 0);  /* EOF */

    /* Read u16 past end */
    bytebuf_clear(buf);
    bytebuf_write_u8(buf, 0x01);
    uint16_t u16;
    assert(bytebuf_read_u16(buf, &u16) != 0);

    /* Read string with invalid length */
    bytebuf_clear(buf);
    bytebuf_write_varint(buf, 100);  /* Claims 100 bytes */
    bytebuf_write_u8(buf, 0x01);     /* But only 1 byte */
    char str[10];
    assert(bytebuf_read_string(buf, str, 10, NULL) != 0);

    bytebuf_destroy(buf);
    printf("test_bounds passed\n");
}

/* Test debug hex */
void test_debug_hex(void)
{
    ByteBuf* buf = NULL;
    assert(bytebuf_create(0, &buf) == 0);
    bytebuf_write_u8(buf, 0xDE);
    bytebuf_write_u8(buf, 0xAD);
    bytebuf_write_u8(buf, 0xBE);
    bytebuf_write_u8(buf, 0xEF);

    char hex[64];
    bytebuf_debug_hex(buf, hex, 0);
    assert(strstr(hex, "DE") != NULL);
    assert(strstr(hex, "AD") != NULL);
    assert(strstr(hex, "BE") != NULL);
    assert(strstr(hex, "EF") != NULL);

    bytebuf_destroy(buf);
    printf("test_debug_hex passed\n");
}

/* Test advance read/write */
void test_advance(void)
{
    ByteBuf* buf = NULL;
    assert(bytebuf_create(16, &buf) == 0);
    bytebuf_write_u8(buf, 1);
    bytebuf_write_u8(buf, 2);
    bytebuf_write_u8(buf, 3);

    /* Advance read */
    assert(bytebuf_advance_read(buf, 2) == 0);
    assert(bytebuf_readable_bytes(buf) == 1);
    uint8_t val;
    assert(bytebuf_read_u8(buf, &val) == 0);
    assert(val == 3);

    /* Advance read past end fails */
    assert(bytebuf_advance_read(buf, 10) != 0);

    /* Advance write */
    bytebuf_clear(buf);
    assert(bytebuf_advance_write(buf, 5) == 0);
    assert(buf->write_pos == 5);

    /* Advance write past capacity fails */
    assert(bytebuf_advance_write(buf, 100) != 0);

    bytebuf_destroy(buf);
    printf("test_advance passed\n");
}

/* Test round-trip of all types */
void test_roundtrip(void)
{
    ByteBuf* buf = NULL;
    assert(bytebuf_create(0, &buf) == 0);

    /* Write a packet-like structure */
    bytebuf_write_varint(buf, 0x12345678);     /* Packet ID */
    bytebuf_write_string(buf, "TestPlayer");   /* Username */
    bytebuf_write_i32(buf, 100);               /* X */
    bytebuf_write_i32(buf, 64);                /* Y */
    bytebuf_write_i32(buf, 200);               /* Z */
    bytebuf_write_float(buf, 1.57f);           /* Yaw */
    bytebuf_write_float(buf, 0.0f);            /* Pitch */
    bytebuf_write_bool(buf, true);             /* On ground */

    ByteBufUUID uuid = { .msb = 0x1122334455667788, .lsb = 0x99AABBCCDDEEFF00 };
    bytebuf_write_uuid(buf, &uuid);

    /* Read back */
    int32_t packet_id; char name[32]; int32_t x, y, z; float yaw, pitch; bool on_ground; ByteBufUUID uuid2;

    assert(bytebuf_read_varint(buf, &packet_id) == 0);
    assert(packet_id == 0x12345678);

    assert(bytebuf_read_string(buf, name, 32, NULL) == 0);
    assert(strcmp(name, "TestPlayer") == 0);

    assert(bytebuf_read_i32(buf, &x) == 0); assert(x == 100);
    assert(bytebuf_read_i32(buf, &y) == 0); assert(y == 64);
    assert(bytebuf_read_i32(buf, &z) == 0); assert(z == 200);

    assert(bytebuf_read_float(buf, &yaw) == 0); assert(fabsf(yaw - 1.57f) < 0.001f);
    assert(bytebuf_read_float(buf, &pitch) == 0); assert(fabsf(pitch - 0.0f) < 0.001f);

    assert(bytebuf_read_bool(buf, &on_ground) == 0); assert(on_ground == true);

    assert(bytebuf_read_uuid(buf, &uuid2) == 0);
    assert(uuid.msb == uuid2.msb && uuid.lsb == uuid2.lsb);

    bytebuf_destroy(buf);
    printf("test_roundtrip passed\n");
}

int main(void)
{
    test_create_destroy();
    test_wrap();
    test_clear();
    test_ensure_capacity();
    test_pointers();
    test_primitives();
    test_varint();
    test_varlong();
    test_strings();
    test_uuid();
    test_raw_bytes();
    test_bounds();
    test_debug_hex();
    test_advance();
    test_roundtrip();

    printf("\nAll bytebuf tests passed!\n");
    return 0;
}