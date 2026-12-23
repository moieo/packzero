/**
 * @file brute_test.c
 * @brief Adversarial brute-force conformance and memory-safety suite for packzero.
 *
 * Every input buffer is an exact-size allocation, so AddressSanitizer converts
 * any out-of-bounds read or write into a hard failure.  The suite covers:
 *   1. exhaustive two-byte prefix enumeration with hostile tails,
 *   2. exhaustive truncation of a valid-message corpus,
 *   3. exhaustive single-bit corruption of the same corpus,
 *   4. hostile oversized length prefixes near and beyond the buffer end,
 *   5. writer capacity boundaries with post-error immutability checks,
 *   6. unaligned buffers at every byte offset,
 *   7. deep container nesting and pathological repeat patterns,
 *   8. randomized round-trip properties over the whole value space.
 *
 * Build: cc -std=c99 -O2 -Iinclude src/packzero.c tests/brute_test.c -o brute_test
 * Build: cc -std=gnu99 -O1 -g -fsanitize=address,undefined ... (authoritative)
 */
#include "packzero.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_MSG 512
#define CORPUS_MAX 2048

/**
 * Width of the configured size type in bytes, evaluated at translation time so
 * that expectations can adapt without preprocessor use of sizeof.
 */
#define BRUTE_SIZE_BYTES ((int)sizeof(packzero_size_t))

/**
 * Non-zero when the configured size type can exceed the 32-bit wire length field.
 */
#define BRUTE_SIZE_IS_WIDE ((unsigned long)PACKZERO_SIZE_MAX > 0xFFFFFFFFUL)

static long g_cases = 0;
static long g_failures = 0;
static long g_printed = 0;

static void report(const char *what, long id)
{
    g_failures++;
    if (g_printed < 40) {
        g_printed++;
        printf("BRUTE_FAIL,%s,id=%ld\n", what, id);
    }
}

static void check(int cond, const char *what, long id)
{
    g_cases++;
    if (!cond) {
        report(what, id);
    }
}

/**
 * Returns a valid negative error code check.  Any other value means the library
 * leaked an internal or uninitialized status to the caller.
 */
static int known_code(int rc)
{
    return rc == PACKZERO_OK || rc == PACKZERO_ERR_ARG || rc == PACKZERO_ERR_TRUNCATED ||
           rc == PACKZERO_ERR_NO_SPACE || rc == PACKZERO_ERR_TYPE || rc == PACKZERO_ERR_RANGE ||
           rc == PACKZERO_ERR_FORMAT || rc == PACKZERO_ERR_OVERFLOW;
}

static unsigned char *guard_alloc(const unsigned char *data, size_t len)
{
    unsigned char *p;
    if (len == 0) {
        return (unsigned char *)0;
    }
    p = (unsigned char *)malloc(len);
    if (p == (unsigned char *)0) {
        printf("BRUTE_FATAL,out_of_memory\n");
        exit(3);
    }
    memcpy(p, data, len);
    return p;
}

/**
 * Post-conditions that must hold for every reader call, whatever the input.
 */
static void reader_invariants(const packzero_reader *r, size_t len, int rc, const char *what, long id)
{
    packzero_size_t rem = packzero_reader_remaining(r);
    packzero_error_t err = packzero_reader_error(r);

    check(known_code(rc), what, id);
    check((size_t)rem <= len, "reader_remaining_le_len", id);
    check(err <= PACKZERO_OK, "reader_error_sticky_sign", id);
    if (rc != PACKZERO_OK) {
        check(err != PACKZERO_OK, "reader_error_latched", id);
    }
}

/**
 * Calls every reader entry point on a fresh copy of the buffer and validates the
 * post-conditions of each.  The guarded copy makes any out-of-bounds access
 * visible to AddressSanitizer.
 */
static void probe_all_readers(const unsigned char *data, size_t len, long id)
{
    unsigned char *g;
    packzero_reader r;
    packzero_u32 u32v;
    packzero_i32 i32v;
    const packzero_u8 *ptr;
    packzero_size_t n;
    int b;
    int rc;
#if PACKZERO_ENABLE_INT64
    packzero_u32 hi;
    packzero_u32 lo;
    packzero_i32 shi;
    packzero_u32 slo;
#endif
#if PACKZERO_ENABLE_FLOAT
    float f;
#endif
#if PACKZERO_ENABLE_FLOAT64
    double d;
#endif
#if PACKZERO_ENABLE_EXT
    packzero_i8 ext_type;
#endif
#if PACKZERO_ENABLE_TIMESTAMP
    packzero_i32 sh;
    packzero_u32 sl;
    packzero_u32 sn;
#endif

    g = guard_alloc(data, len);

    packzero_reader_init(&r, g, (packzero_size_t)len);
    rc = packzero_peek_type(&r);
    check(rc == PACKZERO_ERR_TRUNCATED || rc == PACKZERO_ERR_ARG || rc == PACKZERO_ERR_FORMAT ||
              (rc >= PACKZERO_TYPE_NIL && rc <= PACKZERO_TYPE_EXT),
          "peek_type_range", id);

    packzero_reader_init(&r, g, (packzero_size_t)len);
    reader_invariants(&r, len, packzero_read_nil(&r), "read_nil", id);

    packzero_reader_init(&r, g, (packzero_size_t)len);
    b = -12345;
    reader_invariants(&r, len, packzero_read_bool(&r, &b), "read_bool", id);
    if (b != 0 && b != 1 && b != -12345) {
        report("read_bool_out_uninitialized", id);
    }

    packzero_reader_init(&r, g, (packzero_size_t)len);
    reader_invariants(&r, len, packzero_read_uint(&r, &u32v), "read_uint", id);

    packzero_reader_init(&r, g, (packzero_size_t)len);
    reader_invariants(&r, len, packzero_read_int(&r, &i32v), "read_int", id);

#if PACKZERO_ENABLE_INT64
    packzero_reader_init(&r, g, (packzero_size_t)len);
    reader_invariants(&r, len, packzero_read_u64(&r, &hi, &lo), "read_u64", id);

    packzero_reader_init(&r, g, (packzero_size_t)len);
    shi = 0;
    slo = 0;
    reader_invariants(&r, len, packzero_read_i64(&r, &shi, &slo), "read_i64", id);
#endif

#if PACKZERO_ENABLE_FLOAT
    packzero_reader_init(&r, g, (packzero_size_t)len);
    reader_invariants(&r, len, packzero_read_float(&r, &f), "read_float", id);
#if PACKZERO_ENABLE_FLOAT64
    packzero_reader_init(&r, g, (packzero_size_t)len);
    reader_invariants(&r, len, packzero_read_double(&r, &d), "read_double", id);
#endif
#endif

    packzero_reader_init(&r, g, (packzero_size_t)len);
    ptr = (const packzero_u8 *)0;
    n = 0;
    reader_invariants(&r, len, packzero_read_str(&r, &ptr, &n), "read_str", id);
    if (ptr != (const packzero_u8 *)0 && g != (unsigned char *)0) {
        check(ptr >= g && ptr + n <= g + len, "read_str_inside_buffer", id);
    }

    packzero_reader_init(&r, g, (packzero_size_t)len);
    ptr = (const packzero_u8 *)0;
    n = 0;
    reader_invariants(&r, len, packzero_read_bin(&r, &ptr, &n), "read_bin", id);
    if (ptr != (const packzero_u8 *)0 && g != (unsigned char *)0) {
        check(ptr >= g && ptr + n <= g + len, "read_bin_inside_buffer", id);
    }

#if PACKZERO_ENABLE_EXT
    packzero_reader_init(&r, g, (packzero_size_t)len);
    ptr = (const packzero_u8 *)0;
    n = 0;
    reader_invariants(&r, len, packzero_read_ext(&r, &ext_type, &ptr, &n), "read_ext", id);
    if (ptr != (const packzero_u8 *)0 && g != (unsigned char *)0) {
        check(ptr >= g && ptr + n <= g + len, "read_ext_inside_buffer", id);
    }
#endif

    packzero_reader_init(&r, g, (packzero_size_t)len);
    reader_invariants(&r, len, packzero_read_array_header(&r, &n), "read_array_header", id);

    packzero_reader_init(&r, g, (packzero_size_t)len);
    reader_invariants(&r, len, packzero_read_map_header(&r, &n), "read_map_header", id);

#if PACKZERO_ENABLE_TIMESTAMP
    packzero_reader_init(&r, g, (packzero_size_t)len);
    sn = 0xFFFFFFFFUL;
    rc = packzero_read_timestamp(&r, &sh, &sl, &sn);
    reader_invariants(&r, len, rc, "read_timestamp", id);
    if (rc == PACKZERO_OK) {
        check(sn <= 999999999UL, "timestamp_nsec_range", id);
    } else {
        check(sn == 0xFFFFFFFFUL, "timestamp_out_untouched_on_error", id);
    }
#endif

    packzero_reader_init(&r, g, (packzero_size_t)len);
    rc = packzero_skip(&r);
    reader_invariants(&r, len, rc, "skip", id);

    rc = packzero_validate(g, (packzero_size_t)len);
    check(known_code(rc), "validate", id);

    /* A message that validates must also skip cleanly and consume everything. */
    if (rc == PACKZERO_OK) {
        packzero_reader_init(&r, g, (packzero_size_t)len);
        check(packzero_skip(&r) == PACKZERO_OK, "validate_implies_skip_ok", id);
        check(packzero_reader_remaining(&r) == 0, "validate_implies_full_consume", id);
        check(packzero_reader_error(&r) == PACKZERO_OK, "validate_implies_no_error", id);
    }

    free(g);
}

/**
 * Drives the reader to exhaustion, verifying that every successful call makes
 * forward progress and that the error state is permanent once latched.
 */
static void probe_drain(const unsigned char *data, size_t len, long id)
{
    unsigned char *g;
    packzero_reader r;
    packzero_u32 v;
    size_t guard;
    size_t last_remaining;
    int rc;

    g = guard_alloc(data, len);
    packzero_reader_init(&r, g, (packzero_size_t)len);
    last_remaining = (size_t)packzero_reader_remaining(&r);
    for (guard = 0; guard < len + 2; guard++) {
        rc = packzero_read_uint(&r, &v);
        if (rc != PACKZERO_OK) {
            check(packzero_reader_error(&r) != PACKZERO_OK, "drain_error_latched", id);
            /* A latched error must be returned unchanged forever. */
            check(packzero_read_uint(&r, &v) == rc, "drain_error_permanent", id);
            check(packzero_read_uint(&r, &v) == rc, "drain_error_permanent2", id);
            break;
        }
        check((size_t)packzero_reader_remaining(&r) < last_remaining, "drain_forward_progress", id);
        last_remaining = (size_t)packzero_reader_remaining(&r);
    }
    free(g);
}

/* ------------------------------------------------------------------ corpus */

static unsigned char g_corpus[CORPUS_MAX][MAX_MSG];
static size_t g_corpus_len[CORPUS_MAX];
static int g_corpus_count = 0;

static void corpus_add(const unsigned char *data, size_t len)
{
    if (g_corpus_count >= CORPUS_MAX || len > MAX_MSG) {
        printf("BRUTE_FATAL,corpus_overflow\n");
        exit(3);
    }
    memcpy(g_corpus[g_corpus_count], data, len);
    g_corpus_len[g_corpus_count] = len;
    g_corpus_count++;
}

static void corpus_add_encoded(const packzero_writer *w, const unsigned char *buf)
{
    if (packzero_writer_error(w) != PACKZERO_OK) {
        printf("BRUTE_FATAL,corpus_encode_error=%d\n", (int)packzero_writer_error(w));
        exit(3);
    }
    corpus_add(buf, (size_t)packzero_writer_size(w));
}

static void build_corpus(void)
{
    unsigned char buf[MAX_MSG];
    unsigned char payload[32];
    packzero_writer w;
    int i;

    for (i = 0; i < 32; i++) {
        payload[i] = (unsigned char)(0xA0 + i);
    }

    /* Scalars produced by the writer itself: these are valid by construction. */
    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_nil(&w);
    corpus_add_encoded(&w, buf);

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_bool(&w, 1);
    corpus_add_encoded(&w, buf);

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_uint(&w, 0u);
    corpus_add_encoded(&w, buf);

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_uint(&w, 0x7Fu);
    corpus_add_encoded(&w, buf);

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_uint(&w, 0x80u);
    corpus_add_encoded(&w, buf);

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_uint(&w, 0xFFFFu);
    corpus_add_encoded(&w, buf);

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_uint(&w, 0xFFFFFFFFu);
    corpus_add_encoded(&w, buf);

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_int(&w, -1);
    corpus_add_encoded(&w, buf);

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_int(&w, -32);
    corpus_add_encoded(&w, buf);

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_int(&w, -33);
    corpus_add_encoded(&w, buf);

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_int(&w, (-2147483647 - 1));
    corpus_add_encoded(&w, buf);

#if PACKZERO_ENABLE_INT64
    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_u64(&w, 0xFFFFFFFFu, 0xFFFFFFFFu);
    corpus_add_encoded(&w, buf);

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_i64(&w, -1, 0u);
    corpus_add_encoded(&w, buf);
#endif

#if PACKZERO_ENABLE_FLOAT
    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_float(&w, 0.0);
    corpus_add_encoded(&w, buf);
#if PACKZERO_ENABLE_FLOAT64
    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_double(&w, -1.5e300);
    corpus_add_encoded(&w, buf);
#endif
#endif

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_cstr(&w, "");
    corpus_add_encoded(&w, buf);

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_str(&w, "hello", 5);
    corpus_add_encoded(&w, buf);

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_str(&w, payload, 31);
    corpus_add_encoded(&w, buf);

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_bin(&w, payload, 1);
    corpus_add_encoded(&w, buf);

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_bin(&w, payload, 16);
    corpus_add_encoded(&w, buf);

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_array_header(&w, 0);
    corpus_add_encoded(&w, buf);

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_array_header(&w, 3);
    packzero_write_uint(&w, 1u);
    packzero_write_uint(&w, 2u);
    packzero_write_uint(&w, 3u);
    corpus_add_encoded(&w, buf);

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_map_header(&w, 2);
    packzero_write_cstr(&w, "a");
    packzero_write_uint(&w, 1u);
    packzero_write_cstr(&w, "b");
    packzero_write_nil(&w);
    corpus_add_encoded(&w, buf);

#if PACKZERO_ENABLE_EXT
    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_ext(&w, 7, payload, 1);
    corpus_add_encoded(&w, buf);

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_ext(&w, -128, payload, 16);
    corpus_add_encoded(&w, buf);

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_ext(&w, 127, payload, 3);
    corpus_add_encoded(&w, buf);
#endif

#if PACKZERO_ENABLE_TIMESTAMP
    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_timestamp(&w, 0, 1700000000u, 0u);
    corpus_add_encoded(&w, buf);

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_timestamp(&w, 0, 1700000000u, 999999999u);
    corpus_add_encoded(&w, buf);

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_timestamp(&w, 3, 0xFFFFFFFFu, 999999999u);
    corpus_add_encoded(&w, buf);

    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_timestamp(&w, -1, 0xFFFFFFFFu, 0u);
    corpus_add_encoded(&w, buf);
#endif

    /* Nested containers. */
    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_array_header(&w, 2);
    packzero_write_array_header(&w, 2);
    packzero_write_map_header(&w, 1);
    packzero_write_cstr(&w, "k");
    packzero_write_bin(&w, payload, 4);
    packzero_write_str(&w, "leaf", 4);
    corpus_add_encoded(&w, buf);

    /* Multiple messages in one buffer. */
    packzero_writer_init(&w, buf, sizeof(buf));
    packzero_write_nil(&w);
    packzero_write_uint(&w, 9u);
    packzero_write_cstr(&w, "two");
    corpus_add_encoded(&w, buf);

    /* Hand-built hostile frames: every length-bearing tag with a maximal or
     * near-maximal length, and tags whose payload is missing entirely. */
    {
        static const unsigned char hostile[][12] = {
            { 0xD9, 0xFF },                            /* str8 len=255, no payload */
            { 0xD9, 0x01 },                            /* str8 len=1, no payload */
            { 0xDA, 0xFF, 0xFF },                      /* str16 len=65535, no payload */
            { 0xDB, 0xFF, 0xFF, 0xFF, 0xFF },          /* str32 len=4G-1, no payload */
            { 0xC4, 0xFF },                            /* bin8 len=255, no payload */
            { 0xC5, 0xFF, 0xFF },                      /* bin16 len=65535 */
            { 0xC6, 0xFF, 0xFF, 0xFF, 0xFF },          /* bin32 len=4G-1 */
            { 0xDC, 0xFF, 0xFF },                      /* array16 count=65535 */
            { 0xDD, 0xFF, 0xFF, 0xFF, 0xFF },          /* array32 count=4G-1 */
            { 0xDE, 0xFF, 0xFF },                      /* map16 count=65535 */
            { 0xDF, 0xFF, 0xFF, 0xFF, 0xFF },          /* map32 count=4G-1 */
            { 0xC7, 0xFF, 0x01 },                      /* ext8 len=255 */
            { 0xC7, 0xFF, 0xFF },                      /* ext8 len=255 type=-1 */
            { 0xC8, 0xFF, 0xFF, 0x00 },                /* ext16 len=65535 */
            { 0xC9, 0xFF, 0xFF, 0xFF, 0xFF, 0x7F },    /* ext32 len=4G-1 */
            { 0xD4, 0xFF },                            /* fixext1, type byte only */
            { 0xD5, 0x01 },                            /* fixext2, incomplete */
            { 0xD6, 0xFF, 0x00, 0x00, 0x00, 0x00 },    /* fixext4 timestamp-like */
            { 0xD7, 0xFF },                            /* fixext8, incomplete */
            { 0xD8, 0xFF, 0x00 },                      /* fixext16, incomplete */
            { 0xD6, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF },    /* timestamp32 nsec invalid */
            { 0xD7, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00 },
            { 0xC1 },                                  /* never used tag */
            { 0xC0, 0xC0 },                            /* two nils */
            { 0x91 },                                  /* fixarray1, empty */
            { 0x81 },                                  /* fixmap1, empty */
            { 0xA0 },                                  /* fixstr0 */
            { 0xC4, 0x00 },                            /* bin8 len=0 */
            { 0xD9, 0x00 },                            /* str8 len=0 */
            { 0x90 },                                  /* fixarray0 */
            { 0x80 },                                  /* fixmap0 */
            { 0x00 },                                  /* positive fixint 0 */
            { 0x7F },                                  /* positive fixint max */
            { 0x80 - 1 },                              /* 0x7F duplicate guard */
            { 0xE0 },                                  /* negative fixint -32 */
            { 0xFF },                                  /* negative fixint -1 */
            { 0xCC },                                  /* uint8, no payload */
            { 0xCD, 0x00 },                            /* uint16, truncated */
            { 0xCE, 0x00, 0x00 },                      /* uint32, truncated */
            { 0xCF, 0x00, 0x00, 0x00 },                /* uint64, truncated */
            { 0xD0 },                                  /* int8, no payload */
            { 0xD1, 0x7F },                            /* int16, truncated */
            { 0xD2, 0x00, 0x00 },                      /* int32, truncated */
            { 0xD3, 0x00, 0x00, 0x00 },                /* int64, truncated */
            { 0xCA },                                  /* float32, no payload */
            { 0xCB },                                  /* float64, no payload */
            { 0xCA, 0x7F, 0xC0, 0x00, 0x00 },          /* float32 NaN */
            { 0xCB, 0x7F, 0xF0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } /* float64 +Inf */
        };
        size_t k;
        for (k = 0; k < sizeof(hostile) / sizeof(hostile[0]); k++) {
            size_t n;
            for (n = 1; n <= 12; n++) {
                unsigned char tmp[12];
                if (n > sizeof(hostile[k]) / sizeof(hostile[k][0])) {
                    break;
                }
                memcpy(tmp, hostile[k], n);
                corpus_add(tmp, n);
            }
        }
    }
}

/* ----------------------------------------------------------------- phases */

static void phase_exhaustive_prefix(void)
{
    unsigned char msg[16];
    unsigned first;
    unsigned second;
    long id = 0;
    static const unsigned char tails[][4] = {
        { 0x00, 0x00, 0x00, 0x00 },
        { 0xFF, 0xFF, 0xFF, 0xFF },
        { 0x7F, 0x00, 0x00, 0x01 },
        { 0x00, 0x00, 0x01, 0x00 }
    };
    size_t t;
    size_t extra;

    for (first = 0; first < 256; first++) {
        msg[0] = (unsigned char)first;
        probe_all_readers(msg, 1, id++);
        for (second = 0; second < 256; second++) {
            msg[1] = (unsigned char)second;
            probe_all_readers(msg, 2, id++);
            for (t = 0; t < sizeof(tails) / sizeof(tails[0]); t++) {
                memcpy(msg + 2, tails[t], 4);
                probe_all_readers(msg, 6, id++);
            }
            for (extra = 3; extra <= 12; extra++) {
                msg[extra - 1] = 0xFF;
            }
            probe_all_readers(msg, 12, id++);
            probe_drain(msg, 12, id++);
        }
    }
    printf("BRUTE,phase=exhaustive_prefix,cases=%ld\n", id);
}

static void phase_truncation(void)
{
    int c;
    size_t cut;
    long id = 0;

    for (c = 0; c < g_corpus_count; c++) {
        for (cut = 0; cut <= g_corpus_len[c]; cut++) {
            probe_all_readers(g_corpus[c], cut, id++);
        }
    }
    printf("BRUTE,phase=truncation,corpus=%d,cases=%ld\n", g_corpus_count, id);
}

static void phase_bitflip(void)
{
    unsigned char msg[MAX_MSG];
    int c;
    size_t pos;
    unsigned bit;
    long id = 0;

    for (c = 0; c < g_corpus_count; c++) {
        for (pos = 0; pos < g_corpus_len[c]; pos++) {
            for (bit = 0; bit < 8; bit++) {
                memcpy(msg, g_corpus[c], g_corpus_len[c]);
                msg[pos] ^= (unsigned char)(1u << bit);
                probe_all_readers(msg, g_corpus_len[c], id++);
                if (g_corpus_len[c] <= 16) {
                    probe_drain(msg, g_corpus_len[c], id++);
                }
            }
        }
    }
    printf("BRUTE,phase=bitflip,cases=%ld\n", id);
}

static void phase_huge_lengths(void)
{
    unsigned char msg[64];
    static const unsigned char tags[] = { 0xD9, 0xDA, 0xDB, 0xC4, 0xC5, 0xC6,
                                          0xDC, 0xDD, 0xDE, 0xDF, 0xC7, 0xC8, 0xC9 };
    static const unsigned char widths[] = { 1, 2, 4, 1, 2, 4, 2, 4, 2, 4, 2, 4, 4 };
    static const unsigned long values[] = { 0xFFFFFFFFUL, 0xFFFFFFFEUL, 0x7FFFFFFFUL,
                                            0x80000000UL, 0x00010000UL, 0x0000FFFFUL,
                                            0x00000100UL, 0x00000010UL, 0x00000001UL };
    size_t t;
    size_t v;
    size_t pad;
    long id = 0;

    for (t = 0; t < sizeof(tags) / sizeof(tags[0]); t++) {
        for (v = 0; v < sizeof(values) / sizeof(values[0]); v++) {
            unsigned long value = values[v];
            size_t width = widths[t];
            size_t len = 1 + width;
            size_t k;

            msg[0] = tags[t];
            if (tags[t] >= 0xC7 && tags[t] <= 0xC9) {
                /* ext family stores length then type; keep the type byte. */
                msg[len++] = 0x01;
            }
            for (k = 0; k < width; k++) {
                msg[1 + k] = (unsigned char)((value >> (8 * (width - 1 - k))) & 0xFFUL);
            }
            /* Probe bare, then with a few trailing bytes so the payload check is
             * exercised against a real (short) remainder. */
            probe_all_readers(msg, len, id++);
            for (pad = 1; pad <= 8; pad++) {
                size_t j;
                for (j = 0; j < pad; j++) {
                    msg[len + j] = 0x5A;
                }
                probe_all_readers(msg, len + pad, id++);
            }
        }
    }
    printf("BRUTE,phase=huge_lengths,cases=%ld\n", id);
}

/**
 * Writer actions exercised at every capacity, one action per guarded buffer.
 */
enum {
    BRUTE_ACT_NIL = 0,
    BRUTE_ACT_UINT,
    BRUTE_ACT_I64,
    BRUTE_ACT_STR,
    BRUTE_ACT_BIN,
    BRUTE_ACT_EXT,
    BRUTE_ACT_TIMESTAMP,
    BRUTE_ACT_HEADERS,
    BRUTE_ACT_MIXED,
    BRUTE_ACT_COUNT
};

static const char *const g_action_names[BRUTE_ACT_COUNT] = {
    "write_nil", "write_uint", "write_i64", "write_str", "write_bin",
    "write_ext", "write_timestamp", "write_headers", "write_mixed"
};

/**
 * Performs one writer action against a writer whose capacity may be too small.
 */
static void run_write_action(int act, packzero_writer *w, const unsigned char *payload)
{
    switch (act) {
    case BRUTE_ACT_NIL:
        packzero_write_nil(w);
        break;
    case BRUTE_ACT_UINT:
        packzero_write_uint(w, 0xFFFFFFFFu);
        break;
    case BRUTE_ACT_I64:
#if PACKZERO_ENABLE_INT64
        packzero_write_i64(w, -1, 0xFFFFFFFFu);
#else
        packzero_write_int(w, -1);
#endif
        break;
    case BRUTE_ACT_STR:
        packzero_write_str(w, payload, (packzero_size_t)8);
        break;
    case BRUTE_ACT_BIN:
        packzero_write_bin(w, payload, (packzero_size_t)8);
        break;
    case BRUTE_ACT_EXT:
#if PACKZERO_ENABLE_EXT
        packzero_write_ext(w, 5, payload, (packzero_size_t)8);
#else
        packzero_write_bin(w, payload, (packzero_size_t)8);
#endif
        break;
    case BRUTE_ACT_TIMESTAMP:
#if PACKZERO_ENABLE_TIMESTAMP
        packzero_write_timestamp(w, 3, 0xFFFFFFFFu, 999999999u);
#else
        packzero_write_uint(w, 1700000000u);
#endif
        break;
    case BRUTE_ACT_HEADERS:
        packzero_write_array_header(w, (packzero_size_t)0xFFFFu);
        packzero_write_map_header(w, (packzero_size_t)0xFFFFu);
        break;
    default:
#if PACKZERO_ENABLE_FLOAT64
        packzero_write_double(w, 1.0);
#endif
#if PACKZERO_ENABLE_FLOAT
        packzero_write_float(w, 1.0);
#endif
        packzero_write_bool(w, 0);
        packzero_write_cstr(w, "abc");
        break;
    }
}

static void phase_writer_boundary(void)
{
    unsigned char payload[8];
    unsigned char store[64];
    packzero_writer w;
    size_t cap;
    long id = 0;
    int act;
    int i;

    for (i = 0; i < 8; i++) {
        payload[i] = (unsigned char)i;
    }

    /* Every capacity from 0 to 40 bytes, for every writer action: the writer
     * must either fit exactly or fail, and must never write past the capacity. */
    for (cap = 0; cap <= 40; cap++) {
        for (act = 0; act < BRUTE_ACT_COUNT; act++) {
            unsigned char *g = (unsigned char *)0;
            if (cap > 0) {
                g = (unsigned char *)malloc(cap);
                if (g == (unsigned char *)0) {
                    printf("BRUTE_FATAL,out_of_memory\n");
                    exit(3);
                }
                memset(g, 0x5A, cap);
            }
            packzero_writer_init(&w, g, (packzero_size_t)cap);
            run_write_action(act, &w, payload);
            check((size_t)packzero_writer_size(&w) <= cap, g_action_names[act], id);
            if (packzero_writer_error(&w) != PACKZERO_OK) {
                check(packzero_writer_error(&w) == PACKZERO_ERR_NO_SPACE ||
                          packzero_writer_error(&w) == PACKZERO_ERR_RANGE,
                      "writer_error_domain", id);
            }
            free(g);
            id++;
        }
    }

    /* After a failure the writer must stay put: no further byte may be stored. */
    memset(store, 0x5A, sizeof(store));
    packzero_writer_init(&w, store, 4);
#if PACKZERO_ENABLE_FLOAT64
    packzero_write_double(&w, 1.0);
#else
    packzero_write_str(&w, store, 5);
#endif
    check(packzero_writer_error(&w) == PACKZERO_ERR_NO_SPACE, "writer_no_space", id);
    {
        packzero_size_t stuck = packzero_writer_size(&w);
        packzero_write_nil(&w);
        packzero_write_uint(&w, 1u);
        packzero_write_cstr(&w, "x");
        packzero_write_array_header(&w, 1);
        packzero_write_bin(&w, store, 2);
        check(packzero_writer_size(&w) == stuck, "writer_frozen_after_error", id);
        check(packzero_writer_error(&w) == PACKZERO_ERR_NO_SPACE, "writer_error_sticky", id);
    }

    /* A writer over a zero-capacity NULL buffer must reject everything cleanly. */
    packzero_writer_init(&w, (void *)0, 0);
    packzero_write_nil(&w);
    check(packzero_writer_error(&w) == PACKZERO_ERR_NO_SPACE, "writer_null_cap_no_space", id);
    check(packzero_writer_size(&w) == 0, "writer_null_cap_size", id);

    /* NULL context must be reported as an argument error, never dereferenced. */
    check(packzero_writer_error((const packzero_writer *)0) == PACKZERO_ERR_ARG, "writer_null_ctx", id);
    check(packzero_writer_size((const packzero_writer *)0) == 0, "writer_null_ctx_size", id);
    check(packzero_reader_error((const packzero_reader *)0) == PACKZERO_ERR_ARG, "reader_null_ctx", id);
    check(packzero_reader_remaining((const packzero_reader *)0) == 0, "reader_null_ctx_remaining", id);
    check(packzero_peek_type((const packzero_reader *)0) == PACKZERO_ERR_ARG, "peek_null_ctx", id);
    check(packzero_read_nil((packzero_reader *)0) == PACKZERO_ERR_ARG, "read_nil_null_ctx", id);
    check(packzero_skip((packzero_reader *)0) == PACKZERO_ERR_ARG, "skip_null_ctx", id);

    /* NULL output pointers must be rejected before any buffer access. */
    {
        packzero_reader r;
        unsigned char small[8];
        memset(small, 0xC0, sizeof(small));
        packzero_reader_init(&r, small, sizeof(small));
        check(packzero_read_bool(&r, (int *)0) == PACKZERO_ERR_ARG, "read_bool_null_out", id);
        check(packzero_read_uint(&r, (packzero_u32 *)0) == PACKZERO_ERR_ARG, "read_uint_null_out", id);
        check(packzero_read_str(&r, (const packzero_u8 **)0, (packzero_size_t *)0) == PACKZERO_ERR_ARG,
              "read_str_null_out", id);
        check(packzero_read_array_header(&r, (packzero_size_t *)0) == PACKZERO_ERR_ARG,
              "read_array_null_out", id);
#if PACKZERO_ENABLE_TIMESTAMP
        check(packzero_read_timestamp(&r, (packzero_i32 *)0, (packzero_u32 *)0, (packzero_u32 *)0) ==
                  PACKZERO_ERR_ARG,
              "read_timestamp_null_out", id);
#endif
        packzero_writer_init(&w, small, sizeof(small));
        packzero_write_str(&w, (const void *)0, 0);
        check(packzero_writer_error(&w) == PACKZERO_OK, "write_str_null_zero_len_ok", id);
        packzero_write_str(&w, (const void *)0, 4);
        check(packzero_writer_error(&w) == PACKZERO_ERR_ARG, "write_str_null_nonzero_arg", id);
    }
    printf("BRUTE,phase=writer_boundary,cases=%ld\n", id);
}

/**
 * Regression phase for length narrowing.  When the configured size type is wider
 * than the 32-bit wire length field, counts above 4 GiB must be rejected with
 * PACKZERO_ERR_RANGE and must leave the buffer untouched.  Truncating them instead
 * would pair a short header with a very long payload copy.
 */
static void phase_size_domain(void)
{
    unsigned char out[64];
    unsigned char src[8];
    packzero_writer w;
    unsigned long maxv;
    packzero_size_t expected;
    long id = 0;
    size_t i;

    memset(out, 0x5A, sizeof(out));
    memset(src, 0x41, sizeof(src));
    maxv = (unsigned long)PACKZERO_SIZE_MAX;
    expected = (packzero_size_t)(maxv <= 15UL ? 1UL : (maxv <= 0xFFFFUL ? 3UL : 5UL));

    packzero_writer_init(&w, out, (packzero_size_t)sizeof(out));
    packzero_write_str(&w, src, (packzero_size_t)PACKZERO_SIZE_MAX);
    if (BRUTE_SIZE_IS_WIDE) {
        check(packzero_writer_error(&w) == PACKZERO_ERR_RANGE, "size_wide_str_range", id);
    } else {
        check(packzero_writer_error(&w) == PACKZERO_ERR_NO_SPACE, "size_narrow_str_no_space", id);
    }
    check(packzero_writer_size(&w) == 0, "size_domain_str_no_write", id);
    for (i = 0; i < sizeof(out); i++) {
        check(out[i] == 0x5A, "size_domain_str_buffer_untouched", id);
    }

    packzero_writer_init(&w, out, (packzero_size_t)sizeof(out));
    packzero_write_bin(&w, src, (packzero_size_t)PACKZERO_SIZE_MAX);
    check(packzero_writer_size(&w) == 0, "size_domain_bin_no_write", id);
    if (BRUTE_SIZE_IS_WIDE) {
        check(packzero_writer_error(&w) == PACKZERO_ERR_RANGE, "size_wide_bin_range", id);
    } else {
        check(packzero_writer_error(&w) == PACKZERO_ERR_NO_SPACE, "size_narrow_bin_no_space", id);
    }

#if PACKZERO_ENABLE_EXT
    packzero_writer_init(&w, out, (packzero_size_t)sizeof(out));
    packzero_write_ext(&w, 3, src, (packzero_size_t)PACKZERO_SIZE_MAX);
    check(packzero_writer_size(&w) == 0, "size_domain_ext_no_write", id);
    if (BRUTE_SIZE_IS_WIDE) {
        check(packzero_writer_error(&w) == PACKZERO_ERR_RANGE, "size_wide_ext_range", id);
    } else {
        check(packzero_writer_error(&w) == PACKZERO_ERR_NO_SPACE, "size_narrow_ext_no_space", id);
    }
#endif

    /* array32 and map32 legitimately encode any count up to 0xFFFFFFFF, so a
     * 32-bit size type must still succeed here while a wider one must not. */
    packzero_writer_init(&w, out, (packzero_size_t)sizeof(out));
    packzero_write_array_header(&w, (packzero_size_t)PACKZERO_SIZE_MAX);
    if (BRUTE_SIZE_IS_WIDE) {
        check(packzero_writer_error(&w) == PACKZERO_ERR_RANGE, "size_wide_array_range", id);
        check(packzero_writer_size(&w) == 0, "size_wide_array_no_write", id);
    } else {
        check(packzero_writer_error(&w) == PACKZERO_OK, "size_domain_array_ok", id);
        check(packzero_writer_size(&w) == expected, "size_domain_array_bytes", id);
    }

    packzero_writer_init(&w, out, (packzero_size_t)sizeof(out));
    packzero_write_map_header(&w, (packzero_size_t)PACKZERO_SIZE_MAX);
    if (BRUTE_SIZE_IS_WIDE) {
        check(packzero_writer_error(&w) == PACKZERO_ERR_RANGE, "size_wide_map_range", id);
        check(packzero_writer_size(&w) == 0, "size_wide_map_no_write", id);
    } else {
        check(packzero_writer_error(&w) == PACKZERO_OK, "size_domain_map_ok", id);
        check(packzero_writer_size(&w) == expected, "size_domain_map_bytes", id);
    }

    /* A 4 GiB + 1 request must not wrap to a one-byte fixstr. */
    if (BRUTE_SIZE_IS_WIDE) {
        packzero_size_t huge = (packzero_size_t)(0xFFFFFFFFUL + 1UL);

        packzero_writer_init(&w, out, (packzero_size_t)sizeof(out));
        packzero_write_str(&w, src, huge);
        check(packzero_writer_error(&w) == PACKZERO_ERR_RANGE, "size_wide_str_wrap_range", id);
        check(packzero_writer_size(&w) == 0, "size_wide_str_wrap_no_write", id);

        packzero_writer_init(&w, out, (packzero_size_t)sizeof(out));
        packzero_write_bin(&w, src, huge);
        check(packzero_writer_error(&w) == PACKZERO_ERR_RANGE, "size_wide_bin_wrap_range", id);

        packzero_writer_init(&w, out, (packzero_size_t)sizeof(out));
        packzero_write_array_header(&w, huge);
        check(packzero_writer_error(&w) == PACKZERO_ERR_RANGE, "size_wide_array_wrap_range", id);

        packzero_writer_init(&w, out, (packzero_size_t)sizeof(out));
        packzero_write_map_header(&w, huge);
        check(packzero_writer_error(&w) == PACKZERO_ERR_RANGE, "size_wide_map_wrap_range", id);

#if PACKZERO_ENABLE_EXT
        packzero_writer_init(&w, out, (packzero_size_t)sizeof(out));
        packzero_write_ext(&w, 3, src, huge);
        check(packzero_writer_error(&w) == PACKZERO_ERR_RANGE, "size_wide_ext_wrap_range", id);
#endif
    }

    /* Reader side: a wide str32 length must be rejected, never narrowed. */
    {
        unsigned char frame[8];
        packzero_reader r;
        const packzero_u8 *p = (const packzero_u8 *)0;
        packzero_size_t n = 12345;
        int rc;

        frame[0] = 0xDB;
        frame[1] = 0xFF;
        frame[2] = 0xFF;
        frame[3] = 0xFF;
        frame[4] = 0xFF;
        packzero_reader_init(&r, frame, (packzero_size_t)sizeof(frame));
        rc = packzero_read_str(&r, &p, &n);
        /* A str32 length that the configured size type cannot hold is a range
         * error; one that fits but exceeds the buffer is a truncation error. */
        check(rc == PACKZERO_ERR_TRUNCATED || rc == PACKZERO_ERR_RANGE, "read_str32_max_code", id);
        check(n == 12345, "read_str32_out_untouched", id);
        check(packzero_reader_remaining(&r) == (packzero_size_t)sizeof(frame),
              "read_str32_no_consume", id);
    }

    /* A 16-bit size type must still round-trip everything it can represent. */
    if (BRUTE_SIZE_BYTES == 2) {
        packzero_writer_init(&w, out, (packzero_size_t)sizeof(out));
        packzero_write_str(&w, src, (packzero_size_t)8);
        check(packzero_writer_error(&w) == PACKZERO_OK, "size16_str_ok", id);
        check(packzero_writer_size(&w) == 9, "size16_str_bytes", id);
        check(packzero_validate(out, packzero_writer_size(&w)) == PACKZERO_OK, "size16_str_valid", id);
    }

    printf("BRUTE,phase=size_domain,size_bytes=%d,cases=%ld\n", BRUTE_SIZE_BYTES, (long)(id + 1));
}


/**
 * Exercises the exported slow-path entry points and the argument validation of
 * the public inline wrappers.
 *
 * Contract under test:
 *   - The public wrappers (packzero_read_uint / _int / _str / _bin /
 *     _array_header / _map_header) perform full argument validation: a NULL
 *     context, a NULL output pointer and a latched error are all reported as
 *     error codes without any dereference.
 *   - The exported *_slow symbols are internal out-of-line completion paths.
 *     They are called with a valid, initialised context and non-NULL outputs,
 *     and must guarantee buffer memory safety: no byte outside the input
 *     buffer is ever read, including when the reader is exhausted or empty.
 */
static void phase_exported_slow_paths(void)
{
    unsigned char one[1];
    unsigned char out[64];
    packzero_reader r;
    packzero_writer w;
    packzero_u32 u = 0;
    packzero_i32 i = 0;
    packzero_size_t n = 0;
    const packzero_u8 *p = (const packzero_u8 *)0;
    long id = 0;

    one[0] = 0x05;

    /* Public wrappers: a NULL context must be reported, never dereferenced. */
    check(packzero_read_uint((packzero_reader *)0, &u) == PACKZERO_ERR_ARG, "pub_uint_null_ctx", id);
    check(packzero_read_int((packzero_reader *)0, &i) == PACKZERO_ERR_ARG, "pub_int_null_ctx", id);
    check(packzero_read_str((packzero_reader *)0, &p, &n) == PACKZERO_ERR_ARG, "pub_str_null_ctx", id);
    check(packzero_read_bin((packzero_reader *)0, &p, &n) == PACKZERO_ERR_ARG, "pub_bin_null_ctx", id);
    check(packzero_read_array_header((packzero_reader *)0, &n) == PACKZERO_ERR_ARG,
          "pub_array_null_ctx", id);
    check(packzero_read_map_header((packzero_reader *)0, &n) == PACKZERO_ERR_ARG,
          "pub_map_null_ctx", id);

    /* Public wrappers: a NULL output pointer must be rejected, and must latch. */
    packzero_reader_init(&r, one, (packzero_size_t)sizeof(one));
    check(packzero_read_uint(&r, (packzero_u32 *)0) == PACKZERO_ERR_ARG, "pub_uint_null_out", id);
    check(packzero_reader_error(&r) == PACKZERO_ERR_ARG, "pub_uint_null_out_latched", id);
    packzero_reader_init(&r, one, (packzero_size_t)sizeof(one));
    check(packzero_read_int(&r, (packzero_i32 *)0) == PACKZERO_ERR_ARG, "pub_int_null_out", id);
    check(packzero_reader_error(&r) == PACKZERO_ERR_ARG, "pub_int_null_out_latched", id);
    packzero_reader_init(&r, one, (packzero_size_t)sizeof(one));
    check(packzero_read_str(&r, (const packzero_u8 **)0, &n) == PACKZERO_ERR_ARG,
          "pub_str_null_out", id);
    check(packzero_read_array_header(&r, (packzero_size_t *)0) == PACKZERO_ERR_ARG,
          "pub_array_null_out", id);

    /* Writer entry points: a NULL context must never be dereferenced. */
    packzero_write_uint_slow((packzero_writer *)0, 1u);
    packzero_write_int_slow((packzero_writer *)0, -1);
    packzero_write_array_header_slow((packzero_writer *)0, 1);
    packzero_write_map_header_slow((packzero_writer *)0, 1);
#if PACKZERO_ENABLE_INT64
    packzero_write_u64((packzero_writer *)0, 0u, 1u);
    packzero_write_i64((packzero_writer *)0, 0, 1u);
#endif
#if PACKZERO_ENABLE_FLOAT
    packzero_write_float((packzero_writer *)0, 1.0);
#if PACKZERO_ENABLE_FLOAT64
    packzero_write_double((packzero_writer *)0, 1.0);
#endif
#endif
    check(1, "slow_writer_null_ctx_survived", id);

    /* Exhausted reader: the byte at pos == end must never be touched. */
    packzero_reader_init(&r, one, (packzero_size_t)sizeof(one));
    check(packzero_read_uint(&r, &u) == PACKZERO_OK, "slow_precondition_consume", id);
    check(packzero_reader_remaining(&r) == 0, "slow_precondition_empty", id);
    check(packzero_read_uint_slow(&r, &u) == PACKZERO_ERR_TRUNCATED, "slow_uint_exhausted", id);
    check(packzero_read_int_slow(&r, &i) == PACKZERO_ERR_TRUNCATED, "slow_int_exhausted", id);
    check(packzero_read_str_slow(&r, &p, &n) == PACKZERO_ERR_TRUNCATED, "slow_str_exhausted", id);
    check(packzero_read_bin_slow(&r, &p, &n) == PACKZERO_ERR_TRUNCATED, "slow_bin_exhausted", id);
    check(packzero_read_array_header_slow(&r, &n) == PACKZERO_ERR_TRUNCATED,
          "slow_array_exhausted", id);
    check(packzero_read_map_header_slow(&r, &n) == PACKZERO_ERR_TRUNCATED, "slow_map_exhausted", id);
    check(packzero_reader_error(&r) == PACKZERO_ERR_TRUNCATED, "slow_exhausted_latched", id);

    /* Zero-length reader over a NULL buffer. */
    packzero_reader_init(&r, (const void *)0, 0);
    check(packzero_read_uint_slow(&r, &u) == PACKZERO_ERR_TRUNCATED, "slow_uint_empty_reader", id);
    check(packzero_read_int_slow(&r, &i) == PACKZERO_ERR_TRUNCATED, "slow_int_empty_reader", id);
    check(packzero_read_str_slow(&r, &p, &n) == PACKZERO_ERR_TRUNCATED, "slow_str_empty_reader", id);
    check(packzero_read_bin_slow(&r, &p, &n) == PACKZERO_ERR_TRUNCATED, "slow_bin_empty_reader", id);
    check(packzero_read_array_header_slow(&r, &n) == PACKZERO_ERR_TRUNCATED,
          "slow_array_empty_reader", id);
    check(packzero_read_map_header_slow(&r, &n) == PACKZERO_ERR_TRUNCATED,
          "slow_map_empty_reader", id);
    check(packzero_skip(&r) == PACKZERO_ERR_TRUNCATED, "slow_skip_empty_reader", id);
    check(packzero_validate((const void *)0, 0) == PACKZERO_ERR_TRUNCATED, "validate_empty", id);

    /* A latched error must survive every subsequent public read. */
    packzero_reader_init(&r, one, (packzero_size_t)sizeof(one));
    check(packzero_read_str(&r, &p, &n) == PACKZERO_ERR_TYPE, "slow_latch_prime", id);
    check(packzero_read_uint(&r, &u) == PACKZERO_ERR_TYPE, "pub_uint_latched", id);
    check(packzero_read_int(&r, &i) == PACKZERO_ERR_TYPE, "pub_int_latched", id);
    check(packzero_read_str(&r, &p, &n) == PACKZERO_ERR_TYPE, "pub_str_latched", id);
    check(packzero_read_bin(&r, &p, &n) == PACKZERO_ERR_TYPE, "pub_bin_latched", id);
    check(packzero_read_array_header(&r, &n) == PACKZERO_ERR_TYPE, "pub_array_latched", id);
    check(packzero_read_map_header(&r, &n) == PACKZERO_ERR_TYPE, "pub_map_latched", id);

    /* Writer slow paths must respect the capacity and latch errors. */
    packzero_writer_init(&w, out, 1);
    packzero_write_uint_slow(&w, 0xFFFFFFFFu);
    check(packzero_writer_error(&w) == PACKZERO_ERR_NO_SPACE, "slow_writer_no_space", id);
    check(packzero_writer_size(&w) == 0, "slow_writer_no_bytes", id);
    packzero_write_array_header_slow(&w, 0xFFFFu);
    check(packzero_writer_size(&w) == 0, "slow_writer_still_frozen", id);

    printf("BRUTE,phase=exported_slow_paths,cases=%ld\n", (long)(id + 1));
}

static void phase_unaligned(void)
{
    unsigned char slab[MAX_MSG + 8];
    int c;
    size_t off;
    long id = 0;

    for (c = 0; c < g_corpus_count; c++) {
        for (off = 0; off < 8; off++) {
            memset(slab, 0x3C, sizeof(slab));
            memcpy(slab + off, g_corpus[c], g_corpus_len[c]);
            probe_all_readers(slab + off, g_corpus_len[c], id++);
        }
    }
    printf("BRUTE,phase=unaligned,cases=%ld\n", id);
}

static void phase_deep_nesting(void)
{
    size_t depth;
    long id = 0;
    static const size_t depths[] = { 1, 2, 3, 15, 16, 17, 255, 256, 257, 4095, 4096, 65535 };
    size_t d;
    unsigned char *big;

    for (d = 0; d < sizeof(depths) / sizeof(depths[0]); d++) {
        depth = depths[d];
        big = (unsigned char *)malloc(depth + 2);
        if (big == (unsigned char *)0) {
            printf("BRUTE_FATAL,out_of_memory\n");
            exit(3);
        }
        memset(big, 0x91, depth);   /* fixarray of one element, never closed */
        probe_all_readers(big, depth, id++);
        memset(big, 0x81, depth);   /* fixmap of one pair, never closed */
        probe_all_readers(big, depth, id++);
        memset(big, 0x90, depth);   /* fixarray of zero elements */
        probe_all_readers(big, depth, id++);
        memset(big, 0xC0, depth);   /* repeated nil messages */
        probe_all_readers(big, depth, id++);
        memset(big, 0x7F, depth);   /* repeated fixints */
        probe_drain(big, depth, id++);
        free(big);
    }

    /* Closed deep nesting must validate; the walker is iterative, so depth must
     * not consume stack.  Skipped when the configured size type cannot express
     * the length, because the caller would truncate it before the library sees it. */
    {
        unsigned long want = 200000UL;
        size_t n;
        if ((unsigned long)PACKZERO_SIZE_MAX < want + 1UL) {
            want = (unsigned long)PACKZERO_SIZE_MAX - 1UL;
        }
        n = (size_t)want;
        unsigned char *nest = (unsigned char *)malloc(n + 1);
        if (nest == (unsigned char *)0) {
            printf("BRUTE_FATAL,out_of_memory\n");
            exit(3);
        }
        memset(nest, 0x91, n);
        nest[n] = 0xC0;
        check(packzero_validate(nest, (packzero_size_t)(n + 1)) == PACKZERO_OK, "deep_nesting_valid", id);
        free(nest);
    }
    printf("BRUTE,phase=deep_nesting,cases=%ld\n", id);
}

static unsigned long g_rng = 0x12345678UL;

static unsigned long rng_next(void)
{
    g_rng ^= g_rng << 13;
    g_rng ^= g_rng >> 7;
    g_rng ^= g_rng << 17;
    return g_rng;
}

static void phase_random_structured(void)
{
    long iter;
    long id = 0;
    unsigned char msg[MAX_MSG];

    for (iter = 0; iter < 60000; iter++) {
        size_t len = (size_t)(rng_next() % 24);
        size_t k;
        for (k = 0; k < len; k++) {
            msg[k] = (unsigned char)(rng_next() & 0xFF);
        }
        probe_all_readers(msg, len, id++);
        if (len > 0 && (rng_next() & 3) == 0) {
            probe_drain(msg, len, id++);
        }
    }
    printf("BRUTE,phase=random_structured,cases=%ld\n", id);
}

static void phase_roundtrip_random(void)
{
    unsigned char buf[MAX_MSG];
    packzero_writer w;
    packzero_reader r;
    long iter;
    long id = 0;

    for (iter = 0; iter < 40000; iter++) {
        unsigned long kind = rng_next() % 8;
        packzero_size_t written;

        packzero_writer_init(&w, buf, (packzero_size_t)sizeof(buf));
        if (kind == 0) {
            packzero_u32 v = (packzero_u32)rng_next();
            packzero_write_uint(&w, v);
            written = packzero_writer_size(&w);
            packzero_reader_init(&r, buf, written);
            {
                packzero_u32 out = 0;
                check(packzero_read_uint(&r, &out) == PACKZERO_OK && out == v, "rt_uint", id);
            }
        } else if (kind == 1) {
            packzero_i32 v = (packzero_i32)rng_next();
            packzero_write_int(&w, v);
            written = packzero_writer_size(&w);
            packzero_reader_init(&r, buf, written);
            {
                packzero_i32 out = 0;
                check(packzero_read_int(&r, &out) == PACKZERO_OK && out == v, "rt_int", id);
            }
#if PACKZERO_ENABLE_INT64
        } else if (kind == 2) {
            packzero_u32 hi = (packzero_u32)rng_next();
            packzero_u32 lo = (packzero_u32)rng_next();
            packzero_write_u64(&w, hi, lo);
            written = packzero_writer_size(&w);
            packzero_reader_init(&r, buf, written);
            {
                packzero_u32 oh = 0;
                packzero_u32 ol = 0;
                check(packzero_read_u64(&r, &oh, &ol) == PACKZERO_OK && oh == hi && ol == lo,
                      "rt_u64", id);
            }
        } else if (kind == 3) {
            packzero_i32 hi = (packzero_i32)rng_next();
            packzero_u32 lo = (packzero_u32)rng_next();
            packzero_write_i64(&w, hi, lo);
            written = packzero_writer_size(&w);
            packzero_reader_init(&r, buf, written);
            {
                packzero_i32 oh = 0;
                packzero_u32 ol = 0;
                check(packzero_read_i64(&r, &oh, &ol) == PACKZERO_OK && oh == hi && ol == lo,
                      "rt_i64", id);
            }
#endif
#if PACKZERO_ENABLE_FLOAT64
        } else if (kind == 4) {
            double v = (double)(long)rng_next() / 7.0;
            packzero_write_double(&w, v);
            written = packzero_writer_size(&w);
            packzero_reader_init(&r, buf, written);
            {
                double out = 0.0;
                check(packzero_read_double(&r, &out) == PACKZERO_OK && out == v, "rt_double", id);
            }
#endif
        } else if (kind == 5 || kind == 4 || kind == 2 || kind == 3) {
            /* Feature disabled at build time: nothing to encode for this kind. */
            written = 0;
        } else if (kind == 5) {
            size_t n = (size_t)(rng_next() % 40);
            packzero_write_bin(&w, buf + sizeof(buf) - n, (packzero_size_t)n);
            written = packzero_writer_size(&w);
            check(packzero_writer_error(&w) == PACKZERO_OK, "rt_bin_encode", id);
            packzero_reader_init(&r, buf, written);
            {
                const packzero_u8 *p = (const packzero_u8 *)0;
                packzero_size_t got = 0;
                check(packzero_read_bin(&r, &p, &got) == PACKZERO_OK && got == (packzero_size_t)n,
                      "rt_bin", id);
            }
#if PACKZERO_ENABLE_TIMESTAMP
        } else if (kind == 6) {
            packzero_i32 sh = (packzero_i32)(rng_next() % 4) - 1;
            packzero_u32 sl = (packzero_u32)rng_next();
            packzero_u32 sn = (packzero_u32)(rng_next() % 1000000000UL);
            packzero_write_timestamp(&w, sh, sl, sn);
            written = packzero_writer_size(&w);
            if (packzero_writer_error(&w) == PACKZERO_OK) {
                packzero_i32 oh = 0;
                packzero_u32 ol = 0;
                packzero_u32 on = 0;
                packzero_reader_init(&r, buf, written);
                check(packzero_read_timestamp(&r, &oh, &ol, &on) == PACKZERO_OK &&
                          oh == sh && ol == sl && on == sn,
                      "rt_timestamp", id);
                check(on <= 999999999UL, "rt_timestamp_nsec", id);
            }
#endif
        } else {
            size_t n = (size_t)(rng_next() % 36);
            packzero_write_str(&w, buf + sizeof(buf) - n, (packzero_size_t)n);
            written = packzero_writer_size(&w);
            check(packzero_writer_error(&w) == PACKZERO_OK, "rt_str_encode", id);
            packzero_reader_init(&r, buf, written);
            {
                const packzero_u8 *p = (const packzero_u8 *)0;
                packzero_size_t got = 0;
                check(packzero_read_str(&r, &p, &got) == PACKZERO_OK && got == (packzero_size_t)n,
                      "rt_str", id);
            }
        }
        check(written == 0 || packzero_validate(buf, packzero_writer_size(&w)) == PACKZERO_OK ||
              packzero_writer_error(&w) != PACKZERO_OK,
              "rt_validate", id);
        id++;
    }
    printf("BRUTE,phase=roundtrip_random,cases=%ld\n", id);
}

#if PACKZERO_ENABLE_FLOAT
static void phase_special_floats(void)
{
    unsigned char buf[48];
    packzero_writer w;
    packzero_reader r;
    long id = 0;
    static const unsigned char patterns[][9] = {
        { 0xCB, 0x7F, 0xF8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 },  /* +Inf */
        { 0xCB, 0xFF, 0xF8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 },  /* -Inf */
        { 0xCB, 0x7F, 0xF8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01 },  /* NaN */
        { 0xCB, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 },  /* -0.0 */
        { 0xCA, 0x7F, 0xC0, 0x00, 0x00 },                          /* float32 +Inf */
        { 0xCA, 0x7F, 0xC0, 0x00, 0x01 },                          /* float32 NaN */
        { 0xCA, 0xFF, 0xFF, 0xFF, 0xFF },                          /* float32 -NaN */
        { 0xCB, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01 }   /* denormal */
    };
    size_t p;

    for (p = 0; p < sizeof(patterns) / sizeof(patterns[0]); p++) {
        size_t len = (patterns[p][0] == 0xCA) ? 5 : 9;
        probe_all_readers(patterns[p], len, id++);
        memcpy(buf, patterns[p], len);
        packzero_reader_init(&r, buf, (packzero_size_t)len);
        {
            double out = 0.0;
            int rc = packzero_read_double(&r, &out);
            check(known_code(rc), "float_double_code", id);
            if (rc == PACKZERO_OK) {
                /* Re-encoding a decoded special value must not trap or fail. */
                packzero_writer_init(&w, buf + 16, sizeof(buf) - 16);
                packzero_write_double(&w, out);
                check(packzero_writer_error(&w) == PACKZERO_OK, "float_double_rewrite", id);
            }
        }
        packzero_reader_init(&r, buf, (packzero_size_t)len);
        {
            float out = 0.0f;
            int rc = packzero_read_float(&r, &out);
            check(known_code(rc), "float_single_code", id);
            if (rc == PACKZERO_OK) {
                packzero_writer_init(&w, buf + 16, sizeof(buf) - 16);
                packzero_write_float(&w, (double)out);
                check(packzero_writer_error(&w) == PACKZERO_OK, "float_single_rewrite", id);
            }
        }
        id++;
    }
    printf("BRUTE,phase=special_floats,cases=%ld\n", id);
}
#endif

/**
 * Exhaustive three-byte prefix enumeration: all 16,777,216 prefixes are fed to
 * the full reader probe set.  Only runs in deep mode because of its cost.
 */
static void phase_exhaustive_prefix3(void)
{
    unsigned char msg[16];
    unsigned a;
    unsigned b;
    unsigned c;
    long id = 0;

    for (a = 0; a < 256; a++) {
        msg[0] = (unsigned char)a;
        for (b = 0; b < 256; b++) {
            msg[1] = (unsigned char)b;
            for (c = 0; c < 256; c++) {
                msg[2] = (unsigned char)c;
                probe_all_readers(msg, 3, id++);
            }
            msg[2] = 0xFF;
            msg[3] = 0xFF;
            msg[4] = 0xFF;
            msg[5] = 0xFF;
            probe_all_readers(msg, 6, id++);
        }
    }
    printf("BRUTE,phase=exhaustive_prefix3,cases=%ld\n", id);
}

/**
 * Structured hostile generator: a random length-bearing tag, a random length
 * field biased towards boundaries, and a random short payload.
 */
static void phase_random_long(long iters)
{
    unsigned char msg[MAX_MSG];
    static const unsigned char len_tags[] = { 0xC4, 0xC5, 0xC6, 0xD9, 0xDA, 0xDB,
                                              0xDC, 0xDD, 0xDE, 0xDF, 0xC7, 0xC8, 0xC9 };
    static const unsigned char len_width[] = { 1, 2, 4, 1, 2, 4, 2, 4, 2, 4, 2, 4, 4 };
    long iter;
    long id = 0;

    for (iter = 0; iter < iters; iter++) {
        unsigned long pick = rng_next() % (unsigned long)(sizeof(len_tags) / sizeof(len_tags[0]));
        unsigned long width = len_width[pick];
        unsigned long bias = rng_next() % 8;
        unsigned long value;
        size_t len = 1;
        size_t k;
        size_t payload;

        switch (bias) {
        case 0: value = 0xFFFFFFFFUL; break;
        case 1: value = 0x00010000UL; break;
        case 2: value = 0x00000100UL; break;
        case 3: value = rng_next() % 8UL; break;
        case 4: value = (unsigned long)(MAX_MSG - 8) + (rng_next() % 16UL); break;
        case 5: value = 0x7FFFFFFFUL; break;
        case 6: value = rng_next(); break;
        default: value = rng_next() % 64UL; break;
        }
        if (width == 1) {
            value &= 0xFFUL;
        } else if (width == 2) {
            value &= 0xFFFFUL;
        }

        msg[0] = len_tags[pick];
        for (k = 0; k < width; k++) {
            msg[len++] = (unsigned char)((value >> (8 * (width - 1 - k))) & 0xFFUL);
        }
        if (len_tags[pick] >= 0xC7 && len_tags[pick] <= 0xC9) {
            msg[len++] = (unsigned char)(rng_next() & 0xFFUL);
        }
        payload = (size_t)(rng_next() % 24UL);
        for (k = 0; k < payload && len + k < MAX_MSG; k++) {
            msg[len + k] = (unsigned char)(rng_next() & 0xFFUL);
        }
        len += k;
        probe_all_readers(msg, len, id++);
        if ((rng_next() & 7) == 0) {
            probe_drain(msg, len, id++);
        }
    }
    printf("BRUTE,phase=random_long,iters=%ld,cases=%ld\n", iters, id);
}

/**
 * Two-message concatenation fuzz: every corpus message glued to every other
 * one at a few offsets, checking that trailing bytes never change the verdict
 * for the leading message.
 */
static void phase_concatenation(void)
{
    unsigned char msg[MAX_MSG * 2];
    int a;
    int b;
    long id = 0;

    for (a = 0; a < g_corpus_count; a++) {
        for (b = 0; b < g_corpus_count; b += 7) {
            size_t total = g_corpus_len[a] + g_corpus_len[b];
            if (total > sizeof(msg)) {
                continue;
            }
            memcpy(msg, g_corpus[a], g_corpus_len[a]);
            memcpy(msg + g_corpus_len[a], g_corpus[b], g_corpus_len[b]);
            probe_all_readers(msg, total, id++);
            probe_drain(msg, total, id++);
        }
    }
    printf("BRUTE,phase=concatenation,cases=%ld\n", id);
}

int main(int argc, char **argv)
{
    int deep = 0;
    int i;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--deep") == 0) {
            deep = 1;
        }
    }

    printf("BRUTE,start,version=%d.%d.%d,mode=%s\n", PACKZERO_VERSION_MAJOR, PACKZERO_VERSION_MINOR,
           PACKZERO_VERSION_PATCH, deep ? "deep" : "standard");
    printf("BRUTE,sizeof_writer=%u,sizeof_reader=%u\n", (unsigned)sizeof(packzero_writer),
           (unsigned)sizeof(packzero_reader));

    build_corpus();
    phase_writer_boundary();
#if PACKZERO_ENABLE_FLOAT
    phase_special_floats();
#endif
    phase_huge_lengths();
    phase_size_domain();
    phase_exported_slow_paths();
    phase_unaligned();
    phase_deep_nesting();
    phase_truncation();
    phase_concatenation();
    phase_roundtrip_random();
    phase_random_structured();
    phase_exhaustive_prefix();
    phase_bitflip();
    if (deep) {
        phase_exhaustive_prefix3();
        phase_random_long(3000000);
    } else {
        phase_random_long(200000);
    }

    printf("BRUTE,corpus=%d,total_checks=%ld,failures=%ld\n", g_corpus_count, g_cases, g_failures);
    printf("BRUTE_RESULT,%s\n", g_failures == 0 ? "PASS" : "FAIL");
    return g_failures == 0 ? 0 : 1;
}
