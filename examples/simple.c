/**
 * @file simple.c
 * @brief Minimal encode/decode round-trip: an array of a few basic types.
 */
#include "packzero.h"

#include <stdio.h>

int main(void)
{
    unsigned char buf[64];
    packzero_writer w;
    packzero_reader r;
    packzero_size_t count = 0;
    packzero_i32 ival = 0;
    packzero_u32 uval = 0;
    int flag = 0;

    /* Encode [true, -12, 300] into a caller-owned buffer. */
    packzero_writer_init(&w, buf, (packzero_size_t)sizeof(buf));
    packzero_write_array_header(&w, 3);
    packzero_write_bool(&w, 1);
    packzero_write_int(&w, -12);
    packzero_write_uint(&w, 300);

    if (packzero_writer_error(&w) != PACKZERO_OK) {
        printf("encode failed\n");
        return 1;
    }

    /* Decode it back. */
    packzero_reader_init(&r, buf, packzero_writer_size(&w));
    if (packzero_read_array_header(&r, &count) != PACKZERO_OK || count != 3) return 1;
    if (packzero_read_bool(&r, &flag) != PACKZERO_OK || flag != 1) return 1;
    if (packzero_read_int(&r, &ival) != PACKZERO_OK || ival != -12) return 1;
    if (packzero_read_uint(&r, &uval) != PACKZERO_OK || uval != 300) return 1;

    if (packzero_reader_error(&r) != PACKZERO_OK || packzero_reader_remaining(&r) != 0) return 1;

    printf("round-trip ok: flag=%d ival=%ld uval=%lu\n",
           flag, (long)ival, (unsigned long)uval);
    return 0;
}
