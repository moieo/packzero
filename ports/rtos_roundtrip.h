/*
 * rtos_roundtrip.h - RTOS-agnostic benchmark core shared by the packzero RTOS
 * ports.  Encodes and decodes one 4-field telemetry map, verifying every value.
 * Each port supplies its own clock/tick function and a thin task/thread wrapper.
 */
#ifndef PACKZERO_PORTS_RTOS_ROUNDTRIP_H
#define PACKZERO_PORTS_RTOS_ROUNDTRIP_H

#include "packzero.h"

static int rtos_roundtrip_once(void)
{
    unsigned char buf[128];
    unsigned char payload[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    packzero_writer w;
    packzero_reader r;
    packzero_size_t pairs;
    const packzero_u8 *k;
    packzero_size_t klen;
    const packzero_u8 *body;
    packzero_size_t blen;
    packzero_u32 id = 0;
    int online = 0;
    packzero_i32 temp = 0;

    packzero_writer_init(&w, buf, (packzero_size_t)sizeof(buf));
    packzero_write_map_header(&w, 4);
    packzero_write_cstr(&w, "id");
    packzero_write_uint(&w, 1001u);
    packzero_write_cstr(&w, "online");
    packzero_write_bool(&w, 1);
    packzero_write_cstr(&w, "temp");
    packzero_write_int(&w, -1250);
    packzero_write_cstr(&w, "payload");
    packzero_write_bin(&w, payload, (packzero_size_t)sizeof(payload));
    if (packzero_writer_error(&w) != PACKZERO_OK) return 1;

    packzero_reader_init(&r, buf, packzero_writer_size(&w));
    if (packzero_read_map_header(&r, &pairs) != PACKZERO_OK || pairs != 4) return 1;
    if (packzero_read_str(&r, &k, &klen) != PACKZERO_OK || klen != 2 || k[0] != 'i' || k[1] != 'd') return 1;
    if (packzero_read_uint(&r, &id) != PACKZERO_OK || id != 1001u) return 1;
    if (packzero_read_str(&r, &k, &klen) != PACKZERO_OK || klen != 6 || k[0] != 'o' || k[1] != 'n') return 1;
    if (packzero_read_bool(&r, &online) != PACKZERO_OK || online != 1) return 1;
    if (packzero_read_str(&r, &k, &klen) != PACKZERO_OK || klen != 4 || k[0] != 't' || k[1] != 'e') return 1;
    if (packzero_read_int(&r, &temp) != PACKZERO_OK || temp != -1250) return 1;
    if (packzero_read_str(&r, &k, &klen) != PACKZERO_OK || klen != 7 || k[0] != 'p' || k[1] != 'a') return 1;
    if (packzero_read_bin(&r, &body, &blen) != PACKZERO_OK || blen != 8) return 1;
    return 0;
}

#endif /* PACKZERO_PORTS_RTOS_ROUNDTRIP_H */
