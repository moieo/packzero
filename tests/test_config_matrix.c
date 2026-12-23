/**
 * @file test_config_matrix.c
 * @brief Compile-time feature matrix and 16-bit size-type verification for packzero.
 */
#include "packzero.h"

#include <stdio.h>
#include <string.h>

static int g_checks = 0;
static int g_failures = 0;

static void check(int condition, const char *name)
{
    g_checks++;
    if (!condition) {
        g_failures++;
        printf("FAIL: %s\n", name);
    }
}

static void test_wire_all_types(void)
{
    static const unsigned char wire[] = {
        0x9C,
        0xC0,
        0xC3,
        0xCB, 0x40, 0x09, 0x21, 0xFB, 0x54, 0x44, 0x2D, 0x18,
        0xC7, 0x01, 0xFF, 0x7F,
        0xD6, 0xFF, 0x00, 0x00, 0x00, 0x01,
        0xD7, 0xFF, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x03,
        0xC7, 0x0C, 0xFF, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05,
        0xCE, 0x00, 0x01, 0x00, 0x00,
        0xD0, 0xFB,
        0xA2, 0x68, 0x69,
        0xC4, 0x02, 0xAA, 0xBB,
        0x90
    };
    packzero_reader r;
    packzero_size_t count;
    int i;

    packzero_reader_init(&r, wire, (packzero_size_t)sizeof(wire));
    check(packzero_peek_type(&r) == PACKZERO_TYPE_ARRAY, "peek array");
    check(packzero_read_array_header(&r, &count) == PACKZERO_OK && count == 12, "array header 12");
    for (i = 0; i < 12; i++) {
        check(packzero_skip(&r) == PACKZERO_OK, "skip each type");
    }
    check(packzero_reader_remaining(&r) == 0, "all types consumed");
    check(packzero_validate(wire, (packzero_size_t)sizeof(wire)) == PACKZERO_OK, "validate all types");
    packzero_reader_init(&r, wire, (packzero_size_t)sizeof(wire));
    check(packzero_skip(&r) == PACKZERO_OK && packzero_reader_remaining(&r) == 0, "skip whole all-types");
}

static void test_basic_roundtrip(void)
{
    unsigned char buf[256];
    packzero_writer w;
    packzero_reader r;
    packzero_size_t n;
    packzero_i32 iv;
    packzero_u32 uv;
    const packzero_u8 *p;
    packzero_size_t plen;
    int bv;
    unsigned char payload[40];
    int i;

    for (i = 0; i < 40; i++) payload[i] = (unsigned char)(i * 7 + 1);

    packzero_writer_init(&w, buf, (packzero_size_t)sizeof(buf));
    packzero_write_array_header(&w, 6);
    packzero_write_nil(&w);
    packzero_write_bool(&w, 1);
    packzero_write_int(&w, -12345);
    packzero_write_uint(&w, 0x89ABCDEFUL);
    packzero_write_str(&w, "hello", 5);
    packzero_write_bin(&w, payload, 40);
    check(packzero_writer_error(&w) == PACKZERO_OK, "basic encode ok");
    n = packzero_writer_size(&w);

    packzero_reader_init(&r, buf, n);
    check(packzero_read_array_header(&r, &n) == PACKZERO_OK && n == 6, "basic array header");
    check(packzero_read_nil(&r) == PACKZERO_OK, "basic nil");
    check(packzero_read_bool(&r, &bv) == PACKZERO_OK && bv == 1, "basic bool");
    check(packzero_read_int(&r, &iv) == PACKZERO_OK && iv == -12345, "basic int");
    check(packzero_read_uint(&r, &uv) == PACKZERO_OK && uv == 0x89ABCDEFUL, "basic uint");
    check(packzero_read_str(&r, &p, &plen) == PACKZERO_OK && plen == 5 && memcmp(p, "hello", 5) == 0, "basic str");
    check(packzero_read_bin(&r, &p, &plen) == PACKZERO_OK && plen == 40 && p == buf + (packzero_writer_size(&w) - 40), "basic bin zero copy");
    check(memcmp(p, payload, 40) == 0, "basic bin payload");
    check(packzero_reader_remaining(&r) == 0, "basic consumed");
    check(packzero_validate(buf, packzero_writer_size(&w)) == PACKZERO_OK, "basic validate");
}

static void test_feature_helpers(void)
{
    unsigned char buf[64];
    packzero_writer w;
    packzero_reader r;
    packzero_size_t n;

    (void)buf;
    (void)w;
    (void)r;
    (void)n;

#if PACKZERO_ENABLE_FLOAT
    {
        float fv = 0.0f;
        packzero_writer_init(&w, buf, (packzero_size_t)sizeof(buf));
        packzero_write_float(&w, 1.5);
        check(packzero_writer_size(&w) == 5 && buf[0] == 0xCA && buf[1] == 0x3F && buf[2] == 0xC0, "float32 wire");
        packzero_reader_init(&r, buf, packzero_writer_size(&w));
        check(packzero_read_float(&r, &fv) == PACKZERO_OK && fv == 1.5f, "float32 roundtrip");
    }
#endif
#if PACKZERO_ENABLE_FLOAT && PACKZERO_ENABLE_FLOAT64
    {
        double dv = 0.0;
        packzero_writer_init(&w, buf, (packzero_size_t)sizeof(buf));
        packzero_write_double(&w, 0.25);
        check(packzero_writer_size(&w) == 9 && buf[0] == 0xCB, "float64 wire");
        packzero_reader_init(&r, buf, packzero_writer_size(&w));
        check(packzero_read_double(&r, &dv) == PACKZERO_OK && dv == 0.25, "float64 roundtrip");
    }
#endif
#if PACKZERO_ENABLE_INT64
    {
        packzero_u32 hi = 0;
        packzero_u32 lo = 0;
        packzero_i32 ihi = 0;
        packzero_u32 ilo = 0;
        packzero_writer_init(&w, buf, (packzero_size_t)sizeof(buf));
        packzero_write_u64(&w, 0x01234567UL, 0x89ABCDEFUL);
        packzero_reader_init(&r, buf, packzero_writer_size(&w));
        check(packzero_read_u64(&r, &hi, &lo) == PACKZERO_OK && hi == 0x01234567UL && lo == 0x89ABCDEFUL, "u64 roundtrip");
        packzero_writer_init(&w, buf, (packzero_size_t)sizeof(buf));
        packzero_write_i64(&w, -1, 0xFFFFFFFEUL);
        packzero_reader_init(&r, buf, packzero_writer_size(&w));
        check(packzero_read_i64(&r, &ihi, &ilo) == PACKZERO_OK && ihi == -1 && ilo == 0xFFFFFFFEUL, "i64 roundtrip");
    }
#endif
#if PACKZERO_ENABLE_EXT
    {
        packzero_i8 type = 0;
        const packzero_u8 *p = 0;
        packzero_size_t plen = 0;
        packzero_writer_init(&w, buf, (packzero_size_t)sizeof(buf));
        packzero_write_ext(&w, -5, "xy", 2);
        check(packzero_writer_size(&w) == 4 && buf[0] == 0xD5 && buf[1] == 0xFB, "ext wire");
        packzero_reader_init(&r, buf, packzero_writer_size(&w));
        check(packzero_read_ext(&r, &type, &p, &plen) == PACKZERO_OK && type == -5 && plen == 2 && p[1] == 'y', "ext roundtrip");
    }
#endif
#if PACKZERO_ENABLE_TIMESTAMP
    {
        packzero_i32 hi = 0;
        packzero_u32 lo = 0;
        packzero_u32 ns = 0;
        packzero_writer_init(&w, buf, (packzero_size_t)sizeof(buf));
        packzero_write_timestamp(&w, 0, 1234, 0);
        n = packzero_writer_size(&w);
        packzero_reader_init(&r, buf, n);
        check(n == 6 && buf[0] == 0xD6 && packzero_read_timestamp(&r, &hi, &lo, &ns) == PACKZERO_OK && hi == 0 && lo == 1234 && ns == 0, "timestamp32 roundtrip");
        packzero_writer_init(&w, buf, (packzero_size_t)sizeof(buf));
        packzero_write_timestamp(&w, 0, 1234, 5678);
        n = packzero_writer_size(&w);
        packzero_reader_init(&r, buf, n);
        check(n == 10 && buf[0] == 0xD7 && packzero_read_timestamp(&r, &hi, &lo, &ns) == PACKZERO_OK && hi == 0 && lo == 1234 && ns == 5678, "timestamp64 roundtrip");
    }
#endif
#if PACKZERO_ENABLE_ERROR_STRING
    check(packzero_error_string(PACKZERO_OK) != NULL && packzero_error_string(PACKZERO_ERR_TRUNCATED) != NULL, "error strings");
#endif
}

#if defined(EXPECT_SIZE16) && EXPECT_SIZE16
static void test_size16(void)
{
    static const unsigned char too_large[] = { 0xDB, 0x00, 0x01, 0x00, 0x00 };
    static const unsigned char max_ok[] = { 0xDB, 0x00, 0x00, 0xFF, 0xFF };
    packzero_reader r;
    const packzero_u8 *p;
    packzero_size_t n;

    check(sizeof(packzero_size_t) == 2, "size type is 16-bit");
    packzero_reader_init(&r, too_large, (packzero_size_t)sizeof(too_large));
    check(packzero_read_str(&r, &p, &n) == PACKZERO_ERR_RANGE, "str32 65536 rejected by 16-bit size");
    packzero_reader_init(&r, max_ok, (packzero_size_t)sizeof(max_ok));
    check(packzero_read_str(&r, &p, &n) == PACKZERO_ERR_TRUNCATED, "str16 65535 admitted then truncated");
}
#endif

int main(void)
{
    test_wire_all_types();
    test_basic_roundtrip();
    test_feature_helpers();
#if defined(EXPECT_SIZE16) && EXPECT_SIZE16
    test_size16();
#endif
    printf("CONFIG_MATRIX checks=%d failures=%d\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}