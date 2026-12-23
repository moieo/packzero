/**
 * @file packzero.h
 * @brief Zero-allocation MessagePack serializer/deserializer for 8/16/32/64-bit MCUs, servers and everything in between.
 * @version 1.0.0
 * @license MIT
 *
 * The implementation uses ANSI C89 function definitions so that it compiles on
 * MSVC, clang-cl, GCC, LLVM/clang, Keil MDK (AC5/AC6), Keil C51/C251, SDCC and
 * the full IAR family.  The brace and indentation style of the original K&R
 * definitions is preserved.  No heap, no recursion and no global state are
 * used, so every writer/reader pair is independent: any number of threads or
 * RTOS tasks may encode/decode concurrently without locks.  A standard memcpy()
 * is used only for payload copies of 32 bytes or more and can be disabled.
 * Hot single-byte paths are exposed as static inline functions and the slow
 * paths remain regular functions, keeping callers fast without increasing the
 * link footprint of unused features.
 * Every public function and type starts with packzero; feature macros use PACKZERO_.
 */
#ifndef PACKZERO_H
#define PACKZERO_H

#include <limits.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PACKZERO_VERSION_MAJOR 1
#define PACKZERO_VERSION_MINOR 0
#define PACKZERO_VERSION_PATCH 0

#if UCHAR_MAX != 0xFF
#error "packzero requires 8-bit unsigned char"
#endif

#if USHRT_MAX == 0xFFFFU
typedef unsigned short packzero_u16;
typedef short packzero_i16;
#elif UINT_MAX == 0xFFFFU
typedef unsigned int packzero_u16;
typedef int packzero_i16;
#else
#error "packzero requires a 16-bit unsigned integer type"
#endif

#if UINT_MAX == 0xFFFFFFFFU
typedef unsigned int packzero_u32;
typedef int packzero_i32;
#elif ULONG_MAX == 0xFFFFFFFFUL
typedef unsigned long packzero_u32;
typedef long packzero_i32;
#else
#error "packzero requires a 32-bit unsigned integer type"
#endif

typedef unsigned char packzero_u8;
typedef signed char packzero_i8;

/**
 * @brief Unsigned type used for lengths, counts and buffer capacity.
 * @note Defaults to unsigned int: 16-bit on C51/SDCC mcs51/AVR, 32-bit on
 *       ARM/RISC-V/x86. Define PACKZERO_SIZE_TYPE as packzero_u32 before including
 *       this header when a 16-bit-int target needs buffers larger than 64 KiB.
 */
#ifndef PACKZERO_SIZE_TYPE
#define PACKZERO_SIZE_TYPE unsigned int
#endif
typedef PACKZERO_SIZE_TYPE packzero_size_t;

#define PACKZERO_SIZE_MAX ((packzero_size_t)(~(packzero_size_t)0))

/**
 * @brief Portable inline spelling used by the hot-path helpers in this header.
 *
 * GCC/LLVM/clang accept the reserved word __inline__ even under -std=c89
 * -pedantic-errors; MSVC and IAR accept __inline; other compilers (including
 * Keil C51/C251 and SDCC) fall back to plain static linkage.
 */
#if defined(_MSC_VER)
#define PACKZERO_INLINE static __inline
#elif defined(__GNUC__) || defined(__clang__)
#define PACKZERO_INLINE static __inline__
#elif defined(__IAR_SYSTEMS_ICC__) || defined(__ICCARM__) || defined(__ICCAVR__)
#define PACKZERO_INLINE static __inline
#else
#define PACKZERO_INLINE static
#endif

/**
 * @brief Enables IEEE-754 float and double helpers.
 */
#ifndef PACKZERO_ENABLE_FLOAT
#define PACKZERO_ENABLE_FLOAT 1
#endif

/**
 * @brief Enables IEEE-754 binary64 helpers.
 * @note Disabled by default on C51/C251 and on any compiler whose double is narrower
 *       than 8 bytes (for example AVR-GCC); define it to 1 explicitly only when a
 *       true 64-bit IEEE-754 double type is available.
 */
#ifndef PACKZERO_ENABLE_FLOAT64
#if defined(__C51__) || defined(__CX51__) || defined(__C251__)
#define PACKZERO_ENABLE_FLOAT64 0
#elif defined(__SIZEOF_DOUBLE__) && (__SIZEOF_DOUBLE__ != 8)
#define PACKZERO_ENABLE_FLOAT64 0
#else
#define PACKZERO_ENABLE_FLOAT64 PACKZERO_ENABLE_FLOAT
#endif
#endif

/**
 * @brief Enables extension type helpers.
 */
#ifndef PACKZERO_ENABLE_EXT
#define PACKZERO_ENABLE_EXT 1
#endif

/**
 * @brief Enables 64-bit integer helpers expressed as portable high/low 32-bit words.
 */
#ifndef PACKZERO_ENABLE_INT64
#define PACKZERO_ENABLE_INT64 1
#endif

/**
 * @brief Enables MessagePack timestamp extension helpers.
 */
#ifndef PACKZERO_ENABLE_TIMESTAMP
#define PACKZERO_ENABLE_TIMESTAMP 1
#endif

/**
 * @brief Enables compact error-name strings returned by packzero_error_string().
 */
#ifndef PACKZERO_ENABLE_ERROR_STRING
#define PACKZERO_ENABLE_ERROR_STRING 0
#endif

/**
 * @brief Uses the C library memcpy() for bulk payload copies of 32 bytes or more when set to 1.
 * @note Set to 0 for a completely libc-free link; short copies always use a portable byte loop.
 */
#ifndef PACKZERO_USE_LIBC_MEMCPY
#define PACKZERO_USE_LIBC_MEMCPY 1
#endif

/**
 * @brief Selects little-endian IEEE-754 byte handling; define PACKZERO_BIG_ENDIAN=1 on big-endian targets instead.
 * @note MSVC and Windows/LLVM targets are little-endian by default; GCC/Clang use __BYTE_ORDER__.
 */
#if !defined(PACKZERO_LITTLE_ENDIAN) && !defined(PACKZERO_BIG_ENDIAN)
#if defined(_MSC_VER)
#define PACKZERO_LITTLE_ENDIAN 1
#elif defined(__BYTE_ORDER__) && defined(__ORDER_BIG_ENDIAN__) && (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
#define PACKZERO_BIG_ENDIAN 1
#else
#define PACKZERO_LITTLE_ENDIAN 1
#endif
#endif

#if defined(PACKZERO_BIG_ENDIAN) && PACKZERO_BIG_ENDIAN && defined(PACKZERO_LITTLE_ENDIAN) && PACKZERO_LITTLE_ENDIAN
#error "Define only one of PACKZERO_BIG_ENDIAN=1 or PACKZERO_LITTLE_ENDIAN=1"
#endif

/**
 * @brief Status codes returned by reader functions and stored in writer/reader contexts.
 */
typedef enum packzero_error_e {
    PACKZERO_OK = 0,
    PACKZERO_ERR_ARG = -1,
    PACKZERO_ERR_TRUNCATED = -2,
    PACKZERO_ERR_NO_SPACE = -3,
    PACKZERO_ERR_TYPE = -4,
    PACKZERO_ERR_RANGE = -5,
    PACKZERO_ERR_FORMAT = -6,
    PACKZERO_ERR_OVERFLOW = -7
} packzero_error_t;

/**
 * @brief MessagePack value families reported by packzero_peek_type().
 */
typedef enum packzero_type_e {
    PACKZERO_TYPE_NIL = 0,
    PACKZERO_TYPE_BOOL = 1,
    PACKZERO_TYPE_UINT = 2,
    PACKZERO_TYPE_INT = 3,
    PACKZERO_TYPE_FLOAT = 4,
    PACKZERO_TYPE_DOUBLE = 5,
    PACKZERO_TYPE_STR = 6,
    PACKZERO_TYPE_BIN = 7,
    PACKZERO_TYPE_ARRAY = 8,
    PACKZERO_TYPE_MAP = 9,
    PACKZERO_TYPE_EXT = 10
} packzero_type_t;

/**
 * @brief Fixed-buffer writer context. The caller owns the buffer and no heap is used.
 */
typedef struct packzero_writer {
    packzero_u8 *buf;
    packzero_size_t cap;
    packzero_size_t pos;
    signed char error;
} packzero_writer;

/**
 * @brief Fixed-buffer reader context. Input bytes are only borrowed, never modified or copied.
 * @note Two pointers plus one byte: the smallest state that still reports exact error codes and
 *       hands back zero-copy pointers. On a 32-bit target the context occupies 12 bytes.
 */
typedef struct packzero_reader {
    const packzero_u8 *pos;
    const packzero_u8 *end;
    signed char error;
} packzero_reader;

/**
 * @brief Internal helper returning the unread byte count of a reader context.
 */
#define PACKZERO_READER_LEFT(r) ((packzero_size_t)((r)->end - (r)->pos))

/**
 * @brief Initializes a writer over caller-provided storage.
 * @param w Writer context, must not be NULL.
 * @param buf Writable storage; may be NULL only when cap is zero.
 * @param cap Storage capacity in bytes.
 */
void packzero_writer_init(packzero_writer *w, void *buf, packzero_size_t cap);

/**
 * @brief Returns the first writer error, or PACKZERO_OK when the stream is still valid.
 */
packzero_error_t packzero_writer_error(const packzero_writer *w);

/**
 * @brief Returns the number of bytes currently stored in the writer buffer.
 */
packzero_size_t packzero_writer_size(const packzero_writer *w);

/**
 * @brief Internal slow-path entry points used by the inline fast paths above.
 * @note They handle non-fixint / non-fixstr / non-fixarray encodings and are
 *       exported only so the inline helpers can call them from every
 *       translation unit.  They are not considered stable public API.
 * @note Validation contract: the inline fast paths perform the full argument
 *       validation (NULL context, NULL output pointer, latched error, empty
 *       buffer) before delegating.  These entry points therefore repeat only
 *       the buffer-bound check, which is the one that guarantees memory
 *       safety: they never read past the end of the input buffer.  Call them
 *       through the inline wrappers, never directly.
 */
void packzero_write_uint_slow(packzero_writer *w, packzero_u32 value);
void packzero_write_int_slow(packzero_writer *w, packzero_i32 value);
void packzero_write_array_header_slow(packzero_writer *w, packzero_size_t count);
void packzero_write_map_header_slow(packzero_writer *w, packzero_size_t count);
int packzero_read_uint_slow(packzero_reader *r, packzero_u32 *out);
int packzero_read_int_slow(packzero_reader *r, packzero_i32 *out);
int packzero_read_array_header_slow(packzero_reader *r, packzero_size_t *count);
int packzero_read_map_header_slow(packzero_reader *r, packzero_size_t *count);
int packzero_read_str_slow(packzero_reader *r, const packzero_u8 **out_data, packzero_size_t *length);
int packzero_read_bin_slow(packzero_reader *r, const packzero_u8 **out_data, packzero_size_t *length);

/**
 * @brief Writes MessagePack nil.
 */
PACKZERO_INLINE void packzero_write_nil(packzero_writer *w)
{
    if (w->error == PACKZERO_OK) {
        if (w->pos < w->cap) {
            w->buf[w->pos] = 0xC0U;
            w->pos++;
            return;
        }
        w->error = PACKZERO_ERR_NO_SPACE;
    }
}

/**
 * @brief Writes a boolean; zero is false and any non-zero value is true.
 */
PACKZERO_INLINE void packzero_write_bool(packzero_writer *w, int value)
{
    if (w->error == PACKZERO_OK) {
        if (w->pos < w->cap) {
            w->buf[w->pos] = (value != 0) ? 0xC3U : 0xC2U;
            w->pos++;
            return;
        }
        w->error = PACKZERO_ERR_NO_SPACE;
    }
}

/**
 * @brief Writes a minimal-length unsigned 32-bit integer.
 */
PACKZERO_INLINE void packzero_write_uint(packzero_writer *w, packzero_u32 value)
{
    if (value < 0x80UL) {
        if (w->error == PACKZERO_OK) {
            if (w->pos < w->cap) {
                w->buf[w->pos] = (packzero_u8)value;
                w->pos++;
                return;
            }
            w->error = PACKZERO_ERR_NO_SPACE;
        }
        return;
    }
    packzero_write_uint_slow(w, value);
}

/**
 * @brief Writes a minimal-length signed 32-bit integer.
 */
PACKZERO_INLINE void packzero_write_int(packzero_writer *w, packzero_i32 value)
{
    if (value >= 0) {
        packzero_write_uint(w, (packzero_u32)value);
        return;
    }
    if (value >= -32) {
        if (w->error == PACKZERO_OK) {
            if (w->pos < w->cap) {
                w->buf[w->pos] = (packzero_u8)value;
                w->pos++;
                return;
            }
            w->error = PACKZERO_ERR_NO_SPACE;
        }
        return;
    }
    packzero_write_int_slow(w, value);
}

/**
 * @brief Writes a MessagePack array header for count elements; the caller then writes each element.
 */
PACKZERO_INLINE void packzero_write_array_header(packzero_writer *w, packzero_size_t count)
{
    if (count <= 15UL) {
        if (w->error == PACKZERO_OK) {
            if (w->pos < w->cap) {
                w->buf[w->pos] = (packzero_u8)(0x90U | (packzero_u8)count);
                w->pos++;
                return;
            }
            w->error = PACKZERO_ERR_NO_SPACE;
        }
        return;
    }
    packzero_write_array_header_slow(w, count);
}

/**
 * @brief Writes a MessagePack map header for count key/value pairs.
 */
PACKZERO_INLINE void packzero_write_map_header(packzero_writer *w, packzero_size_t count)
{
    if (count <= 15UL) {
        if (w->error == PACKZERO_OK) {
            if (w->pos < w->cap) {
                w->buf[w->pos] = (packzero_u8)(0x80U | (packzero_u8)count);
                w->pos++;
                return;
            }
            w->error = PACKZERO_ERR_NO_SPACE;
        }
        return;
    }
    packzero_write_map_header_slow(w, count);
}

#if PACKZERO_ENABLE_INT64
/**
 * @brief Writes a minimal-length unsigned 64-bit integer supplied as high and low 32-bit words.
 */
void packzero_write_u64(packzero_writer *w, packzero_u32 high, packzero_u32 low);

/**
 * @brief Writes a minimal-length signed 64-bit integer in two's-complement high/low words.
 */
void packzero_write_i64(packzero_writer *w, packzero_i32 high, packzero_u32 low);
#endif

#if PACKZERO_ENABLE_FLOAT
/**
 * @brief Floating-point parameter type of packzero_write_float().
 * @note double on compilers with a 64-bit double; float on SDCC, where double is
 *       32-bit, so the promoted-argument API is preserved without warning 93.
 */
#if defined(__SDCC) || defined(SDCC)
typedef float packzero_float_arg;
#else
typedef double packzero_float_arg;
#endif

/**
 * @brief Writes a value as an IEEE-754 binary32 float.
 * @note The parameter accepts double so that float constants and promoted arguments round-trip
 *       through the binary32 encoder without a caller-side cast.
 */
void packzero_write_float(packzero_writer *w, packzero_float_arg value);

#if PACKZERO_ENABLE_FLOAT64
/**
 * @brief Writes an IEEE-754 binary64 double.
 */
void packzero_write_double(packzero_writer *w, double value);
#endif
#endif

/**
 * @brief Writes a MessagePack str header and payload; data may be NULL only when length is zero.
 */
void packzero_write_str(packzero_writer *w, const void *bytes, packzero_size_t length);

/**
 * @brief Writes a NUL-terminated C string as a MessagePack str without calling strlen().
 */
void packzero_write_cstr(packzero_writer *w, const char *str);

/**
 * @brief Writes a MessagePack bin header and payload; data may be NULL only when length is zero.
 */
void packzero_write_bin(packzero_writer *w, const void *bytes, packzero_size_t length);

#if PACKZERO_ENABLE_EXT
/**
 * @brief Writes a MessagePack extension value using the shortest valid header.
 * @note The type parameter is int so that 8-bit type codes can be range-checked without
 *       signedness surprises on the caller side.
 */
void packzero_write_ext(packzero_writer *w, int type, const void *bytes, packzero_size_t length);
#endif

#if PACKZERO_ENABLE_TIMESTAMP
/**
 * @brief Writes a MessagePack timestamp extension from a signed 64-bit seconds value and nanoseconds.
 */
void packzero_write_timestamp(packzero_writer *w, packzero_i32 sec_high, packzero_u32 sec_low, packzero_u32 nsec);
#endif

/**
 * @brief Initializes a reader over immutable input bytes.
 * @param r Reader context, must not be NULL.
 * @param buf Input storage; may be NULL only when len is zero.
 * @param len Input length in bytes.
 */
void packzero_reader_init(packzero_reader *r, const void *buf, packzero_size_t len);

/**
 * @brief Returns the first reader error, or PACKZERO_OK when the stream is still valid.
 */
packzero_error_t packzero_reader_error(const packzero_reader *r);

/**
 * @brief Returns the number of unread bytes in the reader buffer.
 */
packzero_size_t packzero_reader_remaining(const packzero_reader *r);

/**
 * @brief Peeks the family of the next value without consuming input.
 * @return A packzero_type_t value, or a negative packzero_error_t on empty/invalid input.
 */
int packzero_peek_type(const packzero_reader *r);

/**
 * @brief Consumes nil and returns PACKZERO_OK only when the next value is nil.
 */
PACKZERO_INLINE int packzero_read_nil(packzero_reader *r)
{
    if (r == (packzero_reader *)0) {
        return PACKZERO_ERR_ARG;
    }
    if (r->error != PACKZERO_OK) {
        return (int)r->error;
    }
    if (r->pos >= r->end) {
        r->error = PACKZERO_ERR_TRUNCATED;
        return PACKZERO_ERR_TRUNCATED;
    }
    if (r->pos[0] != 0xC0U) {
        r->error = PACKZERO_ERR_TYPE;
        return PACKZERO_ERR_TYPE;
    }
    r->pos++;
    return PACKZERO_OK;
}

/**
 * @brief Consumes a boolean value and stores zero or one in *out.
 */
PACKZERO_INLINE int packzero_read_bool(packzero_reader *r, int *out)
{
    packzero_u8 b;

    if (r == (packzero_reader *)0) {
        return PACKZERO_ERR_ARG;
    }
    if (out == (int *)0) {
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
    if (b == 0xC2U) {
        *out = 0;
    } else if (b == 0xC3U) {
        *out = 1;
    } else {
        r->error = PACKZERO_ERR_TYPE;
        return PACKZERO_ERR_TYPE;
    }
    r->pos++;
    return PACKZERO_OK;
}

/**
 * @brief Reads any MessagePack integer encoding whose value fits in an unsigned 32-bit integer.
 */
PACKZERO_INLINE int packzero_read_uint(packzero_reader *r, packzero_u32 *out)
{
    packzero_u8 b;

    if (r == (packzero_reader *)0) {
        return PACKZERO_ERR_ARG;
    }
    if (out == (packzero_u32 *)0) {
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
    if (b < 0x80U) {
        *out = (packzero_u32)b;
        r->pos++;
        return PACKZERO_OK;
    }
    return packzero_read_uint_slow(r, out);
}

/**
 * @brief Reads any MessagePack integer encoding whose value fits in a signed 32-bit integer.
 */
PACKZERO_INLINE int packzero_read_int(packzero_reader *r, packzero_i32 *out)
{
    packzero_u8 b;

    if (r == (packzero_reader *)0) {
        return PACKZERO_ERR_ARG;
    }
    if (out == (packzero_i32 *)0) {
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
    if (b < 0x80U) {
        *out = (packzero_i32)b;
        r->pos++;
        return PACKZERO_OK;
    }
    if (b >= 0xE0U) {
        *out = (packzero_i32)(packzero_i8)b;
        r->pos++;
        return PACKZERO_OK;
    }
    return packzero_read_int_slow(r, out);
}

#if PACKZERO_ENABLE_INT64
/**
 * @brief Reads a non-negative MessagePack integer into high and low 32-bit words.
 */
int packzero_read_u64(packzero_reader *r, packzero_u32 *high, packzero_u32 *low);

/**
 * @brief Reads any MessagePack integer as a two's-complement signed 64-bit high/low pair.
 */
int packzero_read_i64(packzero_reader *r, packzero_i32 *high, packzero_u32 *low);
#endif

#if PACKZERO_ENABLE_FLOAT
/**
 * @brief Reads an IEEE-754 binary32 float; only a float32 tag is accepted.
 */
int packzero_read_float(packzero_reader *r, float *out);

#if PACKZERO_ENABLE_FLOAT64
/**
 * @brief Reads a double, accepting both binary64 and binary32 encodings.
 */
int packzero_read_double(packzero_reader *r, double *out);
#endif
#endif

/**
 * @brief Reads a str header and returns a zero-copy pointer into the input buffer.
 */
PACKZERO_INLINE int packzero_read_str(packzero_reader *r, const packzero_u8 **out_data, packzero_size_t *length)
{
    packzero_u8 b;
    packzero_size_t n;

    if (r == (packzero_reader *)0) {
        return PACKZERO_ERR_ARG;
    }
    if (out_data == (const packzero_u8 **)0 || length == (packzero_size_t *)0) {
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
    if (b >= 0xA0U && b <= 0xBFU) {
        n = (packzero_size_t)(b & 0x1FU);
        if (PACKZERO_READER_LEFT(r) < n + 1) {
            r->error = PACKZERO_ERR_TRUNCATED;
            return PACKZERO_ERR_TRUNCATED;
        }
        r->pos++;
        *out_data = r->pos;
        *length = n;
        r->pos += n;
        return PACKZERO_OK;
    }
    return packzero_read_str_slow(r, out_data, length);
}

/**
 * @brief Reads a bin header and returns a zero-copy pointer into the input buffer.
 */
PACKZERO_INLINE int packzero_read_bin(packzero_reader *r, const packzero_u8 **out_data, packzero_size_t *length)
{
    packzero_u8 b;
    packzero_size_t n;

    if (r == (packzero_reader *)0) {
        return PACKZERO_ERR_ARG;
    }
    if (out_data == (const packzero_u8 **)0 || length == (packzero_size_t *)0) {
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
    if (b == 0xC4U) {
        if (PACKZERO_READER_LEFT(r) < 2) {
            r->error = PACKZERO_ERR_TRUNCATED;
            return PACKZERO_ERR_TRUNCATED;
        }
        n = (packzero_size_t)r->pos[1];
        if (n > (PACKZERO_READER_LEFT(r) - 2)) {
            r->error = PACKZERO_ERR_TRUNCATED;
            return PACKZERO_ERR_TRUNCATED;
        }
        r->pos += 2;
        *out_data = r->pos;
        *length = n;
        r->pos += n;
        return PACKZERO_OK;
    }
    return packzero_read_bin_slow(r, out_data, length);
}

#if PACKZERO_ENABLE_EXT
/**
 * @brief Reads an ext header and payload pointer without copying the payload.
 */
int packzero_read_ext(packzero_reader *r, packzero_i8 *type, const packzero_u8 **out_data, packzero_size_t *length);
#endif

/**
 * @brief Reads an array header and stores its element count.
 */
PACKZERO_INLINE int packzero_read_array_header(packzero_reader *r, packzero_size_t *count)
{
    packzero_u8 b;

    if (r == (packzero_reader *)0) {
        return PACKZERO_ERR_ARG;
    }
    if (count == (packzero_size_t *)0) {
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
    if (b >= 0x90U && b <= 0x9FU) {
        *count = (packzero_size_t)(b & 0x0FU);
        r->pos++;
        return PACKZERO_OK;
    }
    return packzero_read_array_header_slow(r, count);
}

/**
 * @brief Reads a map header and stores its key/value pair count.
 */
PACKZERO_INLINE int packzero_read_map_header(packzero_reader *r, packzero_size_t *count)
{
    packzero_u8 b;

    if (r == (packzero_reader *)0) {
        return PACKZERO_ERR_ARG;
    }
    if (count == (packzero_size_t *)0) {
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
    if (b >= 0x80U && b <= 0x8FU) {
        *count = (packzero_size_t)(b & 0x0FU);
        r->pos++;
        return PACKZERO_OK;
    }
    return packzero_read_map_header_slow(r, count);
}

#if PACKZERO_ENABLE_TIMESTAMP
/**
 * @brief Reads a timestamp extension into signed 64-bit seconds and nanoseconds.
 */
int packzero_read_timestamp(packzero_reader *r, packzero_i32 *sec_high, packzero_u32 *sec_low, packzero_u32 *nsec);
#endif

/**
 * @brief Skips one complete value of any nesting depth using constant stack space.
 */
int packzero_skip(packzero_reader *r);

/**
 * @brief Validates that the whole buffer contains exactly one well-formed MessagePack value.
 */
int packzero_validate(const void *buf, packzero_size_t len);

#if PACKZERO_ENABLE_ERROR_STRING
/**
 * @brief Returns a static lowercase error name; never allocates.
 */
const char *packzero_error_string(packzero_error_t error);
#endif

#ifdef __cplusplus
}
#endif

#endif
