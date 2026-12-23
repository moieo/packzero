#define _POSIX_C_SOURCE 199309L
#include "packzero.h"
#include "mpack.h"
#include "cmp.h"
#include "cwpack.h"
#include "msgpack.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>

typedef struct telemetry_s {
    uint32_t seq;
    int32_t temp;
    uint32_t pressure;
    int online;
    float humidity;
    double ratio;
    const char *device;
    uint32_t device_len;
    const char *fw;
    uint32_t fw_len;
    uint32_t tags[3];
    uint8_t raw[16];
} telemetry_t;

typedef struct decoded_s {
    uint32_t seq;
    int32_t temp;
    uint32_t pressure;
    int online;
    float humidity;
    double ratio;
    char device[24];
    uint32_t device_len;
    char fw[16];
    uint32_t fw_len;
    uint32_t tags[3];
    uint8_t raw[16];
    int fields;
} decoded_t;

typedef int (*tele_encode_fn)(const telemetry_t *, unsigned char *, size_t, size_t *);
typedef int (*tele_decode_fn)(const unsigned char *, size_t, decoded_t *);
typedef int (*ints_encode_fn)(const int32_t *, unsigned char *, size_t, size_t *);
typedef int (*ints_decode_fn)(const unsigned char *, size_t, int32_t *);
typedef int (*bin_encode_fn)(const uint8_t *, size_t, unsigned char *, size_t, size_t *);
typedef int (*bin_decode_fn)(const unsigned char *, size_t, uint8_t *, size_t, size_t *);

static unsigned long alloc_malloc = 0;
static unsigned long alloc_calloc = 0;
static unsigned long alloc_realloc = 0;
static unsigned long alloc_free = 0;
static volatile uint32_t bench_sink = 0;

void *__real_malloc(size_t size);
void *__real_calloc(size_t count, size_t size);
void *__real_realloc(void *ptr, size_t size);
void __real_free(void *ptr);

void *__wrap_malloc(size_t size)
{
    alloc_malloc++;
    return __real_malloc(size);
}

void *__wrap_calloc(size_t count, size_t size)
{
    alloc_calloc++;
    return __real_calloc(count, size);
}

void *__wrap_realloc(void *ptr, size_t size)
{
    alloc_realloc++;
    return __real_realloc(ptr, size);
}

void __wrap_free(void *ptr)
{
    alloc_free++;
    __real_free(ptr);
}

static unsigned long alloc_total(void)
{
    return alloc_malloc + alloc_calloc + alloc_realloc + alloc_free;
}

static void alloc_reset(void)
{
    alloc_malloc = 0;
    alloc_calloc = 0;
    alloc_realloc = 0;
    alloc_free = 0;
}

static int key_is(const char *key, size_t key_len, const char *lit, size_t lit_len)
{
    return key_len == lit_len && memcmp(key, lit, lit_len) == 0;
}

static int copy_text(const uint8_t *src, size_t len, char *dst, size_t cap, uint32_t *out_len)
{
    if (len >= cap) {
        return 0;
    }
    memcpy(dst, src, len);
    dst[len] = '\0';
    *out_len = (uint32_t)len;
    return 1;
}

static int decoded_equal(const decoded_t *d, const telemetry_t *t)
{
    return d->fields == 10 &&
           d->seq == t->seq &&
           d->temp == t->temp &&
           d->pressure == t->pressure &&
           d->online == t->online &&
           d->humidity == t->humidity &&
           d->ratio == t->ratio &&
           d->device_len == t->device_len &&
           memcmp(d->device, t->device, t->device_len) == 0 &&
           d->device[d->device_len] == '\0' &&
           d->fw_len == t->fw_len &&
           memcmp(d->fw, t->fw, t->fw_len) == 0 &&
           d->fw[d->fw_len] == '\0' &&
           d->tags[0] == t->tags[0] &&
           d->tags[1] == t->tags[1] &&
           d->tags[2] == t->tags[2] &&
           memcmp(d->raw, t->raw, 16) == 0;
}

static void decoded_clear(decoded_t *d)
{
    memset(d, 0, sizeof(*d));
}

static void make_telemetry(telemetry_t *t)
{
    int i;
    t->seq = 0x1A2B3C4DUL;
    t->temp = -1250;
    t->pressure = 101325UL;
    t->online = 1;
    t->humidity = 56.25f;
    t->ratio = 0.123456789012345;
    t->device = "node-7f3a";
    t->device_len = 9;
    t->fw = "2.4.1";
    t->fw_len = 5;
    t->tags[0] = 12;
    t->tags[1] = 34567;
    t->tags[2] = 0xFFFFFFFFUL;
    for (i = 0; i < 16; i++) {
        t->raw[i] = (uint8_t)(i * 17 + 3);
    }
}

static int enc_mcu(const telemetry_t *t, unsigned char *out, size_t cap, size_t *out_len)
{
    packzero_writer w;
    packzero_writer_init(&w, out, (packzero_size_t)cap);
    packzero_write_map_header(&w, 10);
    packzero_write_str(&w, "seq", 3); packzero_write_uint(&w, t->seq);
    packzero_write_str(&w, "temp", 4); packzero_write_int(&w, t->temp);
    packzero_write_str(&w, "press", 5); packzero_write_uint(&w, t->pressure);
    packzero_write_str(&w, "online", 6); packzero_write_bool(&w, t->online);
    packzero_write_str(&w, "hum", 3); packzero_write_float(&w, t->humidity);
    packzero_write_str(&w, "ratio", 5); packzero_write_double(&w, t->ratio);
    packzero_write_str(&w, "dev", 3); packzero_write_str(&w, t->device, (packzero_size_t)t->device_len);
    packzero_write_str(&w, "fw", 2); packzero_write_str(&w, t->fw, (packzero_size_t)t->fw_len);
    packzero_write_str(&w, "tags", 4); packzero_write_array_header(&w, 3);
    packzero_write_uint(&w, t->tags[0]); packzero_write_uint(&w, t->tags[1]); packzero_write_uint(&w, t->tags[2]);
    packzero_write_str(&w, "raw", 3); packzero_write_bin(&w, t->raw, 16);
    *out_len = (size_t)packzero_writer_size(&w);
    return packzero_writer_error(&w) == PACKZERO_OK;
}

static int dec_mcu(const unsigned char *in, size_t len, decoded_t *d)
{
    packzero_reader r;
    packzero_size_t count;
    packzero_size_t i;
    const uint8_t *key;
    const uint8_t *data;
    packzero_size_t key_len;
    packzero_size_t data_len;
    packzero_u32 u;
    packzero_i32 s;

    packzero_reader_init(&r, in, (packzero_size_t)len);
    if (packzero_read_map_header(&r, &count) != PACKZERO_OK || count != 10) {
        return 0;
    }
    for (i = 0; i < count; i++) {
        if (packzero_read_str(&r, &key, &key_len) != PACKZERO_OK) {
            return 0;
        }
        if (key_is((const char *)key, key_len, "seq", 3)) {
            if (packzero_read_uint(&r, &u) != PACKZERO_OK) return 0;
            d->seq = u;
        } else if (key_is((const char *)key, key_len, "temp", 4)) {
            if (packzero_read_int(&r, &s) != PACKZERO_OK) return 0;
            d->temp = s;
        } else if (key_is((const char *)key, key_len, "press", 5)) {
            if (packzero_read_uint(&r, &u) != PACKZERO_OK) return 0;
            d->pressure = u;
        } else if (key_is((const char *)key, key_len, "online", 6)) {
            if (packzero_read_bool(&r, &d->online) != PACKZERO_OK) return 0;
        } else if (key_is((const char *)key, key_len, "hum", 3)) {
            if (packzero_read_float(&r, &d->humidity) != PACKZERO_OK) return 0;
        } else if (key_is((const char *)key, key_len, "ratio", 5)) {
            if (packzero_read_double(&r, &d->ratio) != PACKZERO_OK) return 0;
        } else if (key_is((const char *)key, key_len, "dev", 3)) {
            if (packzero_read_str(&r, &data, &data_len) != PACKZERO_OK ||
                !copy_text(data, data_len, d->device, sizeof(d->device), &d->device_len)) return 0;
        } else if (key_is((const char *)key, key_len, "fw", 2)) {
            if (packzero_read_str(&r, &data, &data_len) != PACKZERO_OK ||
                !copy_text(data, data_len, d->fw, sizeof(d->fw), &d->fw_len)) return 0;
        } else if (key_is((const char *)key, key_len, "tags", 4)) {
            packzero_size_t n;
            packzero_size_t j;
            if (packzero_read_array_header(&r, &n) != PACKZERO_OK || n != 3) return 0;
            for (j = 0; j < 3; j++) {
                if (packzero_read_uint(&r, &u) != PACKZERO_OK) return 0;
                d->tags[j] = u;
            }
        } else if (key_is((const char *)key, key_len, "raw", 3)) {
            if (packzero_read_bin(&r, &data, &data_len) != PACKZERO_OK || data_len != 16) return 0;
            memcpy(d->raw, data, 16);
        } else {
            return 0;
        }
        d->fields++;
    }
    return packzero_reader_error(&r) == PACKZERO_OK && packzero_reader_remaining(&r) == 0;
}

typedef struct cmp_mem_s {
    unsigned char *out;
    size_t cap;
    size_t pos;
    const unsigned char *in;
    size_t len;
} cmp_mem_t;

static bool cmp_read_cb(cmp_ctx_t *ctx, void *data, size_t limit)
{
    cmp_mem_t *m = (cmp_mem_t *)ctx->buf;
    if (limit > m->len - m->pos) {
        return false;
    }
    memcpy(data, m->in + m->pos, limit);
    m->pos += limit;
    return true;
}

static size_t cmp_write_cb(cmp_ctx_t *ctx, const void *data, size_t limit)
{
    cmp_mem_t *m = (cmp_mem_t *)ctx->buf;
    if (limit > m->cap - m->pos) {
        return 0;
    }
    memcpy(m->out + m->pos, data, limit);
    m->pos += limit;
    return limit;
}

static int enc_cmp(const telemetry_t *t, unsigned char *out, size_t cap, size_t *out_len)
{
    cmp_ctx_t ctx;
    cmp_mem_t m;
    int ok;
    m.out = out; m.cap = cap; m.pos = 0; m.in = NULL; m.len = 0;
    cmp_init(&ctx, &m, cmp_read_cb, NULL, cmp_write_cb);
    ok = 1;
    ok = ok && cmp_write_map(&ctx, 10);
    ok = ok && cmp_write_str(&ctx, "seq", 3) && cmp_write_uinteger(&ctx, t->seq);
    ok = ok && cmp_write_str(&ctx, "temp", 4) && cmp_write_integer(&ctx, t->temp);
    ok = ok && cmp_write_str(&ctx, "press", 5) && cmp_write_uinteger(&ctx, t->pressure);
    ok = ok && cmp_write_str(&ctx, "online", 6) && cmp_write_bool(&ctx, t->online != 0);
    ok = ok && cmp_write_str(&ctx, "hum", 3) && cmp_write_float(&ctx, t->humidity);
    ok = ok && cmp_write_str(&ctx, "ratio", 5) && cmp_write_double(&ctx, t->ratio);
    ok = ok && cmp_write_str(&ctx, "dev", 3) && cmp_write_str(&ctx, t->device, t->device_len);
    ok = ok && cmp_write_str(&ctx, "fw", 2) && cmp_write_str(&ctx, t->fw, t->fw_len);
    ok = ok && cmp_write_str(&ctx, "tags", 4) && cmp_write_array(&ctx, 3);
    ok = ok && cmp_write_uinteger(&ctx, t->tags[0]);
    ok = ok && cmp_write_uinteger(&ctx, t->tags[1]);
    ok = ok && cmp_write_uinteger(&ctx, t->tags[2]);
    ok = ok && cmp_write_str(&ctx, "raw", 3) && cmp_write_bin(&ctx, t->raw, 16);
    *out_len = m.pos;
    return ok;
}

static int dec_cmp(const unsigned char *in, size_t len, decoded_t *d)
{
    cmp_ctx_t ctx;
    cmp_mem_t m;
    uint32_t count;
    uint32_t i;
    char key[32];
    uint32_t key_len;

    m.out = NULL; m.cap = 0; m.pos = 0; m.in = in; m.len = len;
    cmp_init(&ctx, &m, cmp_read_cb, NULL, NULL);
    if (!cmp_read_map(&ctx, &count) || count != 10) {
        return 0;
    }
    for (i = 0; i < count; i++) {
        key_len = (uint32_t)sizeof(key);
        if (!cmp_read_str(&ctx, key, &key_len)) {
            return 0;
        }
        if (key_is(key, key_len, "seq", 3)) {
            if (!cmp_read_uint(&ctx, &d->seq)) return 0;
        } else if (key_is(key, key_len, "temp", 4)) {
            if (!cmp_read_int(&ctx, &d->temp)) return 0;
        } else if (key_is(key, key_len, "press", 5)) {
            if (!cmp_read_uint(&ctx, &d->pressure)) return 0;
        } else if (key_is(key, key_len, "online", 6)) {
            bool b;
            if (!cmp_read_bool(&ctx, &b)) return 0;
            d->online = b ? 1 : 0;
        } else if (key_is(key, key_len, "hum", 3)) {
            if (!cmp_read_float(&ctx, &d->humidity)) return 0;
        } else if (key_is(key, key_len, "ratio", 5)) {
            if (!cmp_read_double(&ctx, &d->ratio)) return 0;
        } else if (key_is(key, key_len, "dev", 3)) {
            key_len = (uint32_t)sizeof(d->device);
            if (!cmp_read_str(&ctx, d->device, &key_len)) return 0;
            d->device_len = key_len;
        } else if (key_is(key, key_len, "fw", 2)) {
            key_len = (uint32_t)sizeof(d->fw);
            if (!cmp_read_str(&ctx, d->fw, &key_len)) return 0;
            d->fw_len = key_len;
        } else if (key_is(key, key_len, "tags", 4)) {
            uint32_t n;
            uint32_t j;
            if (!cmp_read_array(&ctx, &n) || n != 3) return 0;
            for (j = 0; j < 3; j++) {
                if (!cmp_read_uint(&ctx, &d->tags[j])) return 0;
            }
        } else if (key_is(key, key_len, "raw", 3)) {
            key_len = 16;
            if (!cmp_read_bin(&ctx, d->raw, &key_len) || key_len != 16) return 0;
        } else {
            return 0;
        }
        d->fields++;
    }
    return ctx.error == 0 && m.pos == m.len;
}

static int enc_cw(const telemetry_t *t, unsigned char *out, size_t cap, size_t *out_len)
{
    cw_pack_context pc;
    if (cw_pack_context_init(&pc, out, (unsigned long)cap, NULL) != CWP_RC_OK) {
        return 0;
    }
    cw_pack_map_size(&pc, 10);
    cw_pack_str(&pc, "seq", 3); cw_pack_unsigned(&pc, t->seq);
    cw_pack_str(&pc, "temp", 4); cw_pack_signed(&pc, t->temp);
    cw_pack_str(&pc, "press", 5); cw_pack_unsigned(&pc, t->pressure);
    cw_pack_str(&pc, "online", 6); cw_pack_boolean(&pc, t->online != 0);
    cw_pack_str(&pc, "hum", 3); cw_pack_float(&pc, t->humidity);
    cw_pack_str(&pc, "ratio", 5); cw_pack_double(&pc, t->ratio);
    cw_pack_str(&pc, "dev", 3); cw_pack_str(&pc, t->device, t->device_len);
    cw_pack_str(&pc, "fw", 2); cw_pack_str(&pc, t->fw, t->fw_len);
    cw_pack_str(&pc, "tags", 4); cw_pack_array_size(&pc, 3);
    cw_pack_unsigned(&pc, t->tags[0]); cw_pack_unsigned(&pc, t->tags[1]); cw_pack_unsigned(&pc, t->tags[2]);
    cw_pack_str(&pc, "raw", 3); cw_pack_bin(&pc, t->raw, 16);
    *out_len = (size_t)(pc.current - pc.start);
    return pc.return_code == CWP_RC_OK;
}

static int cw_int_value(cw_unpack_context *uc, int64_t *out)
{
    if (uc->return_code != CWP_RC_OK) return 0;
    if (uc->item.type == CWP_ITEM_POSITIVE_INTEGER && uc->item.as.u64 <= 0x7FFFFFFFFFFFFFFFULL) {
        *out = (int64_t)uc->item.as.u64;
        return 1;
    }
    if (uc->item.type == CWP_ITEM_NEGATIVE_INTEGER) {
        *out = uc->item.as.i64;
        return 1;
    }
    return 0;
}

static int dec_cw(const unsigned char *in, size_t len, decoded_t *d)
{
    cw_unpack_context uc;
    uint32_t count;
    uint32_t i;
    int64_t v;
    const uint8_t *key;
    size_t key_len;

    if (cw_unpack_context_init(&uc, in, (unsigned long)len, NULL) != CWP_RC_OK) {
        return 0;
    }
    cw_unpack_next(&uc);
    if (uc.return_code != CWP_RC_OK || uc.item.type != CWP_ITEM_MAP || uc.item.as.map.size != 10) {
        return 0;
    }
    count = uc.item.as.map.size;
    for (i = 0; i < count; i++) {
        cw_unpack_next(&uc);
        if (uc.return_code != CWP_RC_OK || uc.item.type != CWP_ITEM_STR) return 0;
        key = (const uint8_t *)uc.item.as.str.start;
        key_len = uc.item.as.str.length;
        if (key_is((const char *)key, key_len, "seq", 3)) {
            cw_unpack_next(&uc);
            if (!cw_int_value(&uc, &v) || v < 0) return 0;
            d->seq = (uint32_t)v;
        } else if (key_is((const char *)key, key_len, "temp", 4)) {
            cw_unpack_next(&uc);
            if (!cw_int_value(&uc, &v) || v < INT32_MIN || v > INT32_MAX) return 0;
            d->temp = (int32_t)v;
        } else if (key_is((const char *)key, key_len, "press", 5)) {
            cw_unpack_next(&uc);
            if (!cw_int_value(&uc, &v) || v < 0) return 0;
            d->pressure = (uint32_t)v;
        } else if (key_is((const char *)key, key_len, "online", 6)) {
            cw_unpack_next(&uc);
            if (uc.return_code != CWP_RC_OK || uc.item.type != CWP_ITEM_BOOLEAN) return 0;
            d->online = uc.item.as.boolean ? 1 : 0;
        } else if (key_is((const char *)key, key_len, "hum", 3)) {
            cw_unpack_next(&uc);
            if (uc.return_code != CWP_RC_OK || uc.item.type != CWP_ITEM_FLOAT) return 0;
            d->humidity = uc.item.as.real;
        } else if (key_is((const char *)key, key_len, "ratio", 5)) {
            cw_unpack_next(&uc);
            if (uc.return_code != CWP_RC_OK || uc.item.type != CWP_ITEM_DOUBLE) return 0;
            d->ratio = uc.item.as.long_real;
        } else if (key_is((const char *)key, key_len, "dev", 3)) {
            cw_unpack_next(&uc);
            if (uc.return_code != CWP_RC_OK || uc.item.type != CWP_ITEM_STR) return 0;
            if (!copy_text((const uint8_t *)uc.item.as.str.start, uc.item.as.str.length,
                           d->device, sizeof(d->device), &d->device_len)) return 0;
        } else if (key_is((const char *)key, key_len, "fw", 2)) {
            cw_unpack_next(&uc);
            if (uc.return_code != CWP_RC_OK || uc.item.type != CWP_ITEM_STR) return 0;
            if (!copy_text((const uint8_t *)uc.item.as.str.start, uc.item.as.str.length,
                           d->fw, sizeof(d->fw), &d->fw_len)) return 0;
        } else if (key_is((const char *)key, key_len, "tags", 4)) {
            uint32_t n;
            uint32_t j;
            cw_unpack_next(&uc);
            if (uc.return_code != CWP_RC_OK || uc.item.type != CWP_ITEM_ARRAY || uc.item.as.array.size != 3) return 0;
            n = uc.item.as.array.size;
            for (j = 0; j < n; j++) {
                cw_unpack_next(&uc);
                if (!cw_int_value(&uc, &v) || v < 0) return 0;
                d->tags[j] = (uint32_t)v;
            }
        } else if (key_is((const char *)key, key_len, "raw", 3)) {
            cw_unpack_next(&uc);
            if (uc.return_code != CWP_RC_OK || uc.item.type != CWP_ITEM_BIN || uc.item.as.bin.length != 16) return 0;
            memcpy(d->raw, uc.item.as.bin.start, 16);
        } else {
            return 0;
        }
        d->fields++;
    }
    return uc.return_code == CWP_RC_OK && uc.current == uc.end;
}

static int enc_mpack(const telemetry_t *t, unsigned char *out, size_t cap, size_t *out_len)
{
    mpack_writer_t w;
    size_t used;
    mpack_error_t err;
    mpack_writer_init(&w, (char *)out, cap);
    mpack_start_map(&w, 10);
    mpack_write_str(&w, "seq", 3); mpack_write_uint(&w, t->seq);
    mpack_write_str(&w, "temp", 4); mpack_write_int(&w, t->temp);
    mpack_write_str(&w, "press", 5); mpack_write_uint(&w, t->pressure);
    mpack_write_str(&w, "online", 6); mpack_write_bool(&w, t->online != 0);
    mpack_write_str(&w, "hum", 3); mpack_write_float(&w, t->humidity);
    mpack_write_str(&w, "ratio", 5); mpack_write_double(&w, t->ratio);
    mpack_write_str(&w, "dev", 3); mpack_write_str(&w, t->device, t->device_len);
    mpack_write_str(&w, "fw", 2); mpack_write_str(&w, t->fw, t->fw_len);
    mpack_write_str(&w, "tags", 4); mpack_start_array(&w, 3);
    mpack_write_uint(&w, t->tags[0]); mpack_write_uint(&w, t->tags[1]); mpack_write_uint(&w, t->tags[2]);
    mpack_finish_array(&w);
    mpack_write_str(&w, "raw", 3); mpack_write_bin(&w, (const char *)t->raw, 16);
    mpack_finish_map(&w);
    used = mpack_writer_buffer_used(&w);
    err = mpack_writer_destroy(&w);
    *out_len = used;
    return err == mpack_ok;
}

static int dec_mpack(const unsigned char *in, size_t len, decoded_t *d)
{
    mpack_reader_t r;
    uint32_t count;
    uint32_t i;
    uint32_t n;
    const char *key;
    const char *data;
    uint32_t key_len;
    mpack_error_t err;
    size_t rem;
    const char *remptr;

    mpack_reader_init_data(&r, (const char *)in, len);
    count = mpack_expect_map(&r);
    if (mpack_reader_error(&r) != mpack_ok || count != 10) {
        mpack_reader_destroy(&r);
        return 0;
    }
    for (i = 0; i < count; i++) {
        key_len = mpack_expect_str(&r);
        key = mpack_read_bytes_inplace(&r, key_len);
        if (mpack_reader_error(&r) != mpack_ok || key == NULL) {
            mpack_reader_destroy(&r);
            return 0;
        }
        mpack_done_str(&r);
        if (key_is(key, key_len, "seq", 3)) {
            d->seq = mpack_expect_u32(&r);
        } else if (key_is(key, key_len, "temp", 4)) {
            d->temp = mpack_expect_i32(&r);
        } else if (key_is(key, key_len, "press", 5)) {
            d->pressure = mpack_expect_u32(&r);
        } else if (key_is(key, key_len, "online", 6)) {
            d->online = mpack_expect_bool(&r) ? 1 : 0;
        } else if (key_is(key, key_len, "hum", 3)) {
            d->humidity = mpack_expect_float(&r);
        } else if (key_is(key, key_len, "ratio", 5)) {
            d->ratio = mpack_expect_double(&r);
        } else if (key_is(key, key_len, "dev", 3)) {
            n = mpack_expect_str(&r);
            data = mpack_read_bytes_inplace(&r, n);
            if (mpack_reader_error(&r) != mpack_ok || data == NULL ||
                !copy_text((const uint8_t *)data, n, d->device, sizeof(d->device), &d->device_len)) {
                mpack_reader_destroy(&r);
                return 0;
            }
            mpack_done_str(&r);
        } else if (key_is(key, key_len, "fw", 2)) {
            n = mpack_expect_str(&r);
            data = mpack_read_bytes_inplace(&r, n);
            if (mpack_reader_error(&r) != mpack_ok || data == NULL ||
                !copy_text((const uint8_t *)data, n, d->fw, sizeof(d->fw), &d->fw_len)) {
                mpack_reader_destroy(&r);
                return 0;
            }
            mpack_done_str(&r);
        } else if (key_is(key, key_len, "tags", 4)) {
            uint32_t j;
            n = mpack_expect_array(&r);
            if (n != 3) {
                mpack_reader_destroy(&r);
                return 0;
            }
            for (j = 0; j < 3; j++) {
                d->tags[j] = mpack_expect_u32(&r);
            }
            mpack_done_array(&r);
        } else if (key_is(key, key_len, "raw", 3)) {
            n = mpack_expect_bin(&r);
            data = mpack_read_bytes_inplace(&r, n);
            if (mpack_reader_error(&r) != mpack_ok || data == NULL || n != 16) {
                mpack_reader_destroy(&r);
                return 0;
            }
            memcpy(d->raw, data, 16);
            mpack_done_bin(&r);
        } else {
            mpack_reader_destroy(&r);
            return 0;
        }
        d->fields++;
    }
    mpack_done_map(&r);
    rem = mpack_reader_remaining(&r, &remptr);
    err = mpack_reader_destroy(&r);
    return err == mpack_ok && rem == 0;
}

typedef struct mc_out_s {
    char *out;
    size_t cap;
    size_t pos;
} mc_out_t;

static int mc_write_cb(void *data, const char *buf, size_t len)
{
    mc_out_t *m = (mc_out_t *)data;
    if (len > m->cap - m->pos) {
        return -1;
    }
    memcpy(m->out + m->pos, buf, len);
    m->pos += len;
    return 0;
}

static int enc_msgpackc(const telemetry_t *t, unsigned char *out, size_t cap, size_t *out_len)
{
    mc_out_t m;
    msgpack_packer pk;
    int ok = 1;
    m.out = (char *)out; m.cap = cap; m.pos = 0;
    msgpack_packer_init(&pk, &m, mc_write_cb);
    ok = ok && (msgpack_pack_map(&pk, 10) == 0);
    ok = ok && (msgpack_pack_str_with_body(&pk, "seq", 3) == 0) && (msgpack_pack_uint32(&pk, t->seq) == 0);
    ok = ok && (msgpack_pack_str_with_body(&pk, "temp", 4) == 0) && (msgpack_pack_int32(&pk, t->temp) == 0);
    ok = ok && (msgpack_pack_str_with_body(&pk, "press", 5) == 0) && (msgpack_pack_uint32(&pk, t->pressure) == 0);
    ok = ok && (msgpack_pack_str_with_body(&pk, "online", 6) == 0) && (t->online ? msgpack_pack_true(&pk) : msgpack_pack_false(&pk)) == 0;
    ok = ok && (msgpack_pack_str_with_body(&pk, "hum", 3) == 0) && (msgpack_pack_float(&pk, t->humidity) == 0);
    ok = ok && (msgpack_pack_str_with_body(&pk, "ratio", 5) == 0) && (msgpack_pack_double(&pk, t->ratio) == 0);
    ok = ok && (msgpack_pack_str_with_body(&pk, "dev", 3) == 0) && (msgpack_pack_str_with_body(&pk, t->device, t->device_len) == 0);
    ok = ok && (msgpack_pack_str_with_body(&pk, "fw", 2) == 0) && (msgpack_pack_str_with_body(&pk, t->fw, t->fw_len) == 0);
    ok = ok && (msgpack_pack_str_with_body(&pk, "tags", 4) == 0) && (msgpack_pack_array(&pk, 3) == 0);
    ok = ok && (msgpack_pack_uint32(&pk, t->tags[0]) == 0);
    ok = ok && (msgpack_pack_uint32(&pk, t->tags[1]) == 0);
    ok = ok && (msgpack_pack_uint32(&pk, t->tags[2]) == 0);
    ok = ok && (msgpack_pack_str_with_body(&pk, "raw", 3) == 0) && (msgpack_pack_bin_with_body(&pk, t->raw, 16) == 0);
    *out_len = m.pos;
    return ok;
}

static int dec_msgpackc(const unsigned char *in, size_t len, decoded_t *d)
{
    msgpack_unpacked result;
    msgpack_object *root;
    uint32_t i;
    size_t off = 0;
    int ok = 1;

    msgpack_unpacked_init(&result);
    if (msgpack_unpack_next(&result, (const char *)in, len, &off) != MSGPACK_UNPACK_SUCCESS || off != len) {
        msgpack_unpacked_destroy(&result);
        return 0;
    }
    root = &result.data;
    if (root->type != MSGPACK_OBJECT_MAP || root->via.map.size != 10) {
        msgpack_unpacked_destroy(&result);
        return 0;
    }
    for (i = 0; i < root->via.map.size && ok; i++) {
        msgpack_object *key = &root->via.map.ptr[i].key;
        msgpack_object *val = &root->via.map.ptr[i].val;
        const char *kp;
        size_t kl;
        if (key->type != MSGPACK_OBJECT_STR) {
            ok = 0;
            break;
        }
        kp = key->via.str.ptr;
        kl = key->via.str.size;
        if (key_is(kp, kl, "seq", 3)) {
            if (val->type != MSGPACK_OBJECT_POSITIVE_INTEGER || val->via.u64 > 0xFFFFFFFFULL) { ok = 0; break; }
            d->seq = (uint32_t)val->via.u64;
        } else if (key_is(kp, kl, "temp", 4)) {
            int64_t v;
            if (val->type == MSGPACK_OBJECT_POSITIVE_INTEGER) v = (int64_t)val->via.u64;
            else if (val->type == MSGPACK_OBJECT_NEGATIVE_INTEGER) v = val->via.i64;
            else { ok = 0; break; }
            if (v < INT32_MIN || v > INT32_MAX) { ok = 0; break; }
            d->temp = (int32_t)v;
        } else if (key_is(kp, kl, "press", 5)) {
            if (val->type != MSGPACK_OBJECT_POSITIVE_INTEGER || val->via.u64 > 0xFFFFFFFFULL) { ok = 0; break; }
            d->pressure = (uint32_t)val->via.u64;
        } else if (key_is(kp, kl, "online", 6)) {
            if (val->type != MSGPACK_OBJECT_BOOLEAN) { ok = 0; break; }
            d->online = val->via.boolean ? 1 : 0;
        } else if (key_is(kp, kl, "hum", 3)) {
            if (val->type != MSGPACK_OBJECT_FLOAT32 && val->type != MSGPACK_OBJECT_FLOAT64) { ok = 0; break; }
            d->humidity = (float)val->via.f64;
        } else if (key_is(kp, kl, "ratio", 5)) {
            if (val->type != MSGPACK_OBJECT_FLOAT64) { ok = 0; break; }
            d->ratio = val->via.f64;
        } else if (key_is(kp, kl, "dev", 3)) {
            if (val->type != MSGPACK_OBJECT_STR ||
                !copy_text((const uint8_t *)val->via.str.ptr, val->via.str.size,
                           d->device, sizeof(d->device), &d->device_len)) { ok = 0; break; }
        } else if (key_is(kp, kl, "fw", 2)) {
            if (val->type != MSGPACK_OBJECT_STR ||
                !copy_text((const uint8_t *)val->via.str.ptr, val->via.str.size,
                           d->fw, sizeof(d->fw), &d->fw_len)) { ok = 0; break; }
        } else if (key_is(kp, kl, "tags", 4)) {
            uint32_t j;
            if (val->type != MSGPACK_OBJECT_ARRAY || val->via.array.size != 3) { ok = 0; break; }
            for (j = 0; j < 3; j++) {
                msgpack_object *item = &val->via.array.ptr[j];
                if (item->type != MSGPACK_OBJECT_POSITIVE_INTEGER || item->via.u64 > 0xFFFFFFFFULL) { ok = 0; break; }
                d->tags[j] = (uint32_t)item->via.u64;
            }
            if (!ok) break;
        } else if (key_is(kp, kl, "raw", 3)) {
            if (val->type != MSGPACK_OBJECT_BIN || val->via.bin.size != 16) { ok = 0; break; }
            memcpy(d->raw, val->via.bin.ptr, 16);
        } else {
            ok = 0;
            break;
        }
        d->fields++;
    }
    msgpack_unpacked_destroy(&result);
    return ok;
}

static int enc_ints_mcu(const int32_t *v, unsigned char *out, size_t cap, size_t *out_len)
{
    packzero_writer w;
    int i;
    packzero_writer_init(&w, out, (packzero_size_t)cap);
    packzero_write_array_header(&w, 64);
    for (i = 0; i < 64; i++) packzero_write_int(&w, v[i]);
    *out_len = (size_t)packzero_writer_size(&w);
    return packzero_writer_error(&w) == PACKZERO_OK;
}

static int dec_ints_mcu(const unsigned char *in, size_t len, int32_t *v)
{
    packzero_reader r;
    packzero_size_t count;
    packzero_size_t i;
    packzero_reader_init(&r, in, (packzero_size_t)len);
    if (packzero_read_array_header(&r, &count) != PACKZERO_OK || count != 64) return 0;
    for (i = 0; i < 64; i++) if (packzero_read_int(&r, &v[i]) != PACKZERO_OK) return 0;
    return packzero_reader_error(&r) == PACKZERO_OK && packzero_reader_remaining(&r) == 0;
}

static int enc_ints_cmp(const int32_t *v, unsigned char *out, size_t cap, size_t *out_len)
{
    cmp_ctx_t ctx;
    cmp_mem_t m;
    int i;
    int ok = 1;
    m.out = out; m.cap = cap; m.pos = 0; m.in = NULL; m.len = 0;
    cmp_init(&ctx, &m, cmp_read_cb, NULL, cmp_write_cb);
    ok = ok && cmp_write_array(&ctx, 64);
    for (i = 0; i < 64 && ok; i++) ok = ok && cmp_write_integer(&ctx, v[i]);
    *out_len = m.pos;
    return ok;
}

static int dec_ints_cmp(const unsigned char *in, size_t len, int32_t *v)
{
    cmp_ctx_t ctx;
    cmp_mem_t m;
    uint32_t n;
    uint32_t i;
    m.out = NULL; m.cap = 0; m.pos = 0; m.in = in; m.len = len;
    cmp_init(&ctx, &m, cmp_read_cb, NULL, NULL);
    if (!cmp_read_array(&ctx, &n) || n != 64) return 0;
    for (i = 0; i < 64; i++) if (!cmp_read_int(&ctx, &v[i])) return 0;
    return ctx.error == 0 && m.pos == m.len;
}

static int enc_ints_cw(const int32_t *v, unsigned char *out, size_t cap, size_t *out_len)
{
    cw_pack_context pc;
    int i;
    if (cw_pack_context_init(&pc, out, (unsigned long)cap, NULL) != CWP_RC_OK) return 0;
    cw_pack_array_size(&pc, 64);
    for (i = 0; i < 64; i++) cw_pack_signed(&pc, v[i]);
    *out_len = (size_t)(pc.current - pc.start);
    return pc.return_code == CWP_RC_OK;
}

static int dec_ints_cw(const unsigned char *in, size_t len, int32_t *v)
{
    cw_unpack_context uc;
    uint32_t i;
    int64_t x;
    if (cw_unpack_context_init(&uc, in, (unsigned long)len, NULL) != CWP_RC_OK) return 0;
    cw_unpack_next(&uc);
    if (uc.return_code != CWP_RC_OK || uc.item.type != CWP_ITEM_ARRAY || uc.item.as.array.size != 64) return 0;
    for (i = 0; i < 64; i++) {
        cw_unpack_next(&uc);
        if (!cw_int_value(&uc, &x) || x < INT32_MIN || x > INT32_MAX) return 0;
        v[i] = (int32_t)x;
    }
    return uc.return_code == CWP_RC_OK && uc.current == uc.end;
}

static int enc_ints_mpack(const int32_t *v, unsigned char *out, size_t cap, size_t *out_len)
{
    mpack_writer_t w;
    size_t used;
    mpack_error_t err;
    int i;
    mpack_writer_init(&w, (char *)out, cap);
    mpack_start_array(&w, 64);
    for (i = 0; i < 64; i++) mpack_write_int(&w, v[i]);
    mpack_finish_array(&w);
    used = mpack_writer_buffer_used(&w);
    err = mpack_writer_destroy(&w);
    *out_len = used;
    return err == mpack_ok;
}

static int dec_ints_mpack(const unsigned char *in, size_t len, int32_t *v)
{
    mpack_reader_t r;
    uint32_t n;
    uint32_t i;
    mpack_error_t err;
    size_t rem;
    const char *remptr;
    mpack_reader_init_data(&r, (const char *)in, len);
    n = mpack_expect_array(&r);
    if (mpack_reader_error(&r) != mpack_ok || n != 64) { mpack_reader_destroy(&r); return 0; }
    for (i = 0; i < 64; i++) v[i] = mpack_expect_i32(&r);
    mpack_done_array(&r);
    rem = mpack_reader_remaining(&r, &remptr);
    err = mpack_reader_destroy(&r);
    return err == mpack_ok && rem == 0;
}

static int enc_ints_msgpackc(const int32_t *v, unsigned char *out, size_t cap, size_t *out_len)
{
    mc_out_t m;
    msgpack_packer pk;
    int i;
    int ok = 1;
    m.out = (char *)out; m.cap = cap; m.pos = 0;
    msgpack_packer_init(&pk, &m, mc_write_cb);
    ok = ok && (msgpack_pack_array(&pk, 64) == 0);
    for (i = 0; i < 64 && ok; i++) ok = ok && (msgpack_pack_int32(&pk, v[i]) == 0);
    *out_len = m.pos;
    return ok;
}

static int dec_ints_msgpackc(const unsigned char *in, size_t len, int32_t *v)
{
    msgpack_unpacked result;
    msgpack_object *root;
    uint32_t i;
    size_t off = 0;
    int ok = 1;
    msgpack_unpacked_init(&result);
    if (msgpack_unpack_next(&result, (const char *)in, len, &off) != MSGPACK_UNPACK_SUCCESS || off != len) {
        msgpack_unpacked_destroy(&result);
        return 0;
    }
    root = &result.data;
    if (root->type != MSGPACK_OBJECT_ARRAY || root->via.array.size != 64) {
        msgpack_unpacked_destroy(&result);
        return 0;
    }
    for (i = 0; i < 64; i++) {
        msgpack_object *o = &root->via.array.ptr[i];
        int64_t x;
        if (o->type == MSGPACK_OBJECT_POSITIVE_INTEGER) x = (int64_t)o->via.u64;
        else if (o->type == MSGPACK_OBJECT_NEGATIVE_INTEGER) x = o->via.i64;
        else { ok = 0; break; }
        if (x < INT32_MIN || x > INT32_MAX) { ok = 0; break; }
        v[i] = (int32_t)x;
    }
    msgpack_unpacked_destroy(&result);
    return ok;
}

static int enc_bin_mcu(const uint8_t *data, size_t n, unsigned char *out, size_t cap, size_t *out_len)
{
    packzero_writer w;
    packzero_writer_init(&w, out, (packzero_size_t)cap);
    packzero_write_bin(&w, data, (packzero_size_t)n);
    *out_len = (size_t)packzero_writer_size(&w);
    return packzero_writer_error(&w) == PACKZERO_OK;
}

static int dec_bin_mcu(const unsigned char *in, size_t len, uint8_t *out, size_t n, size_t *out_len)
{
    packzero_reader r;
    const uint8_t *p;
    packzero_size_t plen;
    packzero_reader_init(&r, in, (packzero_size_t)len);
    if (packzero_read_bin(&r, &p, &plen) != PACKZERO_OK || plen != (packzero_size_t)n) return 0;
    memcpy(out, p, n);
    *out_len = (size_t)plen;
    return packzero_reader_error(&r) == PACKZERO_OK && packzero_reader_remaining(&r) == 0;
}

static int enc_bin_cmp(const uint8_t *data, size_t n, unsigned char *out, size_t cap, size_t *out_len)
{
    cmp_ctx_t ctx;
    cmp_mem_t m;
    int ok;
    m.out = out; m.cap = cap; m.pos = 0; m.in = NULL; m.len = 0;
    cmp_init(&ctx, &m, cmp_read_cb, NULL, cmp_write_cb);
    ok = cmp_write_bin(&ctx, data, (uint32_t)n);
    *out_len = m.pos;
    return ok;
}

static int dec_bin_cmp(const unsigned char *in, size_t len, uint8_t *out, size_t n, size_t *out_len)
{
    cmp_ctx_t ctx;
    cmp_mem_t m;
    uint32_t sz = (uint32_t)n;
    int ok;
    m.out = NULL; m.cap = 0; m.pos = 0; m.in = in; m.len = len;
    cmp_init(&ctx, &m, cmp_read_cb, NULL, NULL);
    ok = cmp_read_bin(&ctx, out, &sz) && sz == n && ctx.error == 0 && m.pos == m.len;
    *out_len = sz;
    return ok;
}

static int enc_bin_cw(const uint8_t *data, size_t n, unsigned char *out, size_t cap, size_t *out_len)
{
    cw_pack_context pc;
    if (cw_pack_context_init(&pc, out, (unsigned long)cap, NULL) != CWP_RC_OK) return 0;
    cw_pack_bin(&pc, data, (uint32_t)n);
    *out_len = (size_t)(pc.current - pc.start);
    return pc.return_code == CWP_RC_OK;
}

static int dec_bin_cw(const unsigned char *in, size_t len, uint8_t *out, size_t n, size_t *out_len)
{
    cw_unpack_context uc;
    if (cw_unpack_context_init(&uc, in, (unsigned long)len, NULL) != CWP_RC_OK) return 0;
    cw_unpack_next(&uc);
    if (uc.return_code != CWP_RC_OK || uc.item.type != CWP_ITEM_BIN || uc.item.as.bin.length != n) return 0;
    memcpy(out, uc.item.as.bin.start, n);
    *out_len = uc.item.as.bin.length;
    return uc.current == uc.end;
}

static int enc_bin_mpack(const uint8_t *data, size_t n, unsigned char *out, size_t cap, size_t *out_len)
{
    mpack_writer_t w;
    size_t used;
    mpack_error_t err;
    mpack_writer_init(&w, (char *)out, cap);
    mpack_write_bin(&w, (const char *)data, (uint32_t)n);
    used = mpack_writer_buffer_used(&w);
    err = mpack_writer_destroy(&w);
    *out_len = used;
    return err == mpack_ok;
}

static int dec_bin_mpack(const unsigned char *in, size_t len, uint8_t *out, size_t n, size_t *out_len)
{
    mpack_reader_t r;
    const char *p;
    uint32_t sz;
    mpack_error_t err;
    size_t rem;
    const char *remptr;
    mpack_reader_init_data(&r, (const char *)in, len);
    sz = mpack_expect_bin(&r);
    p = mpack_read_bytes_inplace(&r, sz);
    if (mpack_reader_error(&r) != mpack_ok || p == NULL || sz != n) { mpack_reader_destroy(&r); return 0; }
    memcpy(out, p, n);
    mpack_done_bin(&r);
    rem = mpack_reader_remaining(&r, &remptr);
    err = mpack_reader_destroy(&r);
    *out_len = sz;
    return err == mpack_ok && rem == 0;
}

static int enc_bin_msgpackc(const uint8_t *data, size_t n, unsigned char *out, size_t cap, size_t *out_len)
{
    mc_out_t m;
    msgpack_packer pk;
    m.out = (char *)out; m.cap = cap; m.pos = 0;
    msgpack_packer_init(&pk, &m, mc_write_cb);
    if (msgpack_pack_bin_with_body(&pk, data, n) != 0) return 0;
    *out_len = m.pos;
    return 1;
}

static int dec_bin_msgpackc(const unsigned char *in, size_t len, uint8_t *out, size_t n, size_t *out_len)
{
    msgpack_unpacked result;
    msgpack_object *o;
    size_t off = 0;
    int ok;
    msgpack_unpacked_init(&result);
    if (msgpack_unpack_next(&result, (const char *)in, len, &off) != MSGPACK_UNPACK_SUCCESS || off != len) {
        msgpack_unpacked_destroy(&result);
        return 0;
    }
    o = &result.data;
    ok = o->type == MSGPACK_OBJECT_BIN && o->via.bin.size == n;
    if (ok) {
        memcpy(out, o->via.bin.ptr, n);
        *out_len = o->via.bin.size;
    }
    msgpack_unpacked_destroy(&result);
    return ok;
}

typedef struct tele_ctx_s {
    tele_encode_fn enc;
    tele_decode_fn dec;
    const telemetry_t *t;
    unsigned char *buf;
    size_t cap;
    size_t len;
    decoded_t *decoded;
} tele_ctx_t;

static uint32_t op_tele_encode(void *arg)
{
    tele_ctx_t *c = (tele_ctx_t *)arg;
    c->len = 0;
    if (!c->enc(c->t, c->buf, c->cap, &c->len)) return 0xDEADBEEFU;
    return (uint32_t)c->len;
}

static uint32_t op_tele_decode(void *arg)
{
    tele_ctx_t *c = (tele_ctx_t *)arg;
    decoded_t d;
    uint32_t sum;
    decoded_clear(&d);
    if (!c->dec(c->buf, c->len, &d)) return 0xDEADBEEFU;
    sum = d.seq ^ (uint32_t)d.temp ^ d.pressure ^ (uint32_t)d.online ^ (uint32_t)d.tags[1] ^ d.raw[15];
    return sum;
}

typedef struct ints_ctx_s {
    ints_encode_fn enc;
    ints_decode_fn dec;
    const int32_t *values;
    unsigned char *buf;
    size_t cap;
    size_t len;
    int32_t *decoded;
} ints_ctx_t;

static uint32_t op_ints_encode(void *arg)
{
    ints_ctx_t *c = (ints_ctx_t *)arg;
    c->len = 0;
    if (!c->enc(c->values, c->buf, c->cap, &c->len)) return 0xDEADBEEFU;
    return (uint32_t)c->len;
}

static uint32_t op_ints_decode(void *arg)
{
    ints_ctx_t *c = (ints_ctx_t *)arg;
    uint32_t sum = 0;
    int i;
    if (!c->dec(c->buf, c->len, c->decoded)) return 0xDEADBEEFU;
    for (i = 0; i < 64; i++) sum += (uint32_t)c->decoded[i];
    return sum;
}

typedef struct bin_ctx_s {
    bin_encode_fn enc;
    bin_decode_fn dec;
    const uint8_t *data;
    size_t n;
    unsigned char *buf;
    size_t cap;
    size_t len;
    uint8_t *decoded;
} bin_ctx_t;

static uint32_t op_bin_encode(void *arg)
{
    bin_ctx_t *c = (bin_ctx_t *)arg;
    c->len = 0;
    if (!c->enc(c->data, c->n, c->buf, c->cap, &c->len)) return 0xDEADBEEFU;
    return (uint32_t)c->len;
}

static uint32_t op_bin_decode(void *arg)
{
    bin_ctx_t *c = (bin_ctx_t *)arg;
    size_t out_len = 0;
    if (!c->dec(c->buf, c->len, c->decoded, c->n, &out_len)) return 0xDEADBEEFU;
    return (uint32_t)out_len ^ c->decoded[0] ^ c->decoded[c->n - 1];
}

typedef uint32_t (*bench_op_fn)(void *);

static double nsec_now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000000000.0 + (double)ts.tv_nsec;
}

static double time_loop(bench_op_fn fn, void *arg, long iterations)
{
    double t0, t1;
    uint32_t sum = 0;
    long i;
    t0 = nsec_now();
    for (i = 0; i < iterations; i++) {
        sum += fn(arg);
    }
    t1 = nsec_now();
    bench_sink ^= sum;
    return t1 - t0;
}

static double measure_bench(bench_op_fn fn, void *arg, double *ops_per_sec)
{
    long iterations = 1;
    double elapsed;
    double samples[7];
    int s;
    double tmp;
    int i;
    int j;
    double median_ns;
    while (1) {
        elapsed = time_loop(fn, arg, iterations);
        if (elapsed >= 25000000.0 || iterations >= (1L << 26)) {
            break;
        }
        iterations *= 2;
    }
    for (s = 0; s < 7; s++) {
        elapsed = time_loop(fn, arg, iterations);
        samples[s] = elapsed / (double)iterations;
    }
    for (i = 1; i < 7; i++) {
        tmp = samples[i];
        j = i - 1;
        while (j >= 0 && samples[j] > tmp) {
            samples[j + 1] = samples[j];
            j--;
        }
        samples[j + 1] = tmp;
    }
    median_ns = samples[3];
    *ops_per_sec = 1000000000.0 / median_ns;
    return median_ns;
}

typedef struct lib_s {
    const char *name;
    tele_encode_fn tele_enc;
    tele_decode_fn tele_dec;
    ints_encode_fn ints_enc;
    ints_decode_fn ints_dec;
    bin_encode_fn bin_enc;
    bin_decode_fn bin_dec;
    size_t writer_size;
    size_t reader_size;
} lib_t;

static void report_result(const char *lib, const char *scenario, double ns, double ops, double bytes)
{
    double mbps = ops * bytes / 1000000.0;
    printf("%s,%s,%.3f,%.0f,%.2f\n", lib, scenario, ns, ops, mbps);
}

static void run_lib(const lib_t *lib, const telemetry_t *t, const int32_t *ints, const uint8_t *bin, size_t bin_n)
{
    static unsigned char tele_buf[512];
    static unsigned char ints_buf[2048];
    static unsigned char bin_buf[8192];
    static uint8_t out_bin[8192];
    int32_t out_ints[64];
    decoded_t d;
    size_t len = 0;
    size_t ints_len = 0;
    size_t bin_len = 0;
    size_t out_len = 0;
    int i;
    double ns, ops;
    unsigned long heap_calls;
    tele_ctx_t tc;
    ints_ctx_t ic;
    bin_ctx_t bc;

    memset(&tc, 0, sizeof(tc));
    memset(&ic, 0, sizeof(ic));
    memset(&bc, 0, sizeof(bc));
    memset(tele_buf, 0, sizeof(tele_buf));
    memset(ints_buf, 0, sizeof(ints_buf));
    memset(bin_buf, 0, sizeof(bin_buf));

    tc.enc = lib->tele_enc; tc.dec = lib->tele_dec; tc.t = t; tc.buf = tele_buf; tc.cap = sizeof(tele_buf); tc.decoded = &d;
    if (!lib->tele_enc(t, tele_buf, sizeof(tele_buf), &len)) {
        printf("ERROR: %s telemetry encode failed\n", lib->name);
        return;
    }
    tc.len = len;
    decoded_clear(&d);
    if (!lib->tele_dec(tele_buf, len, &d) || !decoded_equal(&d, t)) {
        printf("ERROR: %s telemetry decode failed fields=%d\n", lib->name, d.fields);
        return;
    }

    ic.enc = lib->ints_enc; ic.dec = lib->ints_dec; ic.values = ints; ic.buf = ints_buf; ic.cap = sizeof(ints_buf); ic.decoded = out_ints;
    if (!lib->ints_enc(ints, ints_buf, sizeof(ints_buf), &ints_len)) {
        printf("ERROR: %s ints encode failed\n", lib->name);
        return;
    }
    if (!lib->ints_dec(ints_buf, ints_len, out_ints) || memcmp(out_ints, ints, sizeof(out_ints)) != 0) {
        printf("ERROR: %s ints decode failed\n", lib->name);
        return;
    }
    ic.len = ints_len;

    bc.enc = lib->bin_enc; bc.dec = lib->bin_dec; bc.data = bin; bc.n = bin_n; bc.buf = bin_buf; bc.cap = sizeof(bin_buf); bc.decoded = out_bin;
    if (!lib->bin_enc(bin, bin_n, bin_buf, sizeof(bin_buf), &bin_len) || bin_len != bin_n + 3) {
        printf("ERROR: %s bin encode failed len=%zu\n", lib->name, bin_len);
        return;
    }
    if (!lib->bin_dec(bin_buf, bin_len, out_bin, bin_n, &out_len) || out_len != bin_n || memcmp(out_bin, bin, bin_n) != 0) {
        printf("ERROR: %s bin decode failed\n", lib->name);
        return;
    }
    bc.len = bin_len;

    ns = measure_bench(op_tele_encode, &tc, &ops);
    report_result(lib->name, "telemetry_encode", ns, ops, (double)len);

    tc.len = len;
    ns = measure_bench(op_tele_decode, &tc, &ops);
    report_result(lib->name, "telemetry_decode", ns, ops, (double)len);

    ic.len = ints_len;
    ns = measure_bench(op_ints_encode, &ic, &ops);
    report_result(lib->name, "ints64_encode", ns, ops, (double)ic.len);

    ic.len = ints_len;
    ns = measure_bench(op_ints_decode, &ic, &ops);
    report_result(lib->name, "ints64_decode", ns, ops, (double)ic.len);

    bc.len = bin_len;
    ns = measure_bench(op_bin_encode, &bc, &ops);
    report_result(lib->name, "bin4k_encode", ns, ops, (double)bin_len);

    bc.len = bin_len;
    ns = measure_bench(op_bin_decode, &bc, &ops);
    report_result(lib->name, "bin4k_decode", ns, ops, (double)bin_len);

    alloc_reset();
    for (i = 0; i < 100; i++) {
        size_t tmp_len = 0;
        (void)lib->tele_enc(t, tele_buf, sizeof(tele_buf), &tmp_len);
    }
    heap_calls = alloc_total();
    printf("MEM,%s,telemetry_encode_alloc_calls_per_100,%lu\n", lib->name, heap_calls);

    alloc_reset();
    for (i = 0; i < 100; i++) {
        decoded_clear(&d);
        (void)lib->tele_dec(tele_buf, len, &d);
    }
    heap_calls = alloc_total();
    printf("MEM,%s,telemetry_decode_alloc_calls_per_100,%lu\n", lib->name, heap_calls);

    printf("LAYOUT,%s,writer_ctx=%zu,reader_ctx=%zu,telemetry_bytes=%zu\n", lib->name, lib->writer_size, lib->reader_size, len);
}

int main(void)
{
    static unsigned char ref[512];
    static unsigned char other[512];
    static uint8_t bin[4096];
    telemetry_t t;
    int32_t ints[64];
    lib_t libs[5];
    size_t ref_len = 0;
    size_t other_len = 0;
    int i;
    decoded_t d;

    make_telemetry(&t);
    for (i = 0; i < 64; i++) {
        ints[i] = (i % 2 == 0) ? (i * 12345 - 700000) : (i * i * 1000 + 7);
    }
    for (i = 0; i < 4096; i++) {
        bin[i] = (uint8_t)((i * 29 + 11) & 0xFF);
    }

    libs[0].name = "packzero"; libs[0].tele_enc = enc_mcu; libs[0].tele_dec = dec_mcu;
    libs[0].ints_enc = enc_ints_mcu; libs[0].ints_dec = dec_ints_mcu;
    libs[0].bin_enc = enc_bin_mcu; libs[0].bin_dec = dec_bin_mcu;
    libs[0].writer_size = sizeof(packzero_writer); libs[0].reader_size = sizeof(packzero_reader);

    libs[1].name = "mpack-1.1"; libs[1].tele_enc = enc_mpack; libs[1].tele_dec = dec_mpack;
    libs[1].ints_enc = enc_ints_mpack; libs[1].ints_dec = dec_ints_mpack;
    libs[1].bin_enc = enc_bin_mpack; libs[1].bin_dec = dec_bin_mpack;
    libs[1].writer_size = sizeof(mpack_writer_t); libs[1].reader_size = sizeof(mpack_reader_t);

    libs[2].name = "msgpack-c-8.0"; libs[2].tele_enc = enc_msgpackc; libs[2].tele_dec = dec_msgpackc;
    libs[2].ints_enc = enc_ints_msgpackc; libs[2].ints_dec = dec_ints_msgpackc;
    libs[2].bin_enc = enc_bin_msgpackc; libs[2].bin_dec = dec_bin_msgpackc;
    libs[2].writer_size = sizeof(msgpack_packer); libs[2].reader_size = sizeof(msgpack_unpacked);

    libs[3].name = "CMP-20"; libs[3].tele_enc = enc_cmp; libs[3].tele_dec = dec_cmp;
    libs[3].ints_enc = enc_ints_cmp; libs[3].ints_dec = dec_ints_cmp;
    libs[3].bin_enc = enc_bin_cmp; libs[3].bin_dec = dec_bin_cmp;
    libs[3].writer_size = sizeof(cmp_ctx_t); libs[3].reader_size = sizeof(cmp_ctx_t);

    libs[4].name = "CWPack-1.4"; libs[4].tele_enc = enc_cw; libs[4].tele_dec = dec_cw;
    libs[4].ints_enc = enc_ints_cw; libs[4].ints_dec = dec_ints_cw;
    libs[4].bin_enc = enc_bin_cw; libs[4].bin_dec = dec_bin_cw;
    libs[4].writer_size = sizeof(cw_pack_context); libs[4].reader_size = sizeof(cw_unpack_context);

    if (!enc_mcu(&t, ref, sizeof(ref), &ref_len)) {
        printf("ERROR: reference encode failed\n");
        return 1;
    }
    printf("INFO,reference_telemetry_bytes=%zu\n", ref_len);
    for (i = 0; i < 5; i++) {
        other_len = 0;
        if (!libs[i].tele_enc(&t, other, sizeof(other), &other_len)) {
            printf("ERROR: %s encode failed during compatibility check\n", libs[i].name);
            return 1;
        }
        decoded_clear(&d);
        if (!libs[i].tele_dec(other, other_len, &d) || !decoded_equal(&d, &t)) {
            printf("ERROR: %s decode failed during compatibility check\n", libs[i].name);
            return 1;
        }
        printf("VALIDATION,%s,encode_len=%zu,byte_equal=%s,decode=%s\n", libs[i].name, other_len,
               (other_len == ref_len && memcmp(other, ref, ref_len) == 0) ? "yes" : "no", "ok");
    }

    printf("RESULT_HEADER,library,scenario,ns_per_op,ops_per_sec,mb_per_sec\n");
    for (i = 0; i < 5; i++) {
        run_lib(&libs[i], &t, ints, bin, sizeof(bin));
    }
    printf("INFO,sink=%u\n", (unsigned)bench_sink);
    return 0;
}