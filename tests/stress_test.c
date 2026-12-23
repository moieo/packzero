/**
 * @file stress_test.c
 * @brief Host-side stress, throughput and zero-allocation verification for packzero.
 *
 * This test is intended for desktop verification only. It uses static storage so the
 * measured library calls never touch the heap; malloc/calloc/realloc are wrapped by the
 * build to prove that property at link time.
 */
#include "packzero.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define STRESS_PAYLOAD_SIZE (1024u * 1024u)
#define STRESS_ARRAY_COUNT 200000u
#define STRESS_NEST_DEPTH 200000u
#define STRESS_FUZZ_BYTES 2000000u

static unsigned char g_big_payload[STRESS_PAYLOAD_SIZE];
static unsigned char g_big_wire[STRESS_PAYLOAD_SIZE + 64u];
static unsigned char g_array_wire[STRESS_ARRAY_COUNT * 5u + 64u];
static unsigned char g_nest_wire[STRESS_NEST_DEPTH + 64u];
static unsigned char g_fuzz_chunk[256];
static int32_t g_values[STRESS_ARRAY_COUNT];

static unsigned long g_alloc_calls = 0u;
static unsigned long g_alloc_bytes = 0u;

void *__real_malloc(size_t size);
void *__real_calloc(size_t count, size_t size);
void *__real_realloc(void *ptr, size_t size);
void __real_free(void *ptr);

void *__wrap_malloc(size_t size)
{
    g_alloc_calls++;
    g_alloc_bytes += (unsigned long)size;
    return __real_malloc(size);
}

void *__wrap_calloc(size_t count, size_t size)
{
    g_alloc_calls++;
    g_alloc_bytes += (unsigned long)(count * size);
    return __real_calloc(count, size);
}

void *__wrap_realloc(void *ptr, size_t size)
{
    g_alloc_calls++;
    g_alloc_bytes += (unsigned long)size;
    return __real_realloc(ptr, size);
}

void __wrap_free(void *ptr)
{
    __real_free(ptr);
}

static double now_seconds(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static int fail(const char *what)
{
    printf("STRESS_FAIL,%s\n", what);
    return 1;
}

static int test_big_bin(void)
{
    packzero_writer w;
    packzero_reader r;
    const packzero_u8 *view;
    packzero_size_t view_len;
    size_t i;
    size_t iter;
    double t0;
    double dt;
    int ok;

    for (i = 0; i < STRESS_PAYLOAD_SIZE; i++) {
        g_big_payload[i] = (unsigned char)((i * 31u + (i >> 8)) & 0xFFu);
    }

    packzero_writer_init(&w, g_big_wire, (packzero_size_t)sizeof(g_big_wire));
    packzero_write_bin(&w, g_big_payload, (packzero_size_t)STRESS_PAYLOAD_SIZE);
    if (packzero_writer_error(&w) != PACKZERO_OK ||
        packzero_writer_size(&w) != (packzero_size_t)(STRESS_PAYLOAD_SIZE + 5u)) {
        return fail("big_bin_encode");
    }

    packzero_reader_init(&r, g_big_wire, packzero_writer_size(&w));
    if (packzero_peek_type(&r) != PACKZERO_TYPE_BIN) return fail("big_bin_peek");
    ok = packzero_read_bin(&r, &view, &view_len) == PACKZERO_OK;
    if (!ok || view_len != (packzero_size_t)STRESS_PAYLOAD_SIZE ||
        view != g_big_wire + 5 || memcmp(view, g_big_payload, STRESS_PAYLOAD_SIZE) != 0 ||
        packzero_reader_remaining(&r) != 0) {
        return fail("big_bin_decode_zero_copy");
    }
    if (packzero_validate(g_big_wire, packzero_writer_size(&w)) != PACKZERO_OK) {
        return fail("big_bin_validate");
    }
    packzero_reader_init(&r, g_big_wire, packzero_writer_size(&w));
    if (packzero_skip(&r) != PACKZERO_OK || packzero_reader_remaining(&r) != 0) {
        return fail("big_bin_skip");
    }

    t0 = now_seconds();
    for (iter = 0; iter < 32u; iter++) {
        packzero_writer_init(&w, g_big_wire, (packzero_size_t)sizeof(g_big_wire));
        packzero_write_bin(&w, g_big_payload, (packzero_size_t)STRESS_PAYLOAD_SIZE);
        if (packzero_writer_error(&w) != PACKZERO_OK) return fail("big_bin_encode_loop");
    }
    dt = now_seconds() - t0;
    printf("STRESS,bin_1MiB_encode,bytes=%u,iterations=32,mb_per_sec=%.1f\n",
           (unsigned)STRESS_PAYLOAD_SIZE, (double)STRESS_PAYLOAD_SIZE * 32.0 / dt / 1e6);

    t0 = now_seconds();
    for (iter = 0; iter < 200000u; iter++) {
        packzero_reader_init(&r, g_big_wire, (packzero_size_t)(STRESS_PAYLOAD_SIZE + 5u));
        if (packzero_read_bin(&r, &view, &view_len) != PACKZERO_OK) return fail("big_bin_decode_loop");
    }
    dt = now_seconds() - t0;
    printf("STRESS,bin_1MiB_decode_zero_copy,bytes=%u,iterations=200000,ns_per_op=%.2f\n",
           (unsigned)STRESS_PAYLOAD_SIZE, dt * 1e9 / 200000.0);

    t0 = now_seconds();
    for (iter = 0; iter < 200000u; iter++) {
        if (packzero_validate(g_big_wire, (packzero_size_t)(STRESS_PAYLOAD_SIZE + 5u)) != PACKZERO_OK) {
            return fail("big_bin_validate_loop");
        }
    }
    dt = now_seconds() - t0;
    printf("STRESS,bin_1MiB_validate,bytes=%u,iterations=200000,ns_per_op=%.2f\n",
           (unsigned)STRESS_PAYLOAD_SIZE, dt * 1e9 / 200000.0);

    t0 = now_seconds();
    for (iter = 0; iter < 200000u; iter++) {
        packzero_reader_init(&r, g_big_wire, (packzero_size_t)(STRESS_PAYLOAD_SIZE + 5u));
        if (packzero_skip(&r) != PACKZERO_OK) return fail("big_bin_skip_loop");
    }
    dt = now_seconds() - t0;
    printf("STRESS,bin_1MiB_skip,bytes=%u,iterations=200000,ns_per_op=%.2f\n",
           (unsigned)STRESS_PAYLOAD_SIZE, dt * 1e9 / 200000.0);
    return 0;
}

static int test_large_array(void)
{
    packzero_writer w;
    packzero_reader r;
    packzero_size_t count;
    packzero_size_t i;
    size_t iter;
    size_t wire_len;
    double t0;
    double dt;
    int32_t got;

    for (i = 0; i < STRESS_ARRAY_COUNT; i++) {
        g_values[i] = (int32_t)i - (int32_t)(STRESS_ARRAY_COUNT / 2u);
    }

    packzero_writer_init(&w, g_array_wire, (packzero_size_t)sizeof(g_array_wire));
    packzero_write_array_header(&w, (packzero_size_t)STRESS_ARRAY_COUNT);
    for (i = 0; i < STRESS_ARRAY_COUNT; i++) packzero_write_int(&w, g_values[i]);
    if (packzero_writer_error(&w) != PACKZERO_OK) return fail("large_array_encode");
    wire_len = (size_t)packzero_writer_size(&w);

    packzero_reader_init(&r, g_array_wire, (packzero_size_t)wire_len);
    if (packzero_read_array_header(&r, &count) != PACKZERO_OK || count != STRESS_ARRAY_COUNT) {
        return fail("large_array_header");
    }
    for (i = 0; i < STRESS_ARRAY_COUNT; i++) {
        if (packzero_read_int(&r, &got) != PACKZERO_OK || got != g_values[i]) {
            return fail("large_array_decode");
        }
    }
    if (packzero_reader_remaining(&r) != 0) return fail("large_array_trailing");
    if (packzero_validate(g_array_wire, (packzero_size_t)wire_len) != PACKZERO_OK) {
        return fail("large_array_validate");
    }
    packzero_reader_init(&r, g_array_wire, (packzero_size_t)wire_len);
    if (packzero_skip(&r) != PACKZERO_OK || packzero_reader_remaining(&r) != 0) {
        return fail("large_array_skip");
    }
    printf("STRESS,array_200k_wire_bytes=%lu\n", (unsigned long)wire_len);

    t0 = now_seconds();
    for (iter = 0; iter < 16u; iter++) {
        packzero_writer_init(&w, g_array_wire, (packzero_size_t)sizeof(g_array_wire));
        packzero_write_array_header(&w, (packzero_size_t)STRESS_ARRAY_COUNT);
        for (i = 0; i < STRESS_ARRAY_COUNT; i++) packzero_write_int(&w, g_values[i]);
        if (packzero_writer_error(&w) != PACKZERO_OK) return fail("large_array_encode_loop");
    }
    dt = now_seconds() - t0;
    printf("STRESS,array_200k_encode_ints,iterations=16,melem_per_sec=%.1f\n",
           (double)STRESS_ARRAY_COUNT * 16.0 / dt / 1e6);

    t0 = now_seconds();
    for (iter = 0; iter < 32u; iter++) {
        packzero_reader_init(&r, g_array_wire, (packzero_size_t)wire_len);
        if (packzero_read_array_header(&r, &count) != PACKZERO_OK) return fail("large_array_decode_loop");
        for (i = 0; i < STRESS_ARRAY_COUNT; i++) {
            if (packzero_read_int(&r, &got) != PACKZERO_OK) return fail("large_array_decode_loop");
        }
    }
    dt = now_seconds() - t0;
    printf("STRESS,array_200k_decode_ints,iterations=32,melem_per_sec=%.1f\n",
           (double)STRESS_ARRAY_COUNT * 32.0 / dt / 1e6);

    t0 = now_seconds();
    for (iter = 0; iter < 32u; iter++) {
        if (packzero_validate(g_array_wire, (packzero_size_t)wire_len) != PACKZERO_OK) {
            return fail("large_array_validate_loop");
        }
    }
    dt = now_seconds() - t0;
    printf("STRESS,array_200k_validate,iterations=32,melem_per_sec=%.1f\n",
           (double)STRESS_ARRAY_COUNT * 32.0 / dt / 1e6);

    t0 = now_seconds();
    for (iter = 0; iter < 32u; iter++) {
        packzero_reader_init(&r, g_array_wire, (packzero_size_t)wire_len);
        if (packzero_skip(&r) != PACKZERO_OK) return fail("large_array_skip_loop");
    }
    dt = now_seconds() - t0;
    printf("STRESS,array_200k_skip,iterations=32,melem_per_sec=%.1f\n",
           (double)STRESS_ARRAY_COUNT * 32.0 / dt / 1e6);
    return 0;
}

static int test_deep_nesting(void)
{
    packzero_writer w;
    packzero_reader r;
    packzero_size_t i;
    size_t wire_len;

    packzero_writer_init(&w, g_nest_wire, (packzero_size_t)sizeof(g_nest_wire));
    for (i = 0; i < STRESS_NEST_DEPTH; i++) packzero_write_array_header(&w, 1);
    packzero_write_nil(&w);
    if (packzero_writer_error(&w) != PACKZERO_OK) return fail("nest_encode");
    wire_len = (size_t)packzero_writer_size(&w);
    if (packzero_validate(g_nest_wire, (packzero_size_t)wire_len) != PACKZERO_OK) {
        return fail("nest_validate");
    }
    packzero_reader_init(&r, g_nest_wire, (packzero_size_t)wire_len);
    if (packzero_skip(&r) != PACKZERO_OK || packzero_reader_remaining(&r) != 0) {
        return fail("nest_skip");
    }
    printf("STRESS,nested_arrays_depth=%u,wire_bytes=%lu,validate_ok=1,skip_ok=1\n",
           (unsigned)STRESS_NEST_DEPTH, (unsigned long)wire_len);
    return 0;
}

static uint32_t fuzz_next(uint32_t *state)
{
    *state ^= *state << 13;
    *state ^= *state >> 17;
    *state ^= *state << 5;
    return *state;
}

static int test_fuzz(void)
{
    uint32_t state = 0xC0FFEE42u;
    size_t done = 0u;
    size_t i;
    size_t valid_count = 0u;
    size_t chunk_no = 0u;

    while (done < STRESS_FUZZ_BYTES) {
        size_t len = sizeof(g_fuzz_chunk);
        if ((chunk_no & 1u) == 0u) {
            for (i = 0; i < len; i++) g_fuzz_chunk[i] = (unsigned char)(fuzz_next(&state) >> 24);
        } else {
            packzero_writer w;
            packzero_size_t items = (packzero_size_t)(1u + (fuzz_next(&state) % 12u));
            packzero_size_t k;
            packzero_writer_init(&w, g_fuzz_chunk, (packzero_size_t)sizeof(g_fuzz_chunk));
            packzero_write_array_header(&w, items);
            for (k = 0; k < items; k++) {
                uint32_t pick = fuzz_next(&state) % 6u;
                if (pick == 0u) packzero_write_nil(&w);
                else if (pick == 1u) packzero_write_bool(&w, (int)(fuzz_next(&state) & 1u));
                else if (pick == 2u) packzero_write_int(&w, (packzero_i32)(fuzz_next(&state) % 2001u) - 1000);
                else if (pick == 3u) packzero_write_uint(&w, fuzz_next(&state));
                else if (pick == 4u) packzero_write_cstr(&w, "mcu");
                else packzero_write_bin(&w, g_fuzz_chunk, 8);
            }
            if (packzero_writer_error(&w) != PACKZERO_OK) return fail("fuzz_encode_valid");
            len = (size_t)packzero_writer_size(&w);
        }

        if (packzero_validate(g_fuzz_chunk, (packzero_size_t)len) == PACKZERO_OK) {
            packzero_reader r;
            valid_count++;
            packzero_reader_init(&r, g_fuzz_chunk, (packzero_size_t)len);
            if (packzero_skip(&r) != PACKZERO_OK || packzero_reader_remaining(&r) != 0) {
                return fail("fuzz_skip_valid");
            }
        } else if ((chunk_no & 1u) != 0u) {
            return fail("fuzz_generated_valid_rejected");
        }
        done += len;
        chunk_no++;
    }
    printf("STRESS,fuzz_chunks=%lu,fuzz_bytes=%lu,valid_chunks=%lu,crashes=0\n",
           (unsigned long)chunk_no, (unsigned long)done, (unsigned long)valid_count);
    return 0;
}

static int test_zero_alloc(void)
{
    packzero_writer w;
    packzero_reader r;
    unsigned char buf[256];
    unsigned long calls_before;
    unsigned long bytes_before;
    int i;

    calls_before = g_alloc_calls;
    bytes_before = g_alloc_bytes;
    for (i = 0; i < 100000; i++) {
        packzero_size_t len;
        packzero_size_t count;
        packzero_u32 id;
        const packzero_u8 *key;
        const packzero_u8 *p;
        packzero_size_t key_len;
        packzero_size_t n;
        packzero_writer_init(&w, buf, (packzero_size_t)sizeof(buf));
        packzero_write_map_header(&w, 2);
        packzero_write_cstr(&w, "id");
        packzero_write_uint(&w, (packzero_u32)i);
        packzero_write_cstr(&w, "blob");
        packzero_write_bin(&w, g_big_payload, 64);
        if (packzero_writer_error(&w) != PACKZERO_OK) return fail("zero_alloc_encode");
        len = packzero_writer_size(&w);
        packzero_reader_init(&r, buf, len);
        if (packzero_read_map_header(&r, &count) != PACKZERO_OK || count != 2) return fail("zero_alloc_map");
        if (packzero_read_str(&r, &key, &key_len) != PACKZERO_OK || key_len != 2 || memcmp(key, "id", 2) != 0) {
            return fail("zero_alloc_key1");
        }
        if (packzero_read_uint(&r, &id) != PACKZERO_OK || id != (packzero_u32)i) return fail("zero_alloc_id");
        if (packzero_read_str(&r, &key, &key_len) != PACKZERO_OK || key_len != 4 || memcmp(key, "blob", 4) != 0) {
            return fail("zero_alloc_key2");
        }
        if (packzero_read_bin(&r, &p, &n) != PACKZERO_OK || n != 64 || memcmp(p, g_big_payload, 64) != 0) {
            return fail("zero_alloc_blob");
        }
        if (packzero_reader_remaining(&r) != 0) return fail("zero_alloc_trailing");
    }
    if (g_alloc_calls != calls_before || g_alloc_bytes != bytes_before) {
        return fail("zero_alloc_violated");
    }
    printf("STRESS,zero_alloc_iterations=100000,alloc_calls=%lu,alloc_bytes=%lu\n",
           g_alloc_calls - calls_before, g_alloc_bytes - bytes_before);
    return 0;
}

int main(void)
{
    int failures = 0;
    failures += test_big_bin();
    failures += test_large_array();
    failures += test_deep_nesting();
    failures += test_fuzz();
    failures += test_zero_alloc();
    if (failures == 0) {
        printf("STRESS_RESULT,PASS\n");
        return 0;
    }
    printf("STRESS_RESULT,FAIL,failures=%d\n", failures);
    return 1;
}