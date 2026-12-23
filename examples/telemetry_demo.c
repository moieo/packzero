/**
 * @file telemetry_demo.c
 * @brief Minimal zero-allocation encode/decode example for packzero.
 */
#include "packzero.h"

#include <stdio.h>
#include <string.h>

int main(void)
{
    unsigned char buf[128];
    unsigned char payload[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    packzero_writer w;
    packzero_reader r;
    packzero_size_t map_pairs;
    packzero_size_t header_len;
    const packzero_u8 *key;
    packzero_size_t key_len;
    const packzero_u8 *body;
    packzero_size_t body_len;
    packzero_u32 id = 0;
    int ok = 0;
    packzero_i32 temp = 0;
    packzero_size_t i;

    packzero_writer_init(&w, buf, (packzero_size_t)sizeof(buf));
    packzero_write_map_header(&w, 4);
    packzero_write_cstr(&w, "id");
    packzero_write_uint(&w, 1001);
    packzero_write_cstr(&w, "online");
    packzero_write_bool(&w, 1);
    packzero_write_cstr(&w, "temp");
    packzero_write_int(&w, -1250);
    packzero_write_cstr(&w, "payload");
    packzero_write_bin(&w, payload, (packzero_size_t)sizeof(payload));

    if (packzero_writer_error(&w) != PACKZERO_OK) {
#if PACKZERO_ENABLE_ERROR_STRING
        printf("encode failed: %s\n", packzero_error_string(packzero_writer_error(&w)));
#else
        printf("encode failed: %d\n", (int)packzero_writer_error(&w));
#endif
        return 1;
    }
    header_len = packzero_writer_size(&w);
    printf("encoded %u bytes:", (unsigned)header_len);
    for (i = 0; i < header_len; i++) printf(" %02X", (unsigned)buf[i]);
    printf("\n");

    packzero_reader_init(&r, buf, header_len);
    if (packzero_read_map_header(&r, &map_pairs) != PACKZERO_OK || map_pairs != 4) return 1;
    if (packzero_read_str(&r, &key, &key_len) != PACKZERO_OK || key_len != 2 || memcmp(key, "id", 2) != 0) return 1;
    if (packzero_read_uint(&r, &id) != PACKZERO_OK) return 1;
    if (packzero_read_str(&r, &key, &key_len) != PACKZERO_OK || key_len != 6 || memcmp(key, "online", 6) != 0) return 1;
    if (packzero_read_bool(&r, &ok) != PACKZERO_OK) return 1;
    if (packzero_read_str(&r, &key, &key_len) != PACKZERO_OK || key_len != 4 || memcmp(key, "temp", 4) != 0) return 1;
    if (packzero_read_int(&r, &temp) != PACKZERO_OK) return 1;
    if (packzero_read_str(&r, &key, &key_len) != PACKZERO_OK || key_len != 7 || memcmp(key, "payload", 7) != 0) return 1;
    if (packzero_read_bin(&r, &body, &body_len) != PACKZERO_OK) return 1;
    if (body_len != sizeof(payload) || memcmp(body, payload, sizeof(payload)) != 0 || packzero_reader_remaining(&r) != 0) return 1;

    printf("decoded id=%lu online=%d temp=%ld payload_len=%u\n",
           (unsigned long)id, ok, (long)temp, (unsigned)body_len);
    printf("validate=%s\n", packzero_validate(buf, header_len) == PACKZERO_OK ? "OK" : "FAIL");
    return 0;
}