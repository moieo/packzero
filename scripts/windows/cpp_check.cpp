#include "packzero.h"

int main(void)
{
    packzero_writer w;
    unsigned char b[8];
    packzero_writer_init(&w, b, 8);
    packzero_write_nil(&w);
    return packzero_writer_error(&w);
}