/*
 * Minimal 8051 link smoke test for packzero: exercises the writer and reader
 * so the linker keeps the public entry points and reports the real program size.
 */
#include "packzero.h"

void main(void)
{
    packzero_writer w;
    packzero_reader r;
    packzero_u8 buf[32];
    packzero_u8 *p;
    packzero_size_t n;
    packzero_u32 u;

    packzero_writer_init(&w, buf, (packzero_size_t)sizeof(buf));
    packzero_write_array_header(&w, 2);
    packzero_write_str(&w, "ok", 2);
    packzero_write_int(&w, -40);
    n = packzero_writer_size(&w);

    packzero_reader_init(&r, buf, n);
    packzero_read_array_header(&r, &n);
    packzero_read_str(&r, &p, &n);
    packzero_read_uint(&r, &u);

    while (1) {
    }
}