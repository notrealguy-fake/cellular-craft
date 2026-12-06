#include "account.h"

#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdio.h>

/* ------------------------------------------------------------------------- */
/* MD5 Implementation (RFC 1321) - Compact, public domain compatible         */
/* ------------------------------------------------------------------------- */

typedef struct {
    uint32_t state[4];   /* State (ABCD) */
    uint32_t count[2];   /* Number of bits, modulo 2^64 (lsb first) */
    uint8_t buffer[64];  /* Input buffer */
} MD5Context;

/* MD5 constants */
#define MD5_S11 7
#define MD5_S12 12
#define MD5_S13 17
#define MD5_S14 22
#define MD5_S21 5
#define MD5_S22 9
#define MD5_S23 14
#define MD5_S24 20
#define MD5_S31 4
#define MD5_S32 11
#define MD5_S33 16
#define MD5_S34 23
#define MD5_S41 6
#define MD5_S42 10
#define MD5_S43 15
#define MD5_S44 21

/* F, G, H, I are basic MD5 functions */
#define MD5_F(x, y, z) (((x) & (y)) | ((~x) & (z)))
#define MD5_G(x, y, z) (((x) & (z)) | ((y) & (~z)))
#define MD5_H(x, y, z) ((x) ^ (y) ^ (z))
#define MD5_I(x, y, z) ((y) ^ ((x) | (~z)))

/* ROTATE_LEFT rotates x left n bits */
#define MD5_ROTATE_LEFT(x, n) (((x) << (n)) | ((x) >> (32 - (n))))

/* FF, GG, HH, II transformations for rounds 1, 2, 3, 4 */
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

static void md5_init(MD5Context* ctx)
{
    ctx->count[0] = ctx->count[1] = 0;
    ctx->state[0] = 0x67452301;
    ctx->state[1] = 0xefcdab89;
    ctx->state[2] = 0x98badcfe;
    ctx->state[3] = 0x10325476;
}

static void md5_transform(uint32_t state[4], const uint8_t block[64])
{
    uint32_t a = state[0], b = state[1], c = state[2], d = state[3];
    uint32_t x[16];

    /* Decode 64 bytes into 16 32-bit words (little-endian) */
    for (int i = 0, j = 0; i < 16; i++, j += 4) {
        x[i] = (uint32_t)block[j] |
               ((uint32_t)block[j+1] << 8) |
               ((uint32_t)block[j+2] << 16) |
               ((uint32_t)block[j+3] << 24);
    }

    /* Round 1 */
    MD5_FF(a, b, c, d, x[ 0], MD5_S11, 0xd76aa478);
    MD5_FF(d, a, b, c, x[ 1], MD5_S12, 0xe8c7b756);
    MD5_FF(c, d, a, b, x[ 2], MD5_S13, 0x242070db);
    MD5_FF(b, c, d, a, x[ 3], MD5_S14, 0xc1bdceee);
    MD5_FF(a, b, c, d, x[ 4], MD5_S11, 0xf57c0faf);
    MD5_FF(d, a, b, c, x[ 5], MD5_S12, 0x4787c62a);
    MD5_FF(c, d, a, b, x[ 6], MD5_S13, 0xa8304613);
    MD5_FF(b, c, d, a, x[ 7], MD5_S14, 0xfd469501);
    MD5_FF(a, b, c, d, x[ 8], MD5_S11, 0x698098d8);
    MD5_FF(d, a, b, c, x[ 9], MD5_S12, 0x8b44f7af);
    MD5_FF(c, d, a, b, x[10], MD5_S13, 0xffff5bb1);
    MD5_FF(b, c, d, a, x[11], MD5_S14, 0x895cd7be);
    MD5_FF(a, b, c, d, x[12], MD5_S11, 0x6b901122);
    MD5_FF(d, a, b, c, x[13], MD5_S12, 0xfd987193);
    MD5_FF(c, d, a, b, x[14], MD5_S13, 0xa679438e);
    MD5_FF(b, c, d, a, x[15], MD5_S14, 0x49b40821);

    /* Round 2 */
    MD5_GG(a, b, c, d, x[ 1], MD5_S21, 0xf61e2562);
    MD5_GG(d, a, b, c, x[ 6], MD5_S22, 0xc040b340);
    MD5_GG(c, d, a, b, x[11], MD5_S23, 0x265e5a51);
    MD5_GG(b, c, d, a, x[ 0], MD5_S24, 0xe9b6c7aa);
    MD5_GG(a, b, c, d, x[ 5], MD5_S21, 0xd62f105d);
    MD5_GG(d, a, b, c, x[10], MD5_S22, 0x02441453);
    MD5_GG(c, d, a, b, x[15], MD5_S23, 0xd8a1e681);
    MD5_GG(b, c, d, a, x[ 4], MD5_S24, 0xe7d3fbc8);
    MD5_GG(a, b, c, d, x[ 9], MD5_S21, 0x21e1cde6);
    MD5_GG(d, a, b, c, x[14], MD5_S22, 0xc33707d6);
    MD5_GG(c, d, a, b, x[ 3], MD5_S23, 0xf4d50d87);
    MD5_GG(b, c, d, a, x[ 8], MD5_S24, 0x455a14ed);
    MD5_GG(a, b, c, d, x[13], MD5_S21, 0xa9e3e905);
    MD5_GG(d, a, b, c, x[ 2], MD5_S22, 0xfcefa3f8);
    MD5_GG(c, d, a, b, x[ 7], MD5_S23, 0x676f02d9);
    MD5_GG(b, c, d, a, x[12], MD5_S24, 0x8d2a4c8a);

    /* Round 3 */
    MD5_HH(a, b, c, d, x[ 5], MD5_S31, 0xfffa3942);
    MD5_HH(d, a, b, c, x[ 8], MD5_S32, 0x8771f681);
    MD5_HH(c, d, a, b, x[11], MD5_S33, 0x6d9d6122);
    MD5_HH(b, c, d, a, x[14], MD5_S34, 0xfde5380c);
    MD5_HH(a, b, c, d, x[ 1], MD5_S31, 0xa4beea44);
    MD5_HH(d, a, b, c, x[ 4], MD5_S32, 0x4bdecfa9);
    MD5_HH(c, d, a, b, x[ 7], MD5_S33, 0xf6bb4b60);
    MD5_HH(b, c, d, a, x[10], MD5_S34, 0xbebfbc70);
    MD5_HH(a, b, c, d, x[13], MD5_S31, 0x289b7ec6);
    MD5_HH(d, a, b, c, x[ 0], MD5_S32, 0xeaa127fa);
    MD5_HH(c, d, a, b, x[ 3], MD5_S33, 0xd4ef3085);
    MD5_HH(b, c, d, a, x[ 6], MD5_S34, 0x04881d05);
    MD5_HH(a, b, c, d, x[ 9], MD5_S31, 0xd9d4d039);
    MD5_HH(d, a, b, c, x[12], MD5_S32, 0xe6db99e5);
    MD5_HH(c, d, a, b, x[15], MD5_S33, 0x1fa27cf8);
    MD5_HH(b, c, d, a, x[ 2], MD5_S34, 0xc4ac5665);

    /* Round 4 */
    MD5_II(a, b, c, d, x[ 0], MD5_S41, 0xf4292244);
    MD5_II(d, a, b, c, x[ 7], MD5_S42, 0x432aff97);
    MD5_II(c, d, a, b, x[14], MD5_S43, 0xab9423a7);
    MD5_II(b, c, d, a, x[ 5], MD5_S44, 0xfc93a039);
    MD5_II(a, b, c, d, x[12], MD5_S41, 0x655b59c3);
    MD5_II(d, a, b, c, x[ 3], MD5_S42, 0x8f0ccc92);
    MD5_II(c, d, a, b, x[10], MD5_S43, 0xffeff47d);
    MD5_II(b, c, d, a, x[ 1], MD5_S44, 0x85845dd1);
    MD5_II(a, b, c, d, x[ 8], MD5_S41, 0x6fa87e4f);
    MD5_II(d, a, b, c, x[15], MD5_S42, 0xfe2ce6e0);
    MD5_II(c, d, a, b, x[ 6], MD5_S43, 0xa3014314);
    MD5_II(b, c, d, a, x[13], MD5_S44, 0x4e0811a1);
    MD5_II(a, b, c, d, x[ 4], MD5_S41, 0xf7537e82);
    MD5_II(d, a, b, c, x[11], MD5_S42, 0xbd3af235);
    MD5_II(c, d, a, b, x[ 2], MD5_S43, 0x2ad7d2bb);
    MD5_II(b, c, d, a, x[ 9], MD5_S44, 0xeb86d391);

    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
}

static void md5_update(MD5Context* ctx, const uint8_t* input, size_t len)
{
    uint32_t i, index, part_len;

    index = (uint32_t)((ctx->count[0] >> 3) & 0x3F);
    ctx->count[0] += (uint32_t)(len << 3);
    if (ctx->count[0] < (uint32_t)(len << 3)) {
        ctx->count[1]++;
    }
    ctx->count[1] += (uint32_t)(len >> 29);

    part_len = 64 - index;

    if (len >= part_len) {
        memcpy(&ctx->buffer[index], input, part_len);
        md5_transform(ctx->state, ctx->buffer);
        for (i = part_len; i + 63 < len; i += 64) {
            md5_transform(ctx->state, &input[i]);
        }
        index = 0;
    } else {
        i = 0;
    }

    memcpy(&ctx->buffer[index], &input[i], len - i);
}

static void md5_final(uint8_t digest[16], MD5Context* ctx)
{
    static const uint8_t padding[64] = {
        0x80, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
    };
    uint8_t bits[8];
    uint32_t index, pad_len;

    /* Save number of bits */
    for (int i = 0; i < 8; i++) {
        bits[i] = (uint8_t)((ctx->count[i >> 2] >> ((i & 3) << 3)) & 0xFF);
    }

    /* Pad out to 56 mod 64 */
    index = (uint32_t)((ctx->count[0] >> 3) & 0x3F);
    pad_len = (index < 56) ? (56 - index) : (120 - index);
    md5_update(ctx, padding, pad_len);

    /* Append length */
    md5_update(ctx, bits, 8);

    /* Store state in digest */
    for (int i = 0, j = 0; i < 4; i++, j += 4) {
        digest[j]     = (uint8_t)(ctx->state[i] & 0xFF);
        digest[j + 1] = (uint8_t)((ctx->state[i] >> 8) & 0xFF);
        digest[j + 2] = (uint8_t)((ctx->state[i] >> 16) & 0xFF);
        digest[j + 3] = (uint8_t)((ctx->state[i] >> 24) & 0xFF);
    }
}

/* Convenience function: compute MD5 of a string */
static void md5_string(const char* str, size_t len, uint8_t out_digest[16])
{
    MD5Context ctx;
    md5_init(&ctx);
    md5_update(&ctx, (const uint8_t*)str, len);
    md5_final(out_digest, &ctx);
}

/* ------------------------------------------------------------------------- */
/* AccountStore Implementation                                               */
/* ------------------------------------------------------------------------- */

struct AccountStore {
    Account* accounts;
    size_t count;
    size_t capacity;
};

const AccountStoreConfig ACCOUNT_STORE_DEFAULT_CONFIG = {
    .max_accounts = 16
};

int account_store_create(const AccountStoreConfig* config, AccountStore** out_store)
{
    if (!out_store) {
        return -1;
    }

    AccountStoreConfig cfg = config ? *config : ACCOUNT_STORE_DEFAULT_CONFIG;
    if (cfg.max_accounts == 0) {
        cfg.max_accounts = 16;
    }

    AccountStore* store = calloc(1, sizeof(AccountStore));
    if (!store) {
        return -1;
    }

    store->accounts = calloc(cfg.max_accounts, sizeof(Account));
    if (!store->accounts) {
        free(store);
        return -1;
    }

    store->capacity = cfg.max_accounts;
    store->count = 0;

    *out_store = store;
    return 0;
}

void account_store_destroy(AccountStore* store)
{
    if (!store) {
        return;
    }
    free(store->accounts);
    free(store);
}

bool account_validate_username(const char* username)
{
    if (!username) {
        return false;
    }

    size_t len = strlen(username);
    if (len < 1 || len > ACCOUNT_USERNAME_MAX_LEN) {
        return false;
    }

    for (size_t i = 0; i < len; i++) {
        char c = username[i];
        if (!((c >= 'A' && c <= 'Z') ||
              (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') ||
              c == '_')) {
            return false;
        }
    }

    return true;
}

int account_compute_offline_uuid(const char* username, char out_uuid[ACCOUNT_UUID_BUF_SIZE])
{
    if (!username || !out_uuid) {
        return -1;
    }

    if (!account_validate_username(username)) {
        return -1;
    }

    /* Construct "OfflinePlayer:<username>" */
    char namespace_str[64];
    int prefix_len = snprintf(namespace_str, sizeof(namespace_str), "OfflinePlayer:%s", username);
    if (prefix_len < 0 || prefix_len >= (int)sizeof(namespace_str)) {
        return -1;
    }

    /* Compute MD5 */
    uint8_t digest[16];
    md5_string(namespace_str, (size_t)prefix_len, digest);

    /* Set version to 3 (bits 4-7 of byte 6 = 0011) */
    /* Byte 6 is digest[6] (0-indexed) */
    digest[6] = (digest[6] & 0x0F) | 0x30;  /* Version 3 */

    /* Set variant to RFC 4122 (bits 6-7 of byte 8 = 10) */
    /* Byte 8 is digest[8] */
    digest[8] = (digest[8] & 0x3F) | 0x80;  /* Variant 1 (RFC 4122) */

    /* Format as UUID16 string: 8-4-4-4-12 */
    static const char* hex = "0123456789abcdef";
    char* p = out_uuid;

    /* 8 chars */
    for (int i = 0; i < 4; i++) {
        *p++ = hex[(digest[i] >> 4) & 0xF];
        *p++ = hex[digest[i] & 0xF];
    }
    *p++ = '-';

    /* 4 chars */
    for (int i = 4; i < 6; i++) {
        *p++ = hex[(digest[i] >> 4) & 0xF];
        *p++ = hex[digest[i] & 0xF];
    }
    *p++ = '-';

    /* 4 chars */
    for (int i = 6; i < 8; i++) {
        *p++ = hex[(digest[i] >> 4) & 0xF];
        *p++ = hex[digest[i] & 0xF];
    }
    *p++ = '-';

    /* 4 chars */
    for (int i = 8; i < 10; i++) {
        *p++ = hex[(digest[i] >> 4) & 0xF];
        *p++ = hex[digest[i] & 0xF];
    }
    *p++ = '-';

    /* 12 chars */
    for (int i = 10; i < 16; i++) {
        *p++ = hex[(digest[i] >> 4) & 0xF];
        *p++ = hex[digest[i] & 0xF];
    }
    *p = '\0';

    return 0;
}

static int account_store_find_index(const AccountStore* store, const char* username)
{
    for (size_t i = 0; i < store->count; i++) {
        if (strcmp(store->accounts[i].username, username) == 0) {
            return (int)i;
        }
    }
    return -1;
}

int account_store_add(AccountStore* store, const char* username, Account* out_account)
{
    if (!store || !username) {
        return -1;
    }

    if (!account_validate_username(username)) {
        return -1;
    }

    int idx = account_store_find_index(store, username);
    bool is_new = (idx < 0);

    if (is_new) {
        if (store->count >= store->capacity) {
            return -1;  /* Store full */
        }
        idx = (int)store->count;
        store->count++;
    }

    Account* acc = &store->accounts[idx];
    strncpy(acc->username, username, ACCOUNT_USERNAME_MAX_LEN);
    acc->username[ACCOUNT_USERNAME_MAX_LEN] = '\0';

    if (account_compute_offline_uuid(username, acc->UUID16) != 0) {
        if (is_new) {
            store->count--;
        }
        return -1;
    }

    /* Set as active, deactivate others */
    for (size_t i = 0; i < store->count; i++) {
        store->accounts[i].is_active = (i == (size_t)idx);
    }
    acc->is_active = true;

    if (out_account) {
        *out_account = *acc;
    }

    return 0;
}

int account_store_remove(AccountStore* store, const char* username)
{
    if (!store || !username) {
        return -1;
    }

    int idx = account_store_find_index(store, username);
    if (idx < 0) {
        return -1;
    }

    bool was_active = store->accounts[idx].is_active;

    /* Shift remaining accounts down */
    for (size_t i = (size_t)idx + 1; i < store->count; i++) {
        store->accounts[i - 1] = store->accounts[i];
    }
    store->count--;

    /* If we removed the active account, activate the first one (if any) */
    if (was_active && store->count > 0) {
        store->accounts[0].is_active = true;
    }

    return 0;
}

int account_store_find(const AccountStore* store, const char* username, Account* out_account)
{
    if (!store || !username) {
        return -1;
    }

    int idx = account_store_find_index(store, username);
    if (idx < 0) {
        return -1;
    }

    if (out_account) {
        *out_account = store->accounts[idx];
    }
    return 0;
}

int account_store_get_active(const AccountStore* store, Account* out_account)
{
    if (!store) {
        return -1;
    }

    for (size_t i = 0; i < store->count; i++) {
        if (store->accounts[i].is_active) {
            if (out_account) {
                *out_account = store->accounts[i];
            }
            return 0;
        }
    }
    return -1;
}

int account_store_set_active(AccountStore* store, const char* username)
{
    if (!store || !username) {
        return -1;
    }

    int idx = account_store_find_index(store, username);
    if (idx < 0) {
        return -1;
    }

    for (size_t i = 0; i < store->count; i++) {
        store->accounts[i].is_active = (i == (size_t)idx);
    }

    return 0;
}

size_t account_store_count(const AccountStore* store)
{
    return store ? store->count : 0;
}

size_t account_store_capacity(const AccountStore* store)
{
    return store ? store->capacity : 0;
}

int account_store_iterate(const AccountStore* store, int (*callback)(const Account*, void*), void* user_data)
{
    if (!store || !callback) {
        return -1;
    }

    for (size_t i = 0; i < store->count; i++) {
        if (callback(&store->accounts[i], user_data) != 0) {
            return 1;  /* Callback requested stop */
        }
    }
    return 0;
}

/* ------------------------------------------------------------------------- */
/* Persistence Implementation                                                */
/* ------------------------------------------------------------------------- */

/* File format:
 *   uint32_t magic;        // 'CCAC' = 0x43434143
 *   uint32_t version;      // 1
 *   uint32_t count;        // number of accounts
 *   Account[count] accounts; // packed structs
 */

#define ACCOUNT_FILE_MAGIC 0x43434143  /* 'CCAC' */
#define ACCOUNT_FILE_VERSION 1

static bool write_u32(FILE* f, uint32_t val)
{
    uint8_t bytes[4] = {
        (uint8_t)(val & 0xFF),
        (uint8_t)((val >> 8) & 0xFF),
        (uint8_t)((val >> 16) & 0xFF),
        (uint8_t)((val >> 24) & 0xFF)
    };
    return fwrite(bytes, 1, 4, f) == 4;
}

static bool read_u32(FILE* f, uint32_t* out_val)
{
    uint8_t bytes[4];
    if (fread(bytes, 1, 4, f) != 4) {
        return false;
    }
    *out_val = (uint32_t)bytes[0] |
               ((uint32_t)bytes[1] << 8) |
               ((uint32_t)bytes[2] << 16) |
               ((uint32_t)bytes[3] << 24);
    return true;
}

int account_store_save(const AccountStore* store, const char* filepath)
{
    if (!store || !filepath) {
        return -1;
    }

    /* Create temp file path */
    char tmp_path[1024];
    snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", filepath);

    FILE* f = fopen(tmp_path, "wb");
    if (!f) {
        return -1;
    }

    int result = 0;

    /* Write header */
    if (!write_u32(f, ACCOUNT_FILE_MAGIC) ||
        !write_u32(f, ACCOUNT_FILE_VERSION) ||
        !write_u32(f, (uint32_t)store->count)) {
        result = -1;
        goto cleanup;
    }

    /* Write accounts */
    for (size_t i = 0; i < store->count; i++) {
        const Account* acc = &store->accounts[i];
        if (fwrite(acc->username, 1, ACCOUNT_USERNAME_BUF_SIZE, f) != ACCOUNT_USERNAME_BUF_SIZE ||
            fwrite(acc->UUID16, 1, ACCOUNT_UUID_BUF_SIZE, f) != ACCOUNT_UUID_BUF_SIZE) {
            result = -1;
            goto cleanup;
        }
        uint8_t active = acc->is_active ? 1 : 0;
        if (fwrite(&active, 1, 1, f) != 1) {
            result = -1;
            goto cleanup;
        }
        /* Padding for alignment (3 bytes) */
        uint8_t padding[3] = {0, 0, 0};
        fwrite(padding, 1, 3, f);
    }

    /* Flush and close */
    if (fflush(f) != 0) {
        result = -1;
    }

cleanup:
    fclose(f);

    if (result == 0) {
        /* Atomic rename */
#ifdef _WIN32
        /* On Windows, remove target first */
        remove(filepath);
#endif
        if (rename(tmp_path, filepath) != 0) {
            result = -1;
        }
    } else {
        /* Clean up temp file on failure */
        remove(tmp_path);
    }

    return result;
}

int account_store_load(AccountStore* store, const char* filepath)
{
    if (!store || !filepath) {
        return -1;
    }

    FILE* f = fopen(filepath, "rb");
    if (!f) {
        return -1;
    }

    int result = 0;

    /* Read header */
    uint32_t magic, version, count;
    if (!read_u32(f, &magic) ||
        !read_u32(f, &version) ||
        !read_u32(f, &count)) {
        result = -1;
        goto cleanup;
    }

    /* Validate magic and version */
    if (magic != ACCOUNT_FILE_MAGIC) {
        result = -1;  /* Invalid file format */
        goto cleanup;
    }
    if (version != ACCOUNT_FILE_VERSION) {
        result = -1;  /* Unsupported version */
        goto cleanup;
    }

    /* Check capacity */
    if (count > store->capacity) {
        result = -1;  /* Too many accounts for store capacity */
        goto cleanup;
    }

    /* Clear existing accounts */
    store->count = 0;

    /* Read accounts */
    for (uint32_t i = 0; i < count; i++) {
        Account* acc = &store->accounts[i];
        if (fread(acc->username, 1, ACCOUNT_USERNAME_BUF_SIZE, f) != ACCOUNT_USERNAME_BUF_SIZE ||
            fread(acc->UUID16, 1, ACCOUNT_UUID_BUF_SIZE, f) != ACCOUNT_UUID_BUF_SIZE) {
            result = -1;
            goto cleanup;
        }
        uint8_t active;
        if (fread(&active, 1, 1, f) != 1) {
            result = -1;
            goto cleanup;
        }
        acc->is_active = (active != 0);
        /* Skip padding */
        fseek(f, 3, SEEK_CUR);
        store->count++;
    }

    /* Validate that exactly one account is active (or none if empty) */
    size_t active_count = 0;
    for (size_t i = 0; i < store->count; i++) {
        if (store->accounts[i].is_active) {
            active_count++;
        }
    }
    if (store->count > 0 && active_count != 1) {
        /* Fix: activate first account if none or multiple active */
        for (size_t i = 0; i < store->count; i++) {
            store->accounts[i].is_active = (i == 0);
        }
    }

cleanup:
    fclose(f);
    return result;
}

bool account_store_save_exists(const char* filepath)
{
    if (!filepath) {
        return false;
    }
    FILE* f = fopen(filepath, "rb");
    if (!f) {
        return false;
    }

    /* Quick validation: check magic and version */
    uint32_t magic, version;
    bool valid = false;
    if (read_u32(f, &magic) && read_u32(f, &version)) {
        valid = (magic == ACCOUNT_FILE_MAGIC && version == ACCOUNT_FILE_VERSION);
    }
    fclose(f);
    return valid;
}

int account_store_save_delete(const char* filepath)
{
    if (!filepath) {
        return -1;
    }
    return remove(filepath) == 0 ? 0 : -1;
}
