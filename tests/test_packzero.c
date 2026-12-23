/**
 * @file test_packzero.c
 * @brief Unit, boundary, malformed-input, deep-nesting and deterministic fuzz tests for packzero.
 */
#include "packzero.h"
#include <stdio.h>
#include <string.h>

static packzero_u8 buf[70000];
static packzero_u8 big[70000];
static packzero_u8 deep[50010];
static int total_checks = 0;
static int failures = 0;

static void check(condition, name)
int condition;
const char *name;
{
    total_checks++;
    if (!condition) {
        failures++;
        if (failures <= 40) {
            printf("FAIL: %s\n", name);
        }
    }
}

static void expect_bytes(data, length, expected, expected_length, name)
const packzero_u8 *data;
packzero_size_t length;
const packzero_u8 *expected;
packzero_size_t expected_length;
const char *name;
{
    int ok;
    ok = (length == expected_length) && (memcmp(data, expected, expected_length) == 0);
    if (!ok && failures <= 40) {
        packzero_size_t i;
        printf("FAIL: %s (got %u bytes, expected %u bytes)", name, (unsigned)length, (unsigned)expected_length);
        printf(" got=");
        for (i = 0; i < length && i < 24; i++) {
            printf("%02x", (unsigned)data[i]);
        }
        printf(" expected=");
        for (i = 0; i < expected_length && i < 24; i++) {
            printf("%02x", (unsigned)expected[i]);
        }
        printf("\n");
    }
    check(ok, name);
}

static packzero_u32 rng_state = 0x12345678UL;

static packzero_u32 rng_next()
{
    packzero_u32 x;
    x = rng_state;
    x ^= (x << 13);
    x ^= (x >> 17);
    x ^= (x << 5);
    rng_state = x;
    return x;
}

static void test_scalars()
{
    packzero_writer w;
    packzero_reader r;
    static const packzero_u8 e_u0[] = {0x00};
    static const packzero_u8 e_u127[] = {0x7F};
    static const packzero_u8 e_u128[] = {0xCC, 0x80};
    static const packzero_u8 e_u255[] = {0xCC, 0xFF};
    static const packzero_u8 e_u256[] = {0xCD, 0x01, 0x00};
    static const packzero_u8 e_u65535[] = {0xCD, 0xFF, 0xFF};
    static const packzero_u8 e_u65536[] = {0xCE, 0x00, 0x01, 0x00, 0x00};
    static const packzero_u8 e_u32max[] = {0xCE, 0xFF, 0xFF, 0xFF, 0xFF};
    static const packzero_u8 e_n1[] = {0xFF};
    static const packzero_u8 e_n32[] = {0xE0};
    static const packzero_u8 e_n33[] = {0xD0, 0xDF};
    static const packzero_u8 e_n128[] = {0xD0, 0x80};
    static const packzero_u8 e_n129[] = {0xD1, 0xFF, 0x7F};
    static const packzero_u8 e_n32768[] = {0xD1, 0x80, 0x00};
    static const packzero_u8 e_n32769[] = {0xD2, 0xFF, 0xFF, 0x7F, 0xFF};
    static const packzero_u8 e_i32max[] = {0xCE, 0x7F, 0xFF, 0xFF, 0xFF};
    static const packzero_u8 e_i32min[] = {0xD2, 0x80, 0x00, 0x00, 0x00};
    packzero_u32 u;
    packzero_i32 s;
    int b;

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_nil(&w);
    packzero_write_bool(&w, 0);
    packzero_write_bool(&w, 7);
    {
        static const packzero_u8 e[] = {0xC0, 0xC2, 0xC3};
        expect_bytes(buf, packzero_writer_size(&w), e, sizeof(e), "nil/bool encoding");
    }

    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_uint(&w, 0); expect_bytes(buf, packzero_writer_size(&w), e_u0, sizeof(e_u0), "uint 0");
    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_uint(&w, 127); expect_bytes(buf, packzero_writer_size(&w), e_u127, sizeof(e_u127), "uint 127");
    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_uint(&w, 128); expect_bytes(buf, packzero_writer_size(&w), e_u128, sizeof(e_u128), "uint 128");
    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_uint(&w, 255); expect_bytes(buf, packzero_writer_size(&w), e_u255, sizeof(e_u255), "uint 255");
    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_uint(&w, 256); expect_bytes(buf, packzero_writer_size(&w), e_u256, sizeof(e_u256), "uint 256");
    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_uint(&w, 65535); expect_bytes(buf, packzero_writer_size(&w), e_u65535, sizeof(e_u65535), "uint 65535");
    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_uint(&w, 65536); expect_bytes(buf, packzero_writer_size(&w), e_u65536, sizeof(e_u65536), "uint 65536");
    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_uint(&w, 0xFFFFFFFFUL); expect_bytes(buf, packzero_writer_size(&w), e_u32max, sizeof(e_u32max), "uint max");

    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_int(&w, -1); expect_bytes(buf, packzero_writer_size(&w), e_n1, sizeof(e_n1), "int -1");
    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_int(&w, -32); expect_bytes(buf, packzero_writer_size(&w), e_n32, sizeof(e_n32), "int -32");
    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_int(&w, -33); expect_bytes(buf, packzero_writer_size(&w), e_n33, sizeof(e_n33), "int -33");
    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_int(&w, -128); expect_bytes(buf, packzero_writer_size(&w), e_n128, sizeof(e_n128), "int -128");
    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_int(&w, -129); expect_bytes(buf, packzero_writer_size(&w), e_n129, sizeof(e_n129), "int -129");
    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_int(&w, -32768); expect_bytes(buf, packzero_writer_size(&w), e_n32768, sizeof(e_n32768), "int -32768");
    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_int(&w, -32769); expect_bytes(buf, packzero_writer_size(&w), e_n32769, sizeof(e_n32769), "int -32769");
    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_int(&w, 2147483647L); expect_bytes(buf, packzero_writer_size(&w), e_i32max, sizeof(e_i32max), "int i32max");
    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_int(&w, (packzero_i32)(-2147483647L - 1L)); expect_bytes(buf, packzero_writer_size(&w), e_i32min, sizeof(e_i32min), "int i32min");

    {
        static const packzero_u32 uv[] = {0UL, 127UL, 128UL, 255UL, 256UL, 65535UL, 65536UL, 0xFFFFFFFFUL};
        packzero_size_t i;
        for (i = 0; i < sizeof(uv) / sizeof(uv[0]); i++) {
            packzero_writer_init(&w, buf, sizeof(buf));
            packzero_write_uint(&w, uv[i]);
            packzero_reader_init(&r, buf, packzero_writer_size(&w));
            u = 0;
            check(packzero_read_uint(&r, &u) == PACKZERO_OK && u == uv[i] && packzero_reader_remaining(&r) == 0, "uint roundtrip");
        }
    }
    {
        static const packzero_i32 sv[] = {0L, 127L, 128L, 2147483647L, -1L, -32L, -33L, -128L, -129L, -32768L, -32769L, -2147483647L - 1L};
        packzero_size_t i;
        for (i = 0; i < sizeof(sv) / sizeof(sv[0]); i++) {
            packzero_writer_init(&w, buf, sizeof(buf));
            packzero_write_int(&w, sv[i]);
            packzero_reader_init(&r, buf, packzero_writer_size(&w));
            s = 0;
            check(packzero_read_int(&r, &s) == PACKZERO_OK && s == sv[i] && packzero_reader_remaining(&r) == 0, "int roundtrip");
        }
    }

    {
        static const packzero_u8 noncanonical[] = {0xCF, 0, 0, 0, 0, 0, 0, 0, 42, 0xD3, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFE};
        packzero_reader_init(&r, noncanonical, sizeof(noncanonical));
        check(packzero_read_uint(&r, &u) == PACKZERO_OK && u == 42, "noncanonical positive int64 as uint");
        check(packzero_read_int(&r, &s) == PACKZERO_OK && s == -2, "noncanonical negative int64 as int");
    }
    {
        static const packzero_u8 bad[] = {0xC0, 0xC3, 0xC1, 0xCB};
        packzero_reader_init(&r, bad, sizeof(bad));
        check(packzero_read_uint(&r, &u) == PACKZERO_ERR_TYPE, "uint rejects nil");
        check(packzero_read_bool(&r, &b) == PACKZERO_ERR_TYPE, "bool rejects nil");
        check(packzero_read_bool(&r, &b) == PACKZERO_ERR_TYPE, "reader sticky error");
    }
    {
        static const packzero_u8 x[] = {0xC0, 0xC2, 0xC3};
        packzero_reader_init(&r, x, sizeof(x));
        check(packzero_read_nil(&r) == PACKZERO_OK, "read nil");
        check(packzero_read_bool(&r, &b) == PACKZERO_OK && b == 0, "read false");
        check(packzero_read_bool(&r, &b) == PACKZERO_OK && b == 1, "read true");
        check(packzero_reader_remaining(&r) == 0, "nil/bool consumed");
    }
}

#if PACKZERO_ENABLE_INT64
static void test_int64()
{
    packzero_writer w;
    packzero_reader r;
    packzero_u32 hi;
    packzero_u32 lo;
    packzero_i32 shi;
    static const packzero_u8 e_u64max[] = {0xCF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    static const packzero_u8 e_i64neg[] = {0xD3, 0xFF, 0xFF, 0xFF, 0xFF, 0x7F, 0xFF, 0xFF, 0xFF};
    static const packzero_u8 e_i64min[] = {0xD3, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    static const packzero_u8 e_minus2[] = {0xFE};
    static const packzero_u8 e_pos2g[] = {0xCE, 0x80, 0x00, 0x00, 0x00};
    static const packzero_u8 e_i64one[] = {0xCF, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00};

    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_u64(&w, 0xFFFFFFFFUL, 0xFFFFFFFFUL); expect_bytes(buf, packzero_writer_size(&w), e_u64max, sizeof(e_u64max), "u64 max");
    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_i64(&w, (packzero_i32)-1, 0x7FFFFFFFUL); expect_bytes(buf, packzero_writer_size(&w), e_i64neg, sizeof(e_i64neg), "i64 -2147483649");
    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_i64(&w, (packzero_i32)0x80000000UL, 0UL); expect_bytes(buf, packzero_writer_size(&w), e_i64min, sizeof(e_i64min), "i64 min");
    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_i64(&w, (packzero_i32)-1, 0xFFFFFFFEUL); expect_bytes(buf, packzero_writer_size(&w), e_minus2, sizeof(e_minus2), "i64 -2 minimal");
    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_i64(&w, 0, 0x80000000UL); expect_bytes(buf, packzero_writer_size(&w), e_pos2g, sizeof(e_pos2g), "i64 2^31 minimal");
    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_i64(&w, 1, 0UL); expect_bytes(buf, packzero_writer_size(&w), e_i64one, sizeof(e_i64one), "i64 2^32");

    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_u64(&w, 0x12345678UL, 0x9ABCDEF0UL);
    packzero_reader_init(&r, buf, packzero_writer_size(&w));
    check(packzero_read_u64(&r, &hi, &lo) == PACKZERO_OK && hi == 0x12345678UL && lo == 0x9ABCDEF0UL, "u64 roundtrip");

    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_i64(&w, (packzero_i32)0x80000000UL, 0UL);
    packzero_reader_init(&r, buf, packzero_writer_size(&w));
    check(packzero_read_i64(&r, &shi, &lo) == PACKZERO_OK && shi == (packzero_i32)0x80000000UL && lo == 0, "i64 min roundtrip");

    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_i64(&w, (packzero_i32)-1, 0xFFFFFFFFUL);
    packzero_reader_init(&r, buf, packzero_writer_size(&w));
    check(packzero_read_u64(&r, &hi, &lo) == PACKZERO_ERR_RANGE, "u64 rejects negative");
    packzero_reader_init(&r, buf, packzero_writer_size(&w));
    check(packzero_read_i64(&r, &shi, &lo) == PACKZERO_OK && shi == -1 && lo == 0xFFFFFFFFUL, "i64 -1");

    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_u64(&w, 1, 0);
    packzero_reader_init(&r, buf, packzero_writer_size(&w));
    check(packzero_read_uint(&r, &hi) == PACKZERO_ERR_RANGE, "uint rejects 2^32");
    packzero_reader_init(&r, buf, packzero_writer_size(&w));
    check(packzero_read_int(&r, &shi) == PACKZERO_ERR_RANGE, "int rejects 2^32");
}
#endif

#if PACKZERO_ENABLE_FLOAT
static void test_floats()
{
    packzero_writer w;
    packzero_reader r;
    float f;
    double d;
    static const packzero_u8 e_f15[] = {0xCA, 0x3F, 0xC0, 0x00, 0x00};
    static const packzero_u8 e_d15[] = {0xCB, 0x3F, 0xF8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_float(&w, 1.5);
    expect_bytes(buf, packzero_writer_size(&w), e_f15, sizeof(e_f15), "float 1.5");
    packzero_reader_init(&r, buf, packzero_writer_size(&w));
    f = 0.0f;
    check(packzero_read_float(&r, &f) == PACKZERO_OK && f == 1.5f, "float roundtrip");
#if PACKZERO_ENABLE_FLOAT64
    packzero_reader_init(&r, buf, packzero_writer_size(&w));
    check(packzero_read_double(&r, &d) == PACKZERO_OK && d == 1.5, "double accepts float32");

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_double(&w, 1.5);
    expect_bytes(buf, packzero_writer_size(&w), e_d15, sizeof(e_d15), "double 1.5");
    packzero_reader_init(&r, buf, packzero_writer_size(&w));
    d = 0.0;
    check(packzero_read_double(&r, &d) == PACKZERO_OK && d == 1.5, "double roundtrip");
    packzero_reader_init(&r, buf, packzero_writer_size(&w));
    check(packzero_read_float(&r, &f) == PACKZERO_ERR_TYPE, "float rejects double");
#endif
    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_float(&w, (double)(-0.0f));
    packzero_reader_init(&r, buf, packzero_writer_size(&w));
    check(packzero_read_float(&r, &f) == PACKZERO_OK && f == 0.0f, "float negative zero value");
}
#endif

static void test_strings()
{
    packzero_writer w;
    packzero_reader r;
    const packzero_u8 *data;
    packzero_size_t length;
    packzero_size_t i;
    static const packzero_u8 e_empty[] = {0xA0};
    static const packzero_u8 e_hello[] = {0xA5, 'h', 'e', 'l', 'l', 'o'};
    packzero_u8 expected_header[5];

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_cstr(&w, "hello");
    expect_bytes(buf, packzero_writer_size(&w), e_hello, sizeof(e_hello), "cstr hello");

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_str(&w, (const void *)0, 0);
    expect_bytes(buf, packzero_writer_size(&w), e_empty, sizeof(e_empty), "empty str");

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_cstr(&w, "");
    expect_bytes(buf, packzero_writer_size(&w), e_empty, sizeof(e_empty), "empty cstr");

    for (i = 0; i < sizeof(big); i++) {
        big[i] = (packzero_u8)((i * 31U + 7U) & 0xFFU);
    }

    {
        static const packzero_size_t lengths[] = {31, 32, 255, 256, 65535, 65536};
        packzero_size_t k;
        for (k = 0; k < sizeof(lengths) / sizeof(lengths[0]); k++) {
            packzero_size_t n;
            packzero_size_t header;
            n = lengths[k];
            packzero_writer_init(&w, buf, sizeof(buf));
            packzero_write_str(&w, big, n);
            header = (n <= 31) ? 1 : ((n <= 255) ? 2 : ((n <= 65535) ? 3 : 5));
            expected_header[0] = (n <= 31) ? (packzero_u8)(0xA0U | (packzero_u8)n) : ((n <= 255) ? 0xD9U : ((n <= 65535) ? 0xDAU : 0xDBU));
            if (n > 31 && n <= 255) expected_header[1] = (packzero_u8)n;
            if (n > 255 && n <= 65535) { expected_header[1] = (packzero_u8)(n >> 8); expected_header[2] = (packzero_u8)n; }
            if (n > 65535) { expected_header[1] = (packzero_u8)(n >> 24); expected_header[2] = (packzero_u8)(n >> 16); expected_header[3] = (packzero_u8)(n >> 8); expected_header[4] = (packzero_u8)n; }
            check(packzero_writer_size(&w) == header + n, "str size");
            check(memcmp(buf, expected_header, header) == 0, "str header");
            check(memcmp(buf + header, big, n) == 0, "str payload");
            packzero_reader_init(&r, buf, packzero_writer_size(&w));
            data = (const packzero_u8 *)0;
            length = 0;
            check(packzero_read_str(&r, &data, &length) == PACKZERO_OK, "str decode status");
            check(length == n, "str decode length");
            check(data == buf + header, "str zero copy pointer");
            check(memcmp(data, big, n) == 0, "str decode payload");
            check(packzero_reader_remaining(&r) == 0, "str consumed");
        }
    }

    {
        static const packzero_size_t lengths[] = {0, 1, 255, 256, 65535, 65536};
        packzero_size_t k;
        for (k = 0; k < sizeof(lengths) / sizeof(lengths[0]); k++) {
            packzero_size_t n;
            packzero_size_t header;
            n = lengths[k];
            packzero_writer_init(&w, buf, sizeof(buf));
            packzero_write_bin(&w, (n == 0) ? (const void *)0 : (const void *)big, n);
            header = (n <= 255) ? 2 : ((n <= 65535) ? 3 : 5);
            check(packzero_writer_size(&w) == header + n, "bin size");
            packzero_reader_init(&r, buf, packzero_writer_size(&w));
            data = (const packzero_u8 *)0;
            length = 0;
            check(packzero_read_bin(&r, &data, &length) == PACKZERO_OK && length == n, "bin decode");
            check(data == buf + header, "bin zero copy pointer");
            check(n == 0 || memcmp(data, big, n) == 0, "bin decode payload");
        }
    }

    packzero_reader_init(&r, e_hello, sizeof(e_hello));
    check(packzero_read_bin(&r, &data, &length) == PACKZERO_ERR_TYPE, "bin rejects str");
    packzero_reader_init(&r, e_hello, 3);
    check(packzero_read_str(&r, &data, &length) == PACKZERO_ERR_TRUNCATED, "str truncated");

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_str(&w, (const void *)0, 1);
    check(packzero_writer_error(&w) == PACKZERO_ERR_ARG, "str null payload");
    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_str(&w, (const void *)0, 0);
    check(packzero_writer_error(&w) == PACKZERO_OK, "str null empty payload");
}

static void test_containers()
{
    packzero_writer w;
    packzero_reader r;
    packzero_size_t count;
    static const packzero_size_t counts[] = {0, 1, 15, 16, 65535, 65536};
    packzero_size_t i;

    for (i = 0; i < sizeof(counts) / sizeof(counts[0]); i++) {
        count = counts[i];
        packzero_writer_init(&w, buf, sizeof(buf));
        packzero_write_array_header(&w, count);
        check(packzero_writer_size(&w) == (packzero_size_t)((count <= 15) ? 1 : ((count <= 65535) ? 3 : 5)), "array header size");
        packzero_reader_init(&r, buf, packzero_writer_size(&w));
        {
            packzero_size_t got;
            got = 999;
            check(packzero_read_array_header(&r, &got) == PACKZERO_OK && got == count, "array header roundtrip");
        }
        packzero_writer_init(&w, buf, sizeof(buf));
        packzero_write_map_header(&w, count);
        check(packzero_writer_size(&w) == (packzero_size_t)((count <= 15) ? 1 : ((count <= 65535) ? 3 : 5)), "map header size");
        packzero_reader_init(&r, buf, packzero_writer_size(&w));
        {
            packzero_size_t got;
            got = 999;
            check(packzero_read_map_header(&r, &got) == PACKZERO_OK && got == count, "map header roundtrip");
        }
    }
    {
        static const packzero_u8 e[] = {0x92, 0x01, 0xA1, 'x'};
        packzero_reader_init(&r, e, sizeof(e));
        check(packzero_read_map_header(&r, &count) == PACKZERO_ERR_TYPE, "map rejects array");
        packzero_reader_init(&r, e, sizeof(e));
        check(packzero_read_array_header(&r, &count) == PACKZERO_OK && count == 2, "array header");
        check(packzero_peek_type(&r) == PACKZERO_TYPE_UINT, "peek uint");
        {
            packzero_u32 u;
            check(packzero_read_uint(&r, &u) == PACKZERO_OK && u == 1, "array item 1");
        }
        check(packzero_peek_type(&r) == PACKZERO_TYPE_STR, "peek str");
    }
}

#if PACKZERO_ENABLE_EXT
static void test_ext()
{
    packzero_writer w;
    packzero_reader r;
    const packzero_u8 *data;
    packzero_i8 type;
    packzero_size_t length;
    packzero_size_t i;
    static const packzero_u8 e1[] = {0xD4, 0xFB, 0xAA};
    static const packzero_u8 e2[] = {0xD5, 0x05, 0xAA, 0xBB};
    static const packzero_u8 e4[] = {0xD6, 0x05, 0xAA, 0xBB, 0xCC, 0xDD};
    static const packzero_u8 e8[] = {0xD7, 0x05, 1, 2, 3, 4, 5, 6, 7, 8};
    static const packzero_u8 e16[] = {0xD8, 0x05, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    static const packzero_u8 e3[] = {0xC7, 0x03, 0x05, 0xAA, 0xBB, 0xCC};
    static const packzero_u8 e0[] = {0xC7, 0x00, 0x05};
    static const packzero_u8 e256[] = {0xC8, 0x01, 0x00, 0x05};

    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_ext(&w, -5, "\xAA", 1); expect_bytes(buf, packzero_writer_size(&w), e1, sizeof(e1), "fixext1 type -5");
    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_ext(&w, 5, "\xAA\xBB", 2); expect_bytes(buf, packzero_writer_size(&w), e2, sizeof(e2), "fixext2");
    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_ext(&w, 5, "\xAA\xBB\xCC\xDD", 4); expect_bytes(buf, packzero_writer_size(&w), e4, sizeof(e4), "fixext4");
    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_ext(&w, 5, "\x01\x02\x03\x04\x05\x06\x07\x08", 8); expect_bytes(buf, packzero_writer_size(&w), e8, sizeof(e8), "fixext8");
    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_ext(&w, 5, "\x01\x02\x03\x04\x05\x06\x07\x08\x09\x0A\x0B\x0C\x0D\x0E\x0F\x10", 16); expect_bytes(buf, packzero_writer_size(&w), e16, sizeof(e16), "fixext16");
    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_ext(&w, 5, "\xAA\xBB\xCC", 3); expect_bytes(buf, packzero_writer_size(&w), e3, sizeof(e3), "ext8 len3");
    packzero_writer_init(&w, buf, sizeof(buf)); packzero_write_ext(&w, 5, (const void *)0, 0); expect_bytes(buf, packzero_writer_size(&w), e0, sizeof(e0), "ext8 len0");

    for (i = 0; i < sizeof(big); i++) big[i] = (packzero_u8)(i * 13U + 5U);
    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_ext(&w, 5, big, 256);
    expect_bytes(buf, 4, e256, sizeof(e256), "ext16 header");
    check(packzero_writer_size(&w) == 260, "ext16 total size");
    packzero_reader_init(&r, buf, packzero_writer_size(&w));
    data = 0; length = 0; type = 0;
    check(packzero_read_ext(&r, &type, &data, &length) == PACKZERO_OK, "ext16 read");
    check(type == 5 && length == 256 && data == buf + 4 && memcmp(data, big, 256) == 0, "ext16 zero copy payload");

    packzero_reader_init(&r, e1, sizeof(e1));
    check(packzero_read_ext(&r, &type, &data, &length) == PACKZERO_OK && type == -5 && length == 1 && data[0] == 0xAA, "ext type signed roundtrip");

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_ext(&w, 5, big, 65536);
    check(packzero_writer_error(&w) == PACKZERO_OK && packzero_writer_size(&w) == 65536 + 6, "ext32 total size");
    check(buf[0] == 0xC9 && buf[1] == 0 && buf[2] == 1 && buf[3] == 0 && buf[4] == 0 && buf[5] == 5, "ext32 header");
    packzero_reader_init(&r, buf, packzero_writer_size(&w));
    check(packzero_read_ext(&r, &type, &data, &length) == PACKZERO_OK && type == 5 && length == 65536, "ext32 read");
}
#endif

#if PACKZERO_ENABLE_TIMESTAMP
static void test_timestamp()
{
    packzero_writer w;
    packzero_reader r;
    packzero_i32 sh;
    packzero_u32 sl;
    packzero_u32 ns;
    static const packzero_u8 e32[] = {0xD6, 0xFF, 0x00, 0x00, 0x00, 0x01};
    static const packzero_u8 e64[] = {0xD7, 0xFF, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x00};
    static const packzero_u8 e96[] = {0xC7, 0x0C, 0xFF, 0x00, 0x00, 0x01, 0xF4, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_timestamp(&w, 0, 1UL, 0UL);
    expect_bytes(buf, packzero_writer_size(&w), e32, sizeof(e32), "timestamp 32-bit");
    packzero_reader_init(&r, buf, packzero_writer_size(&w));
    check(packzero_read_timestamp(&r, &sh, &sl, &ns) == PACKZERO_OK && sh == 0 && sl == 1 && ns == 0, "timestamp 32-bit read");

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_timestamp(&w, 0, 0UL, 1UL);
    expect_bytes(buf, packzero_writer_size(&w), e64, sizeof(e64), "timestamp 64-bit");
    packzero_reader_init(&r, buf, packzero_writer_size(&w));
    check(packzero_read_timestamp(&r, &sh, &sl, &ns) == PACKZERO_OK && sh == 0 && sl == 0 && ns == 1, "timestamp 64-bit read");

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_timestamp(&w, -1, 0xFFFFFFFFUL, 500UL);
    expect_bytes(buf, packzero_writer_size(&w), e96, sizeof(e96), "timestamp 96-bit");
    packzero_reader_init(&r, buf, packzero_writer_size(&w));
    check(packzero_read_timestamp(&r, &sh, &sl, &ns) == PACKZERO_OK && sh == -1 && sl == 0xFFFFFFFFUL && ns == 500, "timestamp 96-bit read");

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_timestamp(&w, 3, 0xFFFFFFFFUL, 999999999UL);
    check(packzero_writer_size(&w) == 10 && buf[0] == 0xD7 && buf[1] == 0xFF, "timestamp 34-bit boundary uses 64-bit");
    packzero_reader_init(&r, buf, packzero_writer_size(&w));
    check(packzero_read_timestamp(&r, &sh, &sl, &ns) == PACKZERO_OK && sh == 3 && sl == 0xFFFFFFFFUL && ns == 999999999UL, "timestamp 34-bit boundary read");

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_timestamp(&w, 4, 0UL, 0UL);
    check(packzero_writer_size(&w) == 15 && buf[0] == 0xC7 && buf[1] == 12, "timestamp beyond 34-bit uses 96-bit");

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_timestamp(&w, 0, 0, 1000000000UL);
    check(packzero_writer_error(&w) == PACKZERO_ERR_RANGE && packzero_writer_size(&w) == 0, "timestamp invalid nsec");

    {
        static const packzero_u8 wrong_type[] = {0xD6, 0x05, 0, 0, 0, 1};
        static const packzero_u8 wrong_len[] = {0xD4, 0xFF, 0x00};
        static const packzero_u8 bad_ns[] = {0xC7, 0x0C, 0xFF, 0x3B, 0x9A, 0xCA, 0x00, 0, 0, 0, 0, 0, 0, 0, 0};
        packzero_reader_init(&r, wrong_type, sizeof(wrong_type));
        check(packzero_read_timestamp(&r, &sh, &sl, &ns) == PACKZERO_ERR_TYPE, "timestamp rejects other ext type");
        packzero_reader_init(&r, wrong_len, sizeof(wrong_len));
        check(packzero_read_timestamp(&r, &sh, &sl, &ns) == PACKZERO_ERR_FORMAT, "timestamp rejects bad length");
        packzero_reader_init(&r, bad_ns, sizeof(bad_ns));
        check(packzero_read_timestamp(&r, &sh, &sl, &ns) == PACKZERO_ERR_RANGE, "timestamp rejects unnormalized nsec");
    }
}
#endif

static void test_skip_and_validate()
{
    packzero_writer w;
    packzero_reader r;
    static const packzero_u8 simple[] = {0xC0};
    static const packzero_u8 trailing[] = {0xC0, 0xC0};
    static const packzero_u8 reserved[] = {0xC1};
    static const packzero_u8 empty[] = {0x90};
    static const packzero_u8 empty_map[] = {0x80};
    static const packzero_u8 overflow_arr[] = {0xDD, 0xFF, 0xFF, 0xFF, 0xFF, 0xDD, 0xFF, 0xFF, 0xFF, 0xFF};
    static const packzero_u8 overflow_map[] = {0xDF, 0xFF, 0xFF, 0xFF, 0xFF};
    packzero_size_t i;

    check(packzero_validate(simple, sizeof(simple)) == PACKZERO_OK, "validate nil");
    check(packzero_validate(empty, sizeof(empty)) == PACKZERO_OK, "validate empty array");
    check(packzero_validate(empty_map, sizeof(empty_map)) == PACKZERO_OK, "validate empty map");
    check(packzero_validate(trailing, sizeof(trailing)) == PACKZERO_ERR_FORMAT, "validate rejects trailing value");
    check(packzero_validate(reserved, sizeof(reserved)) == PACKZERO_ERR_FORMAT, "validate rejects reserved tag");
    check(packzero_validate(overflow_arr, sizeof(overflow_arr)) == PACKZERO_ERR_OVERFLOW, "validate detects array count overflow");
    check(packzero_validate(overflow_map, sizeof(overflow_map)) == PACKZERO_ERR_OVERFLOW, "validate detects map count overflow");
    check(packzero_validate((const void *)0, 0) == PACKZERO_ERR_TRUNCATED, "validate empty buffer");
    check(packzero_validate((const void *)0, 1) == PACKZERO_ERR_ARG, "validate null buffer");

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_map_header(&w, 3);
    packzero_write_cstr(&w, "a");
    packzero_write_array_header(&w, 3);
    packzero_write_uint(&w, 1);
    packzero_write_int(&w, -2);
    packzero_write_cstr(&w, "xyz");
    packzero_write_cstr(&w, "b");
    packzero_write_bin(&w, "raw-data", 8);
    packzero_write_cstr(&w, "c");
    packzero_write_timestamp(&w, 1700000000L, 0x12345678UL, 42UL);
    check(packzero_writer_error(&w) == PACKZERO_OK, "complex message write");
    check(packzero_validate(buf, packzero_writer_size(&w)) == PACKZERO_OK, "complex message validate");

    for (i = 0; i < packzero_writer_size(&w); i++) {
        if (packzero_validate(buf, i) == PACKZERO_OK) {
            check(0, "truncated prefix should fail validation");
            break;
        }
    }
    check(packzero_validate(buf, packzero_writer_size(&w)) == PACKZERO_OK, "full prefix validates");

    packzero_reader_init(&r, buf, packzero_writer_size(&w));
    check(packzero_skip(&r) == PACKZERO_OK && packzero_reader_remaining(&r) == 0, "skip complex whole value");

    {
        packzero_writer_init(&w, buf, sizeof(buf));
        packzero_write_uint(&w, 1);
        packzero_write_cstr(&w, "stream");
        packzero_write_array_header(&w, 2);
        packzero_write_nil(&w);
        packzero_write_bool(&w, 1);
        packzero_reader_init(&r, buf, packzero_writer_size(&w));
        check(packzero_skip(&r) == PACKZERO_OK, "skip stream item 1");
        check(packzero_skip(&r) == PACKZERO_OK, "skip stream item 2");
        check(packzero_skip(&r) == PACKZERO_OK && packzero_reader_remaining(&r) == 0, "skip stream item 3");
        check(packzero_validate(buf, packzero_writer_size(&w)) == PACKZERO_ERR_FORMAT, "validate must require exactly one value");
    }

    for (i = 0; i < 20000; i++) {
        deep[i] = 0x91;
    }
    deep[20000] = 0xC0;
    check(packzero_validate(deep, 20001) == PACKZERO_OK, "deep 20000 nested arrays");
    packzero_reader_init(&r, deep, 20001);
    check(packzero_skip(&r) == PACKZERO_OK && packzero_reader_remaining(&r) == 0, "skip deep 20000 arrays");

    {
        packzero_size_t p;
        p = 0;
        for (i = 0; i < 20000; i++) {
            deep[p++] = 0x81;
            deep[p++] = 0x00;
        }
        deep[p++] = 0xC0;
        check(packzero_validate(deep, p) == PACKZERO_OK, "deep 20000 nested maps");
        packzero_reader_init(&r, deep, p);
        check(packzero_skip(&r) == PACKZERO_OK && packzero_reader_remaining(&r) == 0, "skip deep 20000 maps");
    }
}

static void test_limits_and_args()
{
    packzero_writer w;
    packzero_reader r;
    packzero_u32 u;
    packzero_size_t n;
    const packzero_u8 *data;
    packzero_size_t length;
#if PACKZERO_ENABLE_EXT
    packzero_i8 ext_type;
#endif

    packzero_writer_init(&w, buf, 1);
    packzero_write_uint(&w, 128);
    check(packzero_writer_error(&w) == PACKZERO_ERR_NO_SPACE && packzero_writer_size(&w) == 0, "writer no-space before consume");
    packzero_write_uint(&w, 1);
    check(packzero_writer_error(&w) == PACKZERO_ERR_NO_SPACE && packzero_writer_size(&w) == 0, "writer error is sticky");

    packzero_writer_init(&w, buf, 5);
    packzero_write_uint(&w, 0xFFFFFFFFUL);
    check(packzero_writer_error(&w) == PACKZERO_OK && packzero_writer_size(&w) == 5, "writer exact fit");

    packzero_writer_init(&w, (void *)0, 5);
    check(packzero_writer_error(&w) == PACKZERO_ERR_ARG, "writer null buffer with capacity");
    packzero_writer_init(&w, (void *)0, 0);
    check(packzero_writer_error(&w) == PACKZERO_OK, "writer null zero capacity");
    packzero_write_nil(&w);
    check(packzero_writer_error(&w) == PACKZERO_ERR_NO_SPACE, "writer zero capacity no-space");

    packzero_reader_init(&r, (const void *)0, 5);
    check(packzero_reader_error(&r) == PACKZERO_ERR_ARG, "reader null buffer with length");
    packzero_reader_init(&r, (const void *)0, 0);
    check(packzero_reader_error(&r) == PACKZERO_OK && packzero_reader_remaining(&r) == 0, "reader null zero length");
    check(packzero_read_uint(&r, &u) == PACKZERO_ERR_TRUNCATED, "reader empty truncated");

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_uint(&w, 7);
    packzero_reader_init(&r, buf, packzero_writer_size(&w));
    check(packzero_read_uint(&r, (packzero_u32 *)0) == PACKZERO_ERR_ARG, "read_uint null output");
    packzero_reader_init(&r, buf, packzero_writer_size(&w));
    check(packzero_read_bool(&r, (int *)0) == PACKZERO_ERR_ARG, "read_bool null output");
    packzero_reader_init(&r, buf, packzero_writer_size(&w));
    check(packzero_read_str(&r, (const packzero_u8 **)0, &length) == PACKZERO_ERR_ARG, "read_str null output");
    packzero_reader_init(&r, buf, packzero_writer_size(&w));
    check(packzero_read_array_header(&r, (packzero_size_t *)0) == PACKZERO_ERR_ARG, "read_array_header null output");
    check(packzero_reader_remaining(&r) == 1, "error argument does not consume");

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_cstr(&w, (const char *)0);
    check(packzero_writer_error(&w) == PACKZERO_ERR_ARG, "write_cstr null");

    {
        static const packzero_u8 bad_str32[] = {0xDB, 0xFF, 0xFF, 0xFF, 0xFF, 'x'};
        static const packzero_u8 bad_bin16[] = {0xC5, 0x01, 0x00, 'x'};
        static const packzero_u8 bad_array16[] = {0xDC, 0x00};
        static const packzero_u8 bad_ext[] = {0xC8, 0x00, 0x10, 0x05, 'x'};
        static const packzero_u8 bad_fixext[] = {0xD8, 0x05, 1, 2, 3};
        static const packzero_u8 bad_float[] = {0xCA, 0, 0, 0};
        packzero_reader_init(&r, bad_str32, sizeof(bad_str32));
        check(packzero_read_str(&r, &data, &length) == PACKZERO_ERR_TRUNCATED, "str32 truncated");
        packzero_reader_init(&r, bad_bin16, sizeof(bad_bin16));
        check(packzero_read_bin(&r, &data, &length) == PACKZERO_ERR_TRUNCATED, "bin16 truncated");
        packzero_reader_init(&r, bad_array16, sizeof(bad_array16));
        check(packzero_read_array_header(&r, &n) == PACKZERO_ERR_TRUNCATED, "array16 header truncated");
#if PACKZERO_ENABLE_EXT
        packzero_reader_init(&r, bad_ext, sizeof(bad_ext));
        check(packzero_read_ext(&r, &ext_type, &data, &length) == PACKZERO_ERR_TRUNCATED, "ext16 payload truncated");
        packzero_reader_init(&r, bad_fixext, sizeof(bad_fixext));
        check(packzero_read_ext(&r, &ext_type, &data, &length) == PACKZERO_ERR_TRUNCATED, "fixext16 payload truncated");
#endif
        packzero_reader_init(&r, bad_float, sizeof(bad_float));
        {
            float f;
            check(packzero_read_float(&r, &f) == PACKZERO_ERR_TRUNCATED, "float payload truncated");
        }
    }
}

static void consume_value(r)
packzero_reader *r;
{
    int type;
    int rc;
    int b;
#if PACKZERO_ENABLE_INT64
    packzero_u32 hi;
    packzero_u32 lo;
    packzero_i32 she;
#else
    packzero_u32 u;
    packzero_i32 s;
#endif
    packzero_size_t count;
    packzero_size_t length;
    const packzero_u8 *data;
    packzero_i8 ext_type;

    type = packzero_peek_type(r);
    if (type < 0) {
        return;
    }
    switch (type) {
    case PACKZERO_TYPE_NIL:
        (void)packzero_read_nil(r);
        break;
    case PACKZERO_TYPE_BOOL:
        (void)packzero_read_bool(r, &b);
        break;
    case PACKZERO_TYPE_UINT:
#if PACKZERO_ENABLE_INT64
        (void)packzero_read_u64(r, &hi, &lo);
#else
        (void)packzero_read_uint(r, &u);
#endif
        break;
    case PACKZERO_TYPE_INT:
#if PACKZERO_ENABLE_INT64
        (void)packzero_read_i64(r, &she, &lo);
#else
        (void)packzero_read_int(r, &s);
#endif
        break;
    case PACKZERO_TYPE_STR:
        (void)packzero_read_str(r, &data, &length);
        break;
    case PACKZERO_TYPE_BIN:
        (void)packzero_read_bin(r, &data, &length);
        break;
    case PACKZERO_TYPE_ARRAY:
        rc = packzero_read_array_header(r, &count);
        if (rc == PACKZERO_OK) {
            while (count-- != 0) {
                consume_value(r);
            }
        }
        break;
    case PACKZERO_TYPE_MAP:
        rc = packzero_read_map_header(r, &count);
        if (rc == PACKZERO_OK) {
            count *= 2;
            while (count-- != 0) {
                consume_value(r);
            }
        }
        break;
    case PACKZERO_TYPE_EXT:
        ext_type = 0;
        (void)packzero_read_ext(r, &ext_type, &data, &length);
        break;
    case PACKZERO_TYPE_FLOAT:
        {
            float f;
            (void)packzero_read_float(r, &f);
        }
        break;
    case PACKZERO_TYPE_DOUBLE:
        {
            double d;
            (void)packzero_read_double(r, &d);
        }
        break;
    default:
        break;
    }
}

static void test_fuzz()
{
    packzero_writer w;
    packzero_reader r;
    packzero_u8 fb[256];
    packzero_u32 u;
    packzero_i32 s;
    packzero_size_t i;
    packzero_size_t k;
    packzero_size_t len;
    packzero_u32 round;

    for (round = 0; round < 200000UL; round++) {
        len = (packzero_size_t)(rng_next() % sizeof(fb));
        for (i = 0; i < len; i++) {
            fb[i] = (packzero_u8)rng_next();
        }
        if (packzero_validate(fb, len) == PACKZERO_OK) {
            packzero_reader_init(&r, fb, len);
            consume_value(&r);
            if (packzero_reader_remaining(&r) != 0) {
                check(0, "fuzz valid buffer not consumed");
                break;
            }
        }
    }
    check(1, "random-byte fuzz completed");

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_map_header(&w, 2);
    packzero_write_cstr(&w, "x");
    packzero_write_array_header(&w, 3);
    packzero_write_int(&w, -123456);
    packzero_write_uint(&w, 987654321UL);
    packzero_write_double(&w, 3.141592653589793);
    packzero_write_cstr(&w, "y");
    packzero_write_ext(&w, 9, "extension", 9);
    len = packzero_writer_size(&w);

    for (round = 0; round < 100000UL; round++) {
        memcpy(fb, buf, len);
        k = (packzero_size_t)(rng_next() % len);
        fb[k] ^= (packzero_u8)(1U << (rng_next() & 7U));
        if (rng_next() & 1U) {
            fb[k] = (packzero_u8)rng_next();
        }
        if (packzero_validate(fb, len) == PACKZERO_OK) {
            packzero_reader_init(&r, fb, len);
            consume_value(&r);
            if (packzero_reader_remaining(&r) != 0) {
                check(0, "mutation fuzz valid buffer not consumed");
                break;
            }
        }
    }
    check(1, "mutation fuzz completed");

    for (round = 0; round < 100000UL; round++) {
        packzero_u32 v;
        packzero_i32 sv;
        v = rng_next();
        packzero_writer_init(&w, fb, sizeof(fb));
        packzero_write_uint(&w, v);
        packzero_reader_init(&r, fb, packzero_writer_size(&w));
        if (packzero_read_uint(&r, &u) != PACKZERO_OK || u != v) {
            check(0, "uint property roundtrip");
            break;
        }
        sv = (packzero_i32)rng_next();
        packzero_writer_init(&w, fb, sizeof(fb));
        packzero_write_int(&w, sv);
        packzero_reader_init(&r, fb, packzero_writer_size(&w));
        if (packzero_read_int(&r, &s) != PACKZERO_OK || s != sv) {
            check(0, "int property roundtrip");
            break;
        }
    }
    check(1, "integer property roundtrip completed");
}

int main()
{
    printf("packzero tests: version %d.%d.%d, sizeof(writer)=%u, sizeof(reader)=%u, sizeof(size_t)=%u\n",
           PACKZERO_VERSION_MAJOR, PACKZERO_VERSION_MINOR, PACKZERO_VERSION_PATCH,
           (unsigned)sizeof(packzero_writer), (unsigned)sizeof(packzero_reader), (unsigned)sizeof(packzero_size_t));
    check(sizeof(packzero_u8) == 1 && sizeof(packzero_u16) == 2 && sizeof(packzero_u32) == 4, "fixed-width typedef sizes");
    if (sizeof(void *) == 4) {
        check(sizeof(packzero_writer) == 16 && sizeof(packzero_reader) == 12, "32-bit context sizes (writer 16, reader 12)");
    } else {
        check(sizeof(packzero_writer) == 24 && sizeof(packzero_reader) == 24, "64-bit context sizes (writer 24, reader 24)");
    }
    test_scalars();
#if PACKZERO_ENABLE_INT64
    test_int64();
#endif
#if PACKZERO_ENABLE_FLOAT
    test_floats();
#endif
    test_strings();
    test_containers();
#if PACKZERO_ENABLE_EXT
    test_ext();
#endif
#if PACKZERO_ENABLE_TIMESTAMP
    test_timestamp();
#endif
    test_skip_and_validate();
    test_limits_and_args();
    test_fuzz();
#if PACKZERO_ENABLE_ERROR_STRING
    check(strcmp(packzero_error_string(PACKZERO_OK), "ok") == 0, "error string ok");
    check(strcmp(packzero_error_string(PACKZERO_ERR_OVERFLOW), "overflow") == 0, "error string overflow");
    check(strcmp(packzero_error_string((packzero_error_t)-99), "unknown") == 0, "error string unknown");
#endif
    printf("checks=%d failures=%d\n", total_checks, failures);
    return (failures == 0) ? 0 : 1;
}