# packzero

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Language: ANSI C89](https://img.shields.io/badge/Language-ANSI%20C89-00599C.svg)](docs/PORTABILITY.md)
[![Zero allocation](https://img.shields.io/badge/Heap%20allocations-0-brightgreen.svg)](docs/USAGE.md)

**English** | [简体中文](README.zh-CN.md)

packzero is a zero-allocation [MessagePack](https://msgpack.org/) encoder and
decoder for 8- to 64-bit microcontrollers, real-time operating systems and
servers, written in portable ANSI C89.

## Features

- Complete MessagePack format: nil, bool, integers, float, str, bin, array, map, ext and timestamp.
- Zero heap allocation, zero recursion, zero global state.
- Small footprint: 16-byte writer and 12-byte reader contexts (32-bit target), 4.4 KiB ROM on Cortex-M0+ at `-Os`.
- Pure ANSI C89 with no library dependencies; verified with MSVC, MinGW-w64 GCC, Keil MDK AC5/AC6, Keil C51/C251, SDCC and RISC-V GCC.
- Compile-time switches for float, float64, int64, ext, timestamp, error strings and libc `memcpy`.
- Static and shared libraries with Make, CMake, Meson or xmake.
- RTOS ports for FreeRTOS, RT-Thread, Zephyr and uC/OS.
- MIT licensed.

## Quick Start

Copy `include/packzero.h` and `src/packzero.c` into your project, or build a library:

| Make | CMake | Meson | xmake |
| --- | --- | --- | --- |
| `make lib` | `cmake -S . -B build && cmake --build build` | `meson setup build && meson compile -C build` | `xmake f --kind=static && xmake` |

```c
#include "packzero.h"

int main(void)
{
    unsigned char buf[64];
    packzero_writer w;
    packzero_reader r;
    const packzero_u8 *key;
    packzero_size_t klen;
    packzero_size_t n;
    packzero_u32 id = 0;
    int ok = 0;

    /* Encode {"id": 1001, "ok": true} */
    packzero_writer_init(&w, buf, (packzero_size_t)sizeof buf);
    packzero_write_map_header(&w, 2);
    packzero_write_cstr(&w, "id");
    packzero_write_uint(&w, 1001);
    packzero_write_cstr(&w, "ok");
    packzero_write_bool(&w, 1);
    if (packzero_writer_error(&w) != PACKZERO_OK) {
        return 1;
    }

    /* Decode it back without copying */
    packzero_reader_init(&r, buf, packzero_writer_size(&w));
    packzero_read_map_header(&r, &n);
    packzero_read_str(&r, &key, &klen); /* "id" */
    packzero_read_uint(&r, &id);        /* 1001 */
    packzero_skip(&r);                  /* "ok" */
    packzero_read_bool(&r, &ok);        /* true */

    return (packzero_reader_error(&r) == PACKZERO_OK && id == 1001 && ok == 1) ? 0 : 1;
}
```

## Directory Structure

```text
packzero/
├── include/     Public header
├── src/         Implementation
├── examples/    Example programs
├── tests/       Test programs
├── bench/       Benchmarks
├── ports/       RTOS ports
├── scripts/     Helper scripts
└── docs/        Documentation
```

Build files (`Makefile`, `packzero.mk`, `CMakeLists.txt`, `meson.build`, `xmake.lua`) are in the repository root.

## Documentation

- [Usage](docs/USAGE.md) · [简体中文](docs/USAGE.zh-CN.md)
- [Portability](docs/PORTABILITY.md) · [简体中文](docs/PORTABILITY.zh-CN.md)
- [Benchmarks](docs/BENCHMARKS.md) · [简体中文](docs/BENCHMARKS.zh-CN.md)
- [RTOS](docs/RTOS.md) · [简体中文](docs/RTOS.zh-CN.md)
- [Security](SECURITY.md) · [Changelog](CHANGELOG.md) · [Contributing](CONTRIBUTING.md)

## Acknowledgements

packzero thanks the MessagePack community and the open-source implementations that informed the wire format and served as independent comparison baselines: [mpack](https://github.com/ludocode/mpack) (MIT), [msgpack-c](https://github.com/msgpack/msgpack-c) (Boost Software License 1.0), [CMP](https://github.com/camgunz/cmp) (MIT) and [CWPack](https://github.com/clwi/CWPack) (MIT). Their licenses apply to their own code; none of it is bundled here.

## License

[MIT](LICENSE)
