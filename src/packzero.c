/**
 * @file packzero.c
 * @brief Zero-allocation MessagePack encoder and decoder implementation (ANSI C89
 *        definitions, K&R brace style) for 8/16/32/64-bit MCUs and hosts.
 * @version 1.0.0
 * @license MIT
 */
#include "packzero.h"

#ifndef PACKZERO_USE_LIBC_MEMCPY
#define PACKZERO_USE_LIBC_MEMCPY 1
#endif

#if PACKZERO_USE_LIBC_MEMCPY
#if defined(__SDCC) || defined(SDCC)
#include <stddef.h>
/**
 * @brief Declares memcpy directly because the SDCC string.h header is not C90-clean.
 */
extern void *memcpy(void *dest, const void *src, size_t n);
#else
#include <string.h>
#endif
#endif

#if PACKZERO_ENABLE_FLOAT
typedef char packzero_float_size_check[(sizeof(float) == 4) ? 1 : -1];
#endif

#if PACKZERO_ENABLE_FLOAT64
typedef char packzero_double_size_check[(sizeof(double) == 8) ? 1 : -1];
#endif

#if PACKZERO_ENABLE_FLOAT
typedef union packzero_float_bits_u {
    float value;
    packzero_u8 bytes[4];
} packzero_float_bits;

static void packzero_encode_float(packzero_u8 *p, float value)
{
    packzero_float_bits bits;
    bits.value = value;
#if defined(PACKZERO_BIG_ENDIAN) && PACKZERO_BIG_ENDIAN
    p[0] = bits.bytes[0];
    p[1] = bits.bytes[1];
    p[2] = bits.bytes[2];
    p[3] = bits.bytes[3];
#else
    p[0] = bits.bytes[3];
    p[1] = bits.bytes[2];
    p[2] = bits.bytes[1];
    p[3] = bits.bytes[0];
#endif
}

static float packzero_decode_float(const packzero_u8 *p)
{
    packzero_float_bits bits;
#if defined(PACKZERO_BIG_ENDIAN) && PACKZERO_BIG_ENDIAN
    bits.bytes[0] = p[0];
    bits.bytes[1] = p[1];
    bits.bytes[2] = p[2];
    bits.bytes[3] = p[3];
#else
    bits.bytes[0] = p[3];
    bits.bytes[1] = p[2];
    bits.bytes[2] = p[1];
    bits.bytes[3] = p[0];
#endif
    return bits.value;
}
#endif

#if PACKZERO_ENABLE_FLOAT64
typedef union packzero_double_bits_u {
    double value;
    packzero_u8 bytes[8];
} packzero_double_bits;

static void packzero_encode_double(packzero_u8 *p, double value)
{
    packzero_double_bits bits;
    bits.value = value;
#if defined(PACKZERO_BIG_ENDIAN) && PACKZERO_BIG_ENDIAN
    p[0] = bits.bytes[0];
    p[1] = bits.bytes[1];
    p[2] = bits.bytes[2];
    p[3] = bits.bytes[3];
    p[4] = bits.bytes[4];
    p[5] = bits.bytes[5];
    p[6] = bits.bytes[6];
    p[7] = bits.bytes[7];
#else
    p[0] = bits.bytes[7];
    p[1] = bits.bytes[6];
    p[2] = bits.bytes[5];
    p[3] = bits.bytes[4];
    p[4] = bits.bytes[3];
    p[5] = bits.bytes[2];
    p[6] = bits.bytes[1];
    p[7] = bits.bytes[0];
#endif
}

static double packzero_decode_double(const packzero_u8 *p)
{
    packzero_double_bits bits;
#if defined(PACKZERO_BIG_ENDIAN) && PACKZERO_BIG_ENDIAN
    bits.bytes[0] = p[0];
    bits.bytes[1] = p[1];
    bits.bytes[2] = p[2];
    bits.bytes[3] = p[3];
    bits.bytes[4] = p[4];
    bits.bytes[5] = p[5];
    bits.bytes[6] = p[6];
    bits.bytes[7] = p[7];
#else
    bits.bytes[0] = p[7];
    bits.bytes[1] = p[6];
    bits.bytes[2] = p[5];
    bits.bytes[3] = p[4];
    bits.bytes[4] = p[3];
    bits.bytes[5] = p[2];
    bits.bytes[6] = p[1];
    bits.bytes[7] = p[0];
#endif
    return bits.value;
}
#endif

static void packzero_put_u16(packzero_u8 *p, packzero_u16 value)
{
    p[0] = (packzero_u8)(value >> 8);
    p[1] = (packzero_u8)value;
}

static void packzero_put_u32(packzero_u8 *p, packzero_u32 value)
{
    p[0] = (packzero_u8)(value >> 24);
    p[1] = (packzero_u8)(value >> 16);
    p[2] = (packzero_u8)(value >> 8);
    p[3] = (packzero_u8)value;
}

static packzero_u16 packzero_load_u16(const packzero_u8 *p)
{
    return (packzero_u16)(((packzero_u16)p[0] << 8) | (packzero_u16)p[1]);
}

static packzero_u32 packzero_load_u32(const packzero_u8 *p)
{
    return ((packzero_u32)p[0] << 24) |
           ((packzero_u32)p[1] << 16) |
           ((packzero_u32)p[2] << 8) |
           (packzero_u32)p[3];
}

static void packzero_copy_bytes(packzero_u8 *dst, const packzero_u8 *src, packzero_size_t length)
{
#if PACKZERO_USE_LIBC_MEMCPY
    if (length >= 32) {
        memcpy(dst, src, (size_t)length);
        return;
    }
#endif
    while (length != 0) {
        *dst = *src;
        dst++;
        src++;
        length--;
    }
}

static int packzero_size_fits(packzero_u32 value)
{
    packzero_size_t narrowed;
    narrowed = (packzero_size_t)value;
    return (packzero_u32)narrowed == value;
}

/**
 * @brief Reports whether a byte count survives the narrowing to the widest MessagePack length field.
 * @param value Byte count held in the platform size type.
 * @return Non-zero when the count is representable as a 32-bit wire length.
 * @note Compiles to a constant on targets whose size type is 32 bits or narrower, so the
 *       check costs nothing where it cannot fail.  Rejecting instead of truncating prevents a
 *       short header from being paired with a long payload copy.
 */
static int packzero_length_is_wide(packzero_size_t value)
{
    return (packzero_size_t)(packzero_u32)value == value;
}

static packzero_u8 * packzero_writer_reserve(packzero_writer *w, packzero_size_t count)
{
    packzero_u8 *p;
    if (w == (packzero_writer *)0) {
        return (packzero_u8 *)0;
    }
    if (w->error != PACKZERO_OK) {
        return (packzero_u8 *)0;
    }
    if (count > (packzero_size_t)(w->cap - w->pos)) {
        w->error = PACKZERO_ERR_NO_SPACE;
        return (packzero_u8 *)0;
    }
    p = w->buf + w->pos;
    w->pos += count;
    return p;
}

static packzero_u8 * packzero_writer_reserve_block(packzero_writer *w, packzero_size_t header, packzero_size_t length)
{
    packzero_u8 *p;
    packzero_size_t total;
    if (w == (packzero_writer *)0) {
        return (packzero_u8 *)0;
    }
    if (w->error != PACKZERO_OK) {
        return (packzero_u8 *)0;
    }
    if (header > PACKZERO_SIZE_MAX - length) {
        w->error = PACKZERO_ERR_NO_SPACE;
        return (packzero_u8 *)0;
    }
    total = length + header;
    if (total > (packzero_size_t)(w->cap - w->pos)) {
        w->error = PACKZERO_ERR_NO_SPACE;
        return (packzero_u8 *)0;
    }
    p = w->buf + w->pos;
    w->pos += total;
    return p;
}

static const packzero_u8 * packzero_reader_take(packzero_reader *r, packzero_size_t count)
{
    const packzero_u8 *p;
    if (r == (packzero_reader *)0) {
        return (const packzero_u8 *)0;
    }
    if (r->error != PACKZERO_OK) {
        return (const packzero_u8 *)0;
    }
    if (count > PACKZERO_READER_LEFT(r)) {
        r->error = PACKZERO_ERR_TRUNCATED;
        return (const packzero_u8 *)0;
    }
    p = r->pos;
    r->pos += count;
    return p;
}

static int packzero_decode_integer_slow(packzero_reader *r, int *negative, packzero_u32 *high, packzero_u32 *low)
{
    const packzero_u8 *p;
    packzero_u8 b;
    packzero_u32 v;
    packzero_size_t remaining;

    remaining = PACKZERO_READER_LEFT(r);
    p = r->pos;
    b = *p;

    if (b < 0x80U) {
        r->pos++;
        *negative = 0;
        *high = 0;
        *low = (packzero_u32)b;
        return PACKZERO_OK;
    }
    if (b >= 0xE0U) {
        r->pos++;
        *negative = 1;
        *high = 0xFFFFFFFFUL;
        *low = (packzero_u32)(packzero_i32)(signed char)b;
        return PACKZERO_OK;
    }

    switch (b) {
    case 0xCC:
        if (remaining < 2) {
            break;
        }
        *negative = 0;
        *high = 0;
        *low = (packzero_u32)p[1];
        r->pos += 2;
        return PACKZERO_OK;
    case 0xD0:
        if (remaining < 2) {
            break;
        }
        v = (packzero_u32)(packzero_i32)(signed char)p[1];
        *low = v;
        *high = 0U - (v >> 31);
        *negative = (int)(v >> 31);
        r->pos += 2;
        return PACKZERO_OK;
    case 0xCD:
        if (remaining < 3) {
            break;
        }
        *negative = 0;
        *high = 0;
        *low = (packzero_u32)packzero_load_u16(p + 1);
        r->pos += 3;
        return PACKZERO_OK;
    case 0xD1:
        if (remaining < 3) {
            break;
        }
        v = (packzero_u32)(packzero_i32)(packzero_i16)packzero_load_u16(p + 1);
        *low = v;
        *high = 0U - (v >> 31);
        *negative = (int)(v >> 31);
        r->pos += 3;
        return PACKZERO_OK;
    case 0xCE:
        if (remaining < 5) {
            break;
        }
        *negative = 0;
        *high = 0;
        *low = packzero_load_u32(p + 1);
        r->pos += 5;
        return PACKZERO_OK;
    case 0xD2:
        if (remaining < 5) {
            break;
        }
        v = packzero_load_u32(p + 1);
        *low = v;
        *high = 0U - (v >> 31);
        *negative = (int)(v >> 31);
        r->pos += 5;
        return PACKZERO_OK;
    case 0xCF:
        if (remaining < 9) {
            break;
        }
        *negative = 0;
        *high = packzero_load_u32(p + 1);
        *low = packzero_load_u32(p + 5);
        r->pos += 9;
        return PACKZERO_OK;
    case 0xD3:
        if (remaining < 9) {
            break;
        }
        *high = packzero_load_u32(p + 1);
        *low = packzero_load_u32(p + 5);
        *negative = ((*high & 0x80000000UL) != 0);
        r->pos += 9;
        return PACKZERO_OK;
    default:
        r->error = PACKZERO_ERR_TYPE;
        return PACKZERO_ERR_TYPE;
    }

    r->error = PACKZERO_ERR_TRUNCATED;
    return PACKZERO_ERR_TRUNCATED;
}

static int packzero_reader_integer(packzero_reader *r, int *negative, packzero_u32 *high, packzero_u32 *low)
{
    if (r->error != PACKZERO_OK) {
        return (int)r->error;
    }
    if (r->pos >= r->end) {
        r->error = PACKZERO_ERR_TRUNCATED;
        return PACKZERO_ERR_TRUNCATED;
    }
    return packzero_decode_integer_slow(r, negative, high, low);
}

static int packzero_reader_ext_header(packzero_reader *r, packzero_i8 *type, packzero_size_t *length, packzero_size_t *header)
{
    packzero_u8 b;
    packzero_u32 raw_length;
    packzero_size_t hdr;
    packzero_size_t remaining;

    if (r->error != PACKZERO_OK) {
        return (int)r->error;
    }
    if (r->pos >= r->end) {
        r->error = PACKZERO_ERR_TRUNCATED;
        return PACKZERO_ERR_TRUNCATED;
    }
    remaining = PACKZERO_READER_LEFT(r);
    b = r->pos[0];
    if (b >= 0xD4U && b <= 0xD8U) {
        if (remaining < 2) {
            r->error = PACKZERO_ERR_TRUNCATED;
            return PACKZERO_ERR_TRUNCATED;
        }
        hdr = 2;
        switch (b) {
        case 0xD4:
            raw_length = 1;
            break;
        case 0xD5:
            raw_length = 2;
            break;
        case 0xD6:
            raw_length = 4;
            break;
        case 0xD7:
            raw_length = 8;
            break;
        default:
            raw_length = 16;
            break;
        }
        *type = (packzero_i8)r->pos[1];
    } else if (b == 0xC7U) {
        if (remaining < 3) {
            r->error = PACKZERO_ERR_TRUNCATED;
            return PACKZERO_ERR_TRUNCATED;
        }
        hdr = 3;
        raw_length = (packzero_u32)r->pos[1];
        *type = (packzero_i8)r->pos[2];
    } else if (b == 0xC8U) {
        if (remaining < 4) {
            r->error = PACKZERO_ERR_TRUNCATED;
            return PACKZERO_ERR_TRUNCATED;
        }
        hdr = 4;
        raw_length = (packzero_u32)packzero_load_u16(r->pos + 1);
        *type = (packzero_i8)r->pos[3];
    } else if (b == 0xC9U) {
        if (remaining < 6) {
            r->error = PACKZERO_ERR_TRUNCATED;
            return PACKZERO_ERR_TRUNCATED;
        }
        hdr = 6;
        raw_length = packzero_load_u32(r->pos + 1);
        *type = (packzero_i8)r->pos[5];
    } else {
        r->error = PACKZERO_ERR_TYPE;
        return PACKZERO_ERR_TYPE;
    }
    if (!packzero_size_fits(raw_length)) {
        r->error = PACKZERO_ERR_RANGE;
        return PACKZERO_ERR_RANGE;
    }
    *length = (packzero_size_t)raw_length;
    *header = hdr;
    return PACKZERO_OK;
}

void packzero_writer_init(packzero_writer *w, void *buf, packzero_size_t cap)
{
    if (w == (packzero_writer *)0) {
        return;
    }
    w->buf = (packzero_u8 *)buf;
    w->cap = cap;
    w->pos = 0;
    w->error = PACKZERO_OK;
    if (buf == (void *)0 && cap != 0) {
        w->cap = 0;
        w->error = PACKZERO_ERR_ARG;
    }
}

packzero_error_t packzero_writer_error(const packzero_writer *w)
{
    if (w == (const packzero_writer *)0) {
        return PACKZERO_ERR_ARG;
    }
    return (packzero_error_t)w->error;
}

packzero_size_t packzero_writer_size(const packzero_writer *w)
{
    if (w == (const packzero_writer *)0) {
        return 0;
    }
    return w->pos;
}



void packzero_write_uint_slow(packzero_writer *w, packzero_u32 value)
{
    packzero_u8 *p;
    if (w == (packzero_writer *)0) {
        return;
    }
    if (value < 0x80UL) {
        p = packzero_writer_reserve(w, 1);
        if (p != (packzero_u8 *)0) {
            p[0] = (packzero_u8)value;
        }
    } else if (value <= 0xFFUL) {
        p = packzero_writer_reserve(w, 2);
        if (p != (packzero_u8 *)0) {
            p[0] = 0xCCU;
            p[1] = (packzero_u8)value;
        }
    } else if (value <= 0xFFFFUL) {
        p = packzero_writer_reserve(w, 3);
        if (p != (packzero_u8 *)0) {
            p[0] = 0xCDU;
            packzero_put_u16(p + 1, (packzero_u16)value);
        }
    } else {
        p = packzero_writer_reserve(w, 5);
        if (p != (packzero_u8 *)0) {
            p[0] = 0xCEU;
            packzero_put_u32(p + 1, value);
        }
    }
}

void packzero_write_int_slow(packzero_writer *w, packzero_i32 value)
{
    packzero_u8 *p;
    if (w == (packzero_writer *)0) {
        return;
    }
    if (value >= 0) {
        packzero_write_uint(w, (packzero_u32)value);
        return;
    }
    if (value >= -32) {
        p = packzero_writer_reserve(w, 1);
        if (p != (packzero_u8 *)0) {
            p[0] = (packzero_u8)value;
        }
    } else if (value >= -128) {
        p = packzero_writer_reserve(w, 2);
        if (p != (packzero_u8 *)0) {
            p[0] = 0xD0U;
            p[1] = (packzero_u8)value;
        }
    } else if (value >= -32768) {
        p = packzero_writer_reserve(w, 3);
        if (p != (packzero_u8 *)0) {
            p[0] = 0xD1U;
            packzero_put_u16(p + 1, (packzero_u16)value);
        }
    } else {
        p = packzero_writer_reserve(w, 5);
        if (p != (packzero_u8 *)0) {
            p[0] = 0xD2U;
            packzero_put_u32(p + 1, (packzero_u32)value);
        }
    }
}

#if PACKZERO_ENABLE_INT64
void packzero_write_u64(packzero_writer *w, packzero_u32 high, packzero_u32 low)
{
    packzero_u8 *p;
    if (w == (packzero_writer *)0) {
        return;
    }
    if (high == 0) {
        packzero_write_uint(w, low);
        return;
    }
    p = packzero_writer_reserve(w, 9);
    if (p == (packzero_u8 *)0) {
        return;
    }
    p[0] = 0xCFU;
    packzero_put_u32(p + 1, high);
    packzero_put_u32(p + 5, low);
}

void packzero_write_i64(packzero_writer *w, packzero_i32 high, packzero_u32 low)
{
    packzero_u8 *p;
    if (w == (packzero_writer *)0) {
        return;
    }
    if (high >= 0) {
        packzero_write_u64(w, (packzero_u32)high, low);
        return;
    }
    if (high == -1 && (low & 0x80000000UL) != 0) {
        packzero_write_int(w, (packzero_i32)low);
        return;
    }
    p = packzero_writer_reserve(w, 9);
    if (p == (packzero_u8 *)0) {
        return;
    }
    p[0] = 0xD3U;
    packzero_put_u32(p + 1, (packzero_u32)high);
    packzero_put_u32(p + 5, low);
}
#endif

#if PACKZERO_ENABLE_FLOAT
void packzero_write_float(packzero_writer *w, packzero_float_arg value)
{
    packzero_u8 *p;
    p = packzero_writer_reserve(w, 5);
    if (p == (packzero_u8 *)0) {
        return;
    }
    p[0] = 0xCAU;
    packzero_encode_float(p + 1, (float)value);
}

#if PACKZERO_ENABLE_FLOAT64
void packzero_write_double(packzero_writer *w, double value)
{
    packzero_u8 *p;
    p = packzero_writer_reserve(w, 9);
    if (p == (packzero_u8 *)0) {
        return;
    }
    p[0] = 0xCBU;
    packzero_encode_double(p + 1, value);
}
#endif
#endif

void packzero_write_str(packzero_writer *w, const void *bytes, packzero_size_t length)
{
    packzero_u8 *p;
    packzero_size_t header;
    packzero_u32 wide_length;
    packzero_u8 tag;

    if (w == (packzero_writer *)0) {
        return;
    }
    if (w->error != PACKZERO_OK) {
        return;
    }
    if (bytes == (const void *)0 && length != 0) {
        w->error = PACKZERO_ERR_ARG;
        return;
    }
    if (!packzero_length_is_wide(length)) {
        w->error = PACKZERO_ERR_RANGE;
        return;
    }
    wide_length = (packzero_u32)length;
    if (wide_length <= 31UL) {
        header = 1;
        tag = (packzero_u8)(0xA0U | (packzero_u8)length);
    } else if (wide_length <= 0xFFUL) {
        header = 2;
        tag = 0xD9U;
    } else if (wide_length <= 0xFFFFUL) {
        header = 3;
        tag = 0xDAU;
    } else {
        header = 5;
        tag = 0xDBU;
    }
    p = packzero_writer_reserve_block(w, header, length);
    if (p == (packzero_u8 *)0) {
        return;
    }
    p[0] = tag;
    if (header == 2) {
        p[1] = (packzero_u8)length;
    } else if (header == 3) {
        packzero_put_u16(p + 1, (packzero_u16)length);
    } else if (header == 5) {
        packzero_put_u32(p + 1, (packzero_u32)length);
    }
    if (length != 0) {
        packzero_copy_bytes(p + header, (const packzero_u8 *)bytes, length);
    }
}

void packzero_write_cstr(packzero_writer *w, const char *str)
{
    packzero_size_t length;
    if (w == (packzero_writer *)0) {
        return;
    }
    if (w->error != PACKZERO_OK) {
        return;
    }
    if (str == (const char *)0) {
        w->error = PACKZERO_ERR_ARG;
        return;
    }
    length = 0;
    while (str[length] != '\0') {
        length++;
    }
    packzero_write_str(w, str, length);
}

void packzero_write_bin(packzero_writer *w, const void *bytes, packzero_size_t length)
{
    packzero_u8 *p;
    packzero_size_t header;
    packzero_u32 wide_length;
    packzero_u8 tag;

    if (w == (packzero_writer *)0) {
        return;
    }
    if (w->error != PACKZERO_OK) {
        return;
    }
    if (bytes == (const void *)0 && length != 0) {
        w->error = PACKZERO_ERR_ARG;
        return;
    }
    if (!packzero_length_is_wide(length)) {
        w->error = PACKZERO_ERR_RANGE;
        return;
    }
    wide_length = (packzero_u32)length;
    if (wide_length <= 0xFFUL) {
        header = 2;
        tag = 0xC4U;
    } else if (wide_length <= 0xFFFFUL) {
        header = 3;
        tag = 0xC5U;
    } else {
        header = 5;
        tag = 0xC6U;
    }
    p = packzero_writer_reserve_block(w, header, length);
    if (p == (packzero_u8 *)0) {
        return;
    }
    p[0] = tag;
    if (header == 2) {
        p[1] = (packzero_u8)length;
    } else if (header == 3) {
        packzero_put_u16(p + 1, (packzero_u16)length);
    } else {
        packzero_put_u32(p + 1, (packzero_u32)length);
    }
    if (length != 0) {
        packzero_copy_bytes(p + header, (const packzero_u8 *)bytes, length);
    }
}

#if PACKZERO_ENABLE_EXT || PACKZERO_ENABLE_TIMESTAMP
static void packzero_writer_ext(packzero_writer *w, int type, const void *bytes, packzero_size_t length)
{
    packzero_u8 *p;
    packzero_size_t header;
    packzero_u32 wide_length;

    if (w == (packzero_writer *)0) {
        return;
    }
    if (w->error != PACKZERO_OK) {
        return;
    }
    if (type < -128 || type > 127) {
        w->error = PACKZERO_ERR_RANGE;
        return;
    }
    if (bytes == (const void *)0 && length != 0) {
        w->error = PACKZERO_ERR_ARG;
        return;
    }
    if (!packzero_length_is_wide(length)) {
        w->error = PACKZERO_ERR_RANGE;
        return;
    }
    wide_length = (packzero_u32)length;
    if (wide_length == 1) {
        header = 2;
    } else if (wide_length == 2) {
        header = 2;
    } else if (wide_length == 4) {
        header = 2;
    } else if (wide_length == 8) {
        header = 2;
    } else if (wide_length == 16) {
        header = 2;
    } else if (wide_length <= 0xFFUL) {
        header = 3;
    } else if (wide_length <= 0xFFFFUL) {
        header = 4;
    } else {
        header = 6;
    }
    p = packzero_writer_reserve_block(w, header, length);
    if (p == (packzero_u8 *)0) {
        return;
    }
    if (header == 2) {
        if (length == 1) {
            p[0] = 0xD4U;
        } else if (length == 2) {
            p[0] = 0xD5U;
        } else if (length == 4) {
            p[0] = 0xD6U;
        } else if (length == 8) {
            p[0] = 0xD7U;
        } else {
            p[0] = 0xD8U;
        }
        p[1] = (packzero_u8)type;
    } else if (header == 3) {
        p[0] = 0xC7U;
        p[1] = (packzero_u8)length;
        p[2] = (packzero_u8)type;
    } else if (header == 4) {
        p[0] = 0xC8U;
        packzero_put_u16(p + 1, (packzero_u16)length);
        p[3] = (packzero_u8)type;
    } else {
        p[0] = 0xC9U;
        packzero_put_u32(p + 1, (packzero_u32)length);
        p[5] = (packzero_u8)type;
    }
    if (length != 0) {
        packzero_copy_bytes(p + header, (const packzero_u8 *)bytes, length);
    }
}
#endif

#if PACKZERO_ENABLE_EXT
void packzero_write_ext(packzero_writer *w, int type, const void *bytes, packzero_size_t length)
{
    packzero_writer_ext(w, type, bytes, length);
}
#endif

void packzero_write_array_header_slow(packzero_writer *w, packzero_size_t count)
{
    packzero_u8 *p;
    packzero_size_t header;
    packzero_u32 wide_count;
    if (!packzero_length_is_wide(count)) {
        w->error = PACKZERO_ERR_RANGE;
        return;
    }
    wide_count = (packzero_u32)count;
    if (wide_count <= 15UL) {
        header = 1;
    } else if (wide_count <= 0xFFFFUL) {
        header = 3;
    } else {
        header = 5;
    }
    p = packzero_writer_reserve(w, header);
    if (p == (packzero_u8 *)0) {
        return;
    }
    if (header == 1) {
        p[0] = (packzero_u8)(0x90U | (packzero_u8)count);
    } else if (header == 3) {
        p[0] = 0xDCU;
        packzero_put_u16(p + 1, (packzero_u16)count);
    } else {
        p[0] = 0xDDU;
        packzero_put_u32(p + 1, (packzero_u32)count);
    }
}

void packzero_write_map_header_slow(packzero_writer *w, packzero_size_t count)
{
    packzero_u8 *p;
    packzero_size_t header;
    packzero_u32 wide_count;
    if (!packzero_length_is_wide(count)) {
        w->error = PACKZERO_ERR_RANGE;
        return;
    }
    wide_count = (packzero_u32)count;
    if (wide_count <= 15UL) {
        header = 1;
    } else if (wide_count <= 0xFFFFUL) {
        header = 3;
    } else {
        header = 5;
    }
    p = packzero_writer_reserve(w, header);
    if (p == (packzero_u8 *)0) {
        return;
    }
    if (header == 1) {
        p[0] = (packzero_u8)(0x80U | (packzero_u8)count);
    } else if (header == 3) {
        p[0] = 0xDEU;
        packzero_put_u16(p + 1, (packzero_u16)count);
    } else {
        p[0] = 0xDFU;
        packzero_put_u32(p + 1, (packzero_u32)count);
    }
}

#if PACKZERO_ENABLE_TIMESTAMP
void packzero_write_timestamp(packzero_writer *w, packzero_i32 sec_high, packzero_u32 sec_low, packzero_u32 nsec)
{
    packzero_u8 raw[12];
    packzero_u32 high;

    if (w == (packzero_writer *)0) {
        return;
    }
    if (w->error != PACKZERO_OK) {
        return;
    }
    if (nsec > 999999999UL) {
        w->error = PACKZERO_ERR_RANGE;
        return;
    }
    if (sec_high == 0 && nsec == 0) {
        packzero_put_u32(raw, sec_low);
        packzero_writer_ext(w, -1, raw, 4);
        return;
    }
    if (sec_high >= 0 && sec_high <= 3) {
        high = (nsec << 2) | (packzero_u32)sec_high;
        packzero_put_u32(raw, high);
        packzero_put_u32(raw + 4, sec_low);
        packzero_writer_ext(w, -1, raw, 8);
        return;
    }
    packzero_put_u32(raw, nsec);
    packzero_put_u32(raw + 4, (packzero_u32)sec_high);
    packzero_put_u32(raw + 8, sec_low);
    packzero_writer_ext(w, -1, raw, 12);
}
#endif

void packzero_reader_init(packzero_reader *r, const void *buf, packzero_size_t len)
{
    if (r == (packzero_reader *)0) {
        return;
    }
    r->pos = (const packzero_u8 *)buf;
    r->end = (const packzero_u8 *)buf;
    r->error = PACKZERO_OK;
    if (buf == (const void *)0) {
        if (len != 0) {
            r->error = PACKZERO_ERR_ARG;
        }
        return;
    }
    r->end = r->pos + len;
}

packzero_error_t packzero_reader_error(const packzero_reader *r)
{
    if (r == (const packzero_reader *)0) {
        return PACKZERO_ERR_ARG;
    }
    return (packzero_error_t)r->error;
}

packzero_size_t packzero_reader_remaining(const packzero_reader *r)
{
    if (r == (const packzero_reader *)0) {
        return 0;
    }
    return PACKZERO_READER_LEFT(r);
}

int packzero_peek_type(const packzero_reader *r)
{
    packzero_u8 b;
    if (r == (const packzero_reader *)0) {
        return PACKZERO_ERR_ARG;
    }
    if (r->error != PACKZERO_OK) {
        return (int)r->error;
    }
    if (r->pos >= r->end) {
        return PACKZERO_ERR_TRUNCATED;
    }
    b = r->pos[0];
    if (b <= 0x7FU) {
        return PACKZERO_TYPE_UINT;
    }
    if (b <= 0x8FU) {
        return PACKZERO_TYPE_MAP;
    }
    if (b <= 0x9FU) {
        return PACKZERO_TYPE_ARRAY;
    }
    if (b <= 0xBFU) {
        return PACKZERO_TYPE_STR;
    }
    if (b == 0xC0U) {
        return PACKZERO_TYPE_NIL;
    }
    if (b == 0xC1U) {
        return PACKZERO_ERR_FORMAT;
    }
    if (b <= 0xC3U) {
        return PACKZERO_TYPE_BOOL;
    }
    if (b <= 0xC6U) {
        return PACKZERO_TYPE_BIN;
    }
    if (b <= 0xC9U) {
        return PACKZERO_TYPE_EXT;
    }
    if (b == 0xCAU) {
        return PACKZERO_TYPE_FLOAT;
    }
    if (b == 0xCBU) {
        return PACKZERO_TYPE_DOUBLE;
    }
    if (b <= 0xCFU) {
        return PACKZERO_TYPE_UINT;
    }
    if (b <= 0xD3U) {
        return PACKZERO_TYPE_INT;
    }
    if (b <= 0xD8U) {
        return PACKZERO_TYPE_EXT;
    }
    if (b <= 0xDBU) {
        return PACKZERO_TYPE_STR;
    }
    if (b <= 0xDDU) {
        return PACKZERO_TYPE_ARRAY;
    }
    if (b <= 0xDFU) {
        return PACKZERO_TYPE_MAP;
    }
    return PACKZERO_TYPE_INT;
}



int packzero_read_uint_slow(packzero_reader *r, packzero_u32 *out)
{
    const packzero_u8 *p;
    packzero_u8 b;
    packzero_u32 v;
    packzero_size_t remaining;
    int negative;
    packzero_u32 hi;
    packzero_u32 lo;
    int rc;

    remaining = PACKZERO_READER_LEFT(r);
    if (remaining == 0) {
        r->error = PACKZERO_ERR_TRUNCATED;
        return PACKZERO_ERR_TRUNCATED;
    }
    p = r->pos;
    b = *p;

    if (b >= 0xE0U) {
        r->error = PACKZERO_ERR_RANGE;
        return PACKZERO_ERR_RANGE;
    }

    switch (b) {
    case 0xCC:
        if (remaining < 2) {
            break;
        }
        *out = (packzero_u32)p[1];
        r->pos += 2;
        return PACKZERO_OK;
    case 0xCD:
        if (remaining < 3) {
            break;
        }
        *out = (packzero_u32)packzero_load_u16(p + 1);
        r->pos += 3;
        return PACKZERO_OK;
    case 0xCE:
        if (remaining < 5) {
            break;
        }
        *out = packzero_load_u32(p + 1);
        r->pos += 5;
        return PACKZERO_OK;
    case 0xD0:
        if (remaining < 2) {
            break;
        }
        if ((packzero_i8)p[1] < 0) {
            r->error = PACKZERO_ERR_RANGE;
            return PACKZERO_ERR_RANGE;
        }
        *out = (packzero_u32)(packzero_i32)(packzero_i8)p[1];
        r->pos += 2;
        return PACKZERO_OK;
    case 0xD1:
        if (remaining < 3) {
            break;
        }
        v = (packzero_u32)(packzero_i32)(packzero_i16)packzero_load_u16(p + 1);
        if (v > 0x7FFFFFFFUL) {
            r->error = PACKZERO_ERR_RANGE;
            return PACKZERO_ERR_RANGE;
        }
        *out = v;
        r->pos += 3;
        return PACKZERO_OK;
    case 0xD2:
        if (remaining < 5) {
            break;
        }
        v = packzero_load_u32(p + 1);
        if (v > 0x7FFFFFFFUL) {
            r->error = PACKZERO_ERR_RANGE;
            return PACKZERO_ERR_RANGE;
        }
        *out = v;
        r->pos += 5;
        return PACKZERO_OK;
    case 0xCF:
    case 0xD3:
        rc = packzero_decode_integer_slow(r, &negative, &hi, &lo);
        if (rc != PACKZERO_OK) {
            return rc;
        }
        if (negative != 0 || hi != 0) {
            r->error = PACKZERO_ERR_RANGE;
            return PACKZERO_ERR_RANGE;
        }
        *out = lo;
        return PACKZERO_OK;
    default:
        r->error = PACKZERO_ERR_TYPE;
        return PACKZERO_ERR_TYPE;
    }

    r->error = PACKZERO_ERR_TRUNCATED;
    return PACKZERO_ERR_TRUNCATED;
}

int packzero_read_int_slow(packzero_reader *r, packzero_i32 *out)
{
    const packzero_u8 *p;
    packzero_u8 b;
    packzero_u32 v;
    packzero_size_t remaining;
    int negative;
    packzero_u32 hi;
    packzero_u32 lo;
    int rc;

    remaining = PACKZERO_READER_LEFT(r);
    if (remaining == 0) {
        r->error = PACKZERO_ERR_TRUNCATED;
        return PACKZERO_ERR_TRUNCATED;
    }
    p = r->pos;
    b = *p;

    switch (b) {
    case 0xCC:
        if (remaining < 2) {
            break;
        }
        *out = (packzero_i32)p[1];
        r->pos += 2;
        return PACKZERO_OK;
    case 0xD0:
        if (remaining < 2) {
            break;
        }
        *out = (packzero_i32)(packzero_i8)p[1];
        r->pos += 2;
        return PACKZERO_OK;
    case 0xCD:
        if (remaining < 3) {
            break;
        }
        *out = (packzero_i32)packzero_load_u16(p + 1);
        r->pos += 3;
        return PACKZERO_OK;
    case 0xD1:
        if (remaining < 3) {
            break;
        }
        *out = (packzero_i32)(packzero_i16)packzero_load_u16(p + 1);
        r->pos += 3;
        return PACKZERO_OK;
    case 0xD2:
        if (remaining < 5) {
            break;
        }
        *out = (packzero_i32)packzero_load_u32(p + 1);
        r->pos += 5;
        return PACKZERO_OK;
    case 0xCE:
        if (remaining < 5) {
            break;
        }
        v = packzero_load_u32(p + 1);
        if (v > 0x7FFFFFFFUL) {
            r->error = PACKZERO_ERR_RANGE;
            return PACKZERO_ERR_RANGE;
        }
        *out = (packzero_i32)v;
        r->pos += 5;
        return PACKZERO_OK;
    case 0xCF:
    case 0xD3:
        rc = packzero_decode_integer_slow(r, &negative, &hi, &lo);
        if (rc != PACKZERO_OK) {
            return rc;
        }
        if (negative != 0) {
            if (hi != 0xFFFFFFFFUL || lo < 0x80000000UL) {
                r->error = PACKZERO_ERR_RANGE;
                return PACKZERO_ERR_RANGE;
            }
        } else {
            if (hi != 0 || lo > 0x7FFFFFFFUL) {
                r->error = PACKZERO_ERR_RANGE;
                return PACKZERO_ERR_RANGE;
            }
        }
        *out = (packzero_i32)lo;
        return PACKZERO_OK;
    default:
        r->error = PACKZERO_ERR_TYPE;
        return PACKZERO_ERR_TYPE;
    }

    r->error = PACKZERO_ERR_TRUNCATED;
    return PACKZERO_ERR_TRUNCATED;
}

#if PACKZERO_ENABLE_INT64
int packzero_read_u64(packzero_reader *r, packzero_u32 *high, packzero_u32 *low)
{
    int rc;
    int negative;
    packzero_u32 hi;
    packzero_u32 lo;
    if (r == (packzero_reader *)0) {
        return PACKZERO_ERR_ARG;
    }
    if (high == (packzero_u32 *)0 || low == (packzero_u32 *)0) {
        r->error = PACKZERO_ERR_ARG;
        return PACKZERO_ERR_ARG;
    }
    rc = packzero_reader_integer(r, &negative, &hi, &lo);
    if (rc != PACKZERO_OK) {
        return rc;
    }
    if (negative != 0) {
        r->error = PACKZERO_ERR_RANGE;
        return PACKZERO_ERR_RANGE;
    }
    *high = hi;
    *low = lo;
    return PACKZERO_OK;
}

int packzero_read_i64(packzero_reader *r, packzero_i32 *high, packzero_u32 *low)
{
    int rc;
    int negative;
    packzero_u32 hi;
    packzero_u32 lo;
    if (r == (packzero_reader *)0) {
        return PACKZERO_ERR_ARG;
    }
    if (high == (packzero_i32 *)0 || low == (packzero_u32 *)0) {
        r->error = PACKZERO_ERR_ARG;
        return PACKZERO_ERR_ARG;
    }
    rc = packzero_reader_integer(r, &negative, &hi, &lo);
    if (rc != PACKZERO_OK) {
        return rc;
    }
    *high = (packzero_i32)hi;
    *low = lo;
    return PACKZERO_OK;
}
#endif

#if PACKZERO_ENABLE_FLOAT
int packzero_read_float(packzero_reader *r, float *out)
{
    const packzero_u8 *p;
    packzero_u8 b;
    if (r == (packzero_reader *)0) {
        return PACKZERO_ERR_ARG;
    }
    if (out == (float *)0) {
        r->error = PACKZERO_ERR_ARG;
        return PACKZERO_ERR_ARG;
    }
    if (r->error != PACKZERO_OK) {
        return (int)r->error;
    }
    if (r->pos >= r->end) {
        r->error = PACKZERO_ERR_TRUNCATED;
        return PACKZERO_ERR_TRUNCATED;
    }
    b = r->pos[0];
    if (b != 0xCAU) {
        r->error = PACKZERO_ERR_TYPE;
        return PACKZERO_ERR_TYPE;
    }
    if (PACKZERO_READER_LEFT(r) < 5) {
        r->error = PACKZERO_ERR_TRUNCATED;
        return PACKZERO_ERR_TRUNCATED;
    }
    p = packzero_reader_take(r, 5);
    *out = packzero_decode_float(p + 1);
    return PACKZERO_OK;
}

#if PACKZERO_ENABLE_FLOAT64
int packzero_read_double(packzero_reader *r, double *out)
{
    const packzero_u8 *p;
    packzero_u8 b;
    if (r == (packzero_reader *)0) {
        return PACKZERO_ERR_ARG;
    }
    if (out == (double *)0) {
        r->error = PACKZERO_ERR_ARG;
        return PACKZERO_ERR_ARG;
    }
    if (r->error != PACKZERO_OK) {
        return (int)r->error;
    }
    if (r->pos >= r->end) {
        r->error = PACKZERO_ERR_TRUNCATED;
        return PACKZERO_ERR_TRUNCATED;
    }
    b = r->pos[0];
    if (b == 0xCAU) {
        if (PACKZERO_READER_LEFT(r) < 5) {
            r->error = PACKZERO_ERR_TRUNCATED;
            return PACKZERO_ERR_TRUNCATED;
        }
        p = packzero_reader_take(r, 5);
        *out = (double)packzero_decode_float(p + 1);
        return PACKZERO_OK;
    }
    if (b == 0xCBU) {
        if (PACKZERO_READER_LEFT(r) < 9) {
            r->error = PACKZERO_ERR_TRUNCATED;
            return PACKZERO_ERR_TRUNCATED;
        }
        p = packzero_reader_take(r, 9);
        *out = packzero_decode_double(p + 1);
        return PACKZERO_OK;
    }
    r->error = PACKZERO_ERR_TYPE;
    return PACKZERO_ERR_TYPE;
}
#endif
#endif

int packzero_read_str_slow(packzero_reader *r, const packzero_u8 **out_data, packzero_size_t *length)
{
    packzero_u8 b;
    packzero_u32 raw_length;
    packzero_size_t header;
    packzero_size_t remaining;

    if (r->pos >= r->end) {
        r->error = PACKZERO_ERR_TRUNCATED;
        return PACKZERO_ERR_TRUNCATED;
    }
    remaining = PACKZERO_READER_LEFT(r);
    b = r->pos[0];
    if (b >= 0xA0U && b <= 0xBFU) {
        header = 1;
        raw_length = (packzero_u32)(b & 0x1FU);
    } else if (b == 0xD9U) {
        if (remaining < 2) {
            r->error = PACKZERO_ERR_TRUNCATED;
            return PACKZERO_ERR_TRUNCATED;
        }
        header = 2;
        raw_length = (packzero_u32)r->pos[1];
    } else if (b == 0xDAU) {
        if (remaining < 3) {
            r->error = PACKZERO_ERR_TRUNCATED;
            return PACKZERO_ERR_TRUNCATED;
        }
        header = 3;
        raw_length = (packzero_u32)packzero_load_u16(r->pos + 1);
    } else if (b == 0xDBU) {
        if (remaining < 5) {
            r->error = PACKZERO_ERR_TRUNCATED;
            return PACKZERO_ERR_TRUNCATED;
        }
        header = 5;
        raw_length = packzero_load_u32(r->pos + 1);
    } else {
        r->error = PACKZERO_ERR_TYPE;
        return PACKZERO_ERR_TYPE;
    }
    if (!packzero_size_fits(raw_length)) {
        r->error = PACKZERO_ERR_RANGE;
        return PACKZERO_ERR_RANGE;
    }
    if ((packzero_size_t)raw_length > (packzero_size_t)(remaining - header)) {
        r->error = PACKZERO_ERR_TRUNCATED;
        return PACKZERO_ERR_TRUNCATED;
    }
    r->pos += header;
    *out_data = r->pos;
    *length = (packzero_size_t)raw_length;
    r->pos += (packzero_size_t)raw_length;
    return PACKZERO_OK;
}

int packzero_read_bin_slow(packzero_reader *r, const packzero_u8 **out_data, packzero_size_t *length)
{
    packzero_u8 b;
    packzero_u32 raw_length;
    packzero_size_t header;
    packzero_size_t remaining;

    if (r->pos >= r->end) {
        r->error = PACKZERO_ERR_TRUNCATED;
        return PACKZERO_ERR_TRUNCATED;
    }
    remaining = PACKZERO_READER_LEFT(r);
    b = r->pos[0];
    if (b == 0xC4U) {
        if (remaining < 2) {
            r->error = PACKZERO_ERR_TRUNCATED;
            return PACKZERO_ERR_TRUNCATED;
        }
        header = 2;
        raw_length = (packzero_u32)r->pos[1];
    } else if (b == 0xC5U) {
        if (remaining < 3) {
            r->error = PACKZERO_ERR_TRUNCATED;
            return PACKZERO_ERR_TRUNCATED;
        }
        header = 3;
        raw_length = (packzero_u32)packzero_load_u16(r->pos + 1);
    } else if (b == 0xC6U) {
        if (remaining < 5) {
            r->error = PACKZERO_ERR_TRUNCATED;
            return PACKZERO_ERR_TRUNCATED;
        }
        header = 5;
        raw_length = packzero_load_u32(r->pos + 1);
    } else {
        r->error = PACKZERO_ERR_TYPE;
        return PACKZERO_ERR_TYPE;
    }
    if (!packzero_size_fits(raw_length)) {
        r->error = PACKZERO_ERR_RANGE;
        return PACKZERO_ERR_RANGE;
    }
    if ((packzero_size_t)raw_length > (packzero_size_t)(remaining - header)) {
        r->error = PACKZERO_ERR_TRUNCATED;
        return PACKZERO_ERR_TRUNCATED;
    }
    r->pos += header;
    *out_data = r->pos;
    *length = (packzero_size_t)raw_length;
    r->pos += (packzero_size_t)raw_length;
    return PACKZERO_OK;
}

#if PACKZERO_ENABLE_EXT
int packzero_read_ext(packzero_reader *r, packzero_i8 *type, const packzero_u8 **out_data, packzero_size_t *length)
{
    packzero_i8 ext_type;
    packzero_size_t payload_length;
    packzero_size_t header;
    int rc;

    if (r == (packzero_reader *)0) {
        return PACKZERO_ERR_ARG;
    }
    if (type == (packzero_i8 *)0 || out_data == (const packzero_u8 **)0 || length == (packzero_size_t *)0) {
        r->error = PACKZERO_ERR_ARG;
        return PACKZERO_ERR_ARG;
    }
    rc = packzero_reader_ext_header(r, &ext_type, &payload_length, &header);
    if (rc != PACKZERO_OK) {
        return rc;
    }
    if (payload_length > (PACKZERO_READER_LEFT(r) - header)) {
        r->error = PACKZERO_ERR_TRUNCATED;
        return PACKZERO_ERR_TRUNCATED;
    }
    r->pos += header;
    *type = ext_type;
    *out_data = r->pos;
    *length = payload_length;
    r->pos += payload_length;
    return PACKZERO_OK;
}
#endif

int packzero_read_array_header_slow(packzero_reader *r, packzero_size_t *count)
{
    packzero_u8 b;
    packzero_u32 raw_count;
    packzero_size_t header;
    packzero_size_t remaining;

    if (r->pos >= r->end) {
        r->error = PACKZERO_ERR_TRUNCATED;
        return PACKZERO_ERR_TRUNCATED;
    }
    remaining = PACKZERO_READER_LEFT(r);
    b = r->pos[0];
    if (b >= 0x90U && b <= 0x9FU) {
        header = 1;
        raw_count = (packzero_u32)(b & 0x0FU);
    } else if (b == 0xDCU) {
        if (remaining < 3) {
            r->error = PACKZERO_ERR_TRUNCATED;
            return PACKZERO_ERR_TRUNCATED;
        }
        header = 3;
        raw_count = (packzero_u32)packzero_load_u16(r->pos + 1);
    } else if (b == 0xDDU) {
        if (remaining < 5) {
            r->error = PACKZERO_ERR_TRUNCATED;
            return PACKZERO_ERR_TRUNCATED;
        }
        header = 5;
        raw_count = packzero_load_u32(r->pos + 1);
    } else {
        r->error = PACKZERO_ERR_TYPE;
        return PACKZERO_ERR_TYPE;
    }
    if (!packzero_size_fits(raw_count)) {
        r->error = PACKZERO_ERR_RANGE;
        return PACKZERO_ERR_RANGE;
    }
    r->pos += header;
    *count = (packzero_size_t)raw_count;
    return PACKZERO_OK;
}

int packzero_read_map_header_slow(packzero_reader *r, packzero_size_t *count)
{
    packzero_u8 b;
    packzero_u32 raw_count;
    packzero_size_t header;
    packzero_size_t remaining;

    if (r->pos >= r->end) {
        r->error = PACKZERO_ERR_TRUNCATED;
        return PACKZERO_ERR_TRUNCATED;
    }
    remaining = PACKZERO_READER_LEFT(r);
    b = r->pos[0];
    if (b >= 0x80U && b <= 0x8FU) {
        header = 1;
        raw_count = (packzero_u32)(b & 0x0FU);
    } else if (b == 0xDEU) {
        if (remaining < 3) {
            r->error = PACKZERO_ERR_TRUNCATED;
            return PACKZERO_ERR_TRUNCATED;
        }
        header = 3;
        raw_count = (packzero_u32)packzero_load_u16(r->pos + 1);
    } else if (b == 0xDFU) {
        if (remaining < 5) {
            r->error = PACKZERO_ERR_TRUNCATED;
            return PACKZERO_ERR_TRUNCATED;
        }
        header = 5;
        raw_count = packzero_load_u32(r->pos + 1);
    } else {
        r->error = PACKZERO_ERR_TYPE;
        return PACKZERO_ERR_TYPE;
    }
    if (!packzero_size_fits(raw_count)) {
        r->error = PACKZERO_ERR_RANGE;
        return PACKZERO_ERR_RANGE;
    }
    r->pos += header;
    *count = (packzero_size_t)raw_count;
    return PACKZERO_OK;
}

#if PACKZERO_ENABLE_TIMESTAMP
/**
 * @brief Parses and validates a timestamp extension header.
 * @param r Reader context positioned on an extension tag.
 * @return A negative error code, or the header length in the upper bits and the payload
 *         length in the low eight bits on success.
 * @note Packing both lengths into the return value keeps every temporary inside the helper,
 *       so the caller holds no addressable slot across the call and its stack frame stays small.
 */
static int packzero_reader_timestamp_header(packzero_reader *r)
{
    packzero_i8 ext_type;
    packzero_size_t payload_length;
    packzero_size_t header;

    if (packzero_reader_ext_header(r, &ext_type, &payload_length, &header) != PACKZERO_OK) {
        return (int)r->error;
    }
    if (ext_type != (packzero_i8)-1) {
        r->error = PACKZERO_ERR_TYPE;
        return PACKZERO_ERR_TYPE;
    }
    if (payload_length != 4 && payload_length != 8 && payload_length != 12) {
        r->error = PACKZERO_ERR_FORMAT;
        return PACKZERO_ERR_FORMAT;
    }
    return (int)(((packzero_u32)header << 8) | (packzero_u32)payload_length);
}

int packzero_read_timestamp(packzero_reader *r, packzero_i32 *sec_high, packzero_u32 *sec_low, packzero_u32 *nsec)
{
    const packzero_u8 *p;
    packzero_u32 ns;
    packzero_u32 packed;
    int hdr;

    if (r == (packzero_reader *)0) {
        return PACKZERO_ERR_ARG;
    }
    if (sec_high == (packzero_i32 *)0 || sec_low == (packzero_u32 *)0 || nsec == (packzero_u32 *)0) {
        r->error = PACKZERO_ERR_ARG;
        return PACKZERO_ERR_ARG;
    }
    hdr = packzero_reader_timestamp_header(r);
    if (hdr < 0) {
        return hdr;
    }
    packed = (packzero_u32)hdr;
    if ((packzero_size_t)(packed & 0xFFUL) > (packzero_size_t)(PACKZERO_READER_LEFT(r) - (packzero_size_t)(packed >> 8))) {
        r->error = PACKZERO_ERR_TRUNCATED;
        return PACKZERO_ERR_TRUNCATED;
    }
    p = r->pos + (packzero_size_t)(packed >> 8);
    if ((packed & 0xFFUL) == 4UL) {
        *sec_high = 0;
        *sec_low = packzero_load_u32(p);
        ns = 0;
    } else if ((packed & 0xFFUL) == 8UL) {
        packzero_u32 hi = packzero_load_u32(p);
        ns = hi >> 2;
        *sec_high = (packzero_i32)(hi & 3UL);
        *sec_low = packzero_load_u32(p + 4);
    } else {
        ns = packzero_load_u32(p);
        *sec_high = (packzero_i32)packzero_load_u32(p + 4);
        *sec_low = packzero_load_u32(p + 8);
    }
    if (ns > 999999999UL) {
        r->error = PACKZERO_ERR_RANGE;
        return PACKZERO_ERR_RANGE;
    }
    r->pos = p + (packzero_size_t)(packed & 0xFFUL);
    *nsec = ns;
    return PACKZERO_OK;
}
#endif

int packzero_skip(packzero_reader *r)
{
    packzero_u32 pending;
    packzero_u32 children;
    packzero_size_t count;
    packzero_size_t header;
    packzero_size_t length;
    packzero_i8 ext_type;
    const packzero_u8 *ptr;
    packzero_u32 wide_count;
    int type;
    int rc;

    if (r == (packzero_reader *)0) {
        return PACKZERO_ERR_ARG;
    }
    if (r->error != PACKZERO_OK) {
        return (int)r->error;
    }
    header = 0;
    length = 0;
    wide_count = 0;
    pending = 1;
    while (pending != 0) {
        type = packzero_peek_type(r);
        if (type < 0) {
            r->error = (signed char)type;
            return type;
        }
        rc = PACKZERO_OK;
        switch (type) {
        case PACKZERO_TYPE_NIL:
            ptr = packzero_reader_take(r, 1);
            if (ptr == (const packzero_u8 *)0) {
                rc = (int)r->error;
            }
            pending--;
            break;
        case PACKZERO_TYPE_BOOL:
            ptr = packzero_reader_take(r, 1);
            if (ptr == (const packzero_u8 *)0) {
                rc = (int)r->error;
            }
            pending--;
            break;
        case PACKZERO_TYPE_UINT:
        case PACKZERO_TYPE_INT:
            {
                int negative;
                packzero_u32 hi;
                packzero_u32 lo;
                rc = packzero_reader_integer(r, &negative, &hi, &lo);
                pending--;
            }
            break;
        case PACKZERO_TYPE_FLOAT:
            ptr = packzero_reader_take(r, 5);
            if (ptr == (const packzero_u8 *)0) {
                rc = (int)r->error;
            }
            pending--;
            break;
        case PACKZERO_TYPE_DOUBLE:
            ptr = packzero_reader_take(r, 9);
            if (ptr == (const packzero_u8 *)0) {
                rc = (int)r->error;
            }
            pending--;
            break;
        case PACKZERO_TYPE_STR:
            rc = packzero_read_str(r, &ptr, &length);
            pending--;
            break;
        case PACKZERO_TYPE_BIN:
            rc = packzero_read_bin(r, &ptr, &length);
            pending--;
            break;
        case PACKZERO_TYPE_EXT:
            rc = packzero_reader_ext_header(r, &ext_type, &length, &header);
            if (rc == PACKZERO_OK) {
                if (length > (PACKZERO_READER_LEFT(r) - header)) {
                    r->error = PACKZERO_ERR_TRUNCATED;
                    rc = PACKZERO_ERR_TRUNCATED;
                } else {
                    r->pos += header + length;
                }
            }
            pending--;
            break;
        case PACKZERO_TYPE_ARRAY:
            rc = packzero_read_array_header(r, &count);
            if (rc == PACKZERO_OK) {
                children = (packzero_u32)count;
                if (children == 0) {
                    pending--;
                } else {
                    if (pending - 1 > 0xFFFFFFFFUL - children) {
                        r->error = PACKZERO_ERR_OVERFLOW;
                        rc = PACKZERO_ERR_OVERFLOW;
                    } else {
                        pending = pending - 1 + children;
                    }
                }
            }
            break;
        case PACKZERO_TYPE_MAP:
            rc = packzero_read_map_header(r, &count);
            if (rc == PACKZERO_OK) {
                wide_count = (packzero_u32)count;
                if (wide_count > 0x7FFFFFFFUL) {
                    r->error = PACKZERO_ERR_OVERFLOW;
                    rc = PACKZERO_ERR_OVERFLOW;
                } else {
                    children = wide_count * 2UL;
                    if (children == 0) {
                        pending--;
                    } else if (pending - 1 > 0xFFFFFFFFUL - children) {
                        r->error = PACKZERO_ERR_OVERFLOW;
                        rc = PACKZERO_ERR_OVERFLOW;
                    } else {
                        pending = pending - 1 + children;
                    }
                }
            }
            break;
        default:
            r->error = PACKZERO_ERR_FORMAT;
            rc = PACKZERO_ERR_FORMAT;
            break;
        }
        if (rc != PACKZERO_OK) {
            return rc;
        }
    }
    return PACKZERO_OK;
}

int packzero_validate(const void *buf, packzero_size_t len)
{
    packzero_reader r;
    int rc;
    packzero_reader_init(&r, buf, len);
    rc = packzero_skip(&r);
    if (rc != PACKZERO_OK) {
        return rc;
    }
    if (packzero_reader_remaining(&r) != 0) {
        return PACKZERO_ERR_FORMAT;
    }
    return PACKZERO_OK;
}

#if PACKZERO_ENABLE_ERROR_STRING
const char * packzero_error_string(packzero_error_t error)
{
    switch (error) {
    case PACKZERO_OK:
        return "ok";
    case PACKZERO_ERR_ARG:
        return "argument";
    case PACKZERO_ERR_TRUNCATED:
        return "truncated";
    case PACKZERO_ERR_NO_SPACE:
        return "no_space";
    case PACKZERO_ERR_TYPE:
        return "type";
    case PACKZERO_ERR_RANGE:
        return "range";
    case PACKZERO_ERR_FORMAT:
        return "format";
    case PACKZERO_ERR_OVERFLOW:
        return "overflow";
    default:
        return "unknown";
    }
}
#endif
