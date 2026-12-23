# Usage

## Requirements

- Any conforming C89 compiler (MSVC, GCC, Keil MDK AC5/AC6, Keil C51/C251, SDCC).
  No C99 or C11 feature is required.
- Optional host tools: GNU Make, CMake, Meson or xmake.

## Integration

Copy two files into your project and add `include/` to the header search path:

```text
include/packzero.h
src/packzero.c
```

Compile `src/packzero.c` together with your sources:

```sh
cc -std=c89 -Os -Iinclude your_app.c src/packzero.c -o your_app
```

For Keil or an existing CMake/Make project, add `src/packzero.c` to the project
and `include/` to the include path. No linker script change is needed: the
library uses no `.data` or `.bss`.

### As a subdirectory or git submodule

A parent project can consume packzero directly from a checked-out subdirectory
or git submodule. Tests, examples and install rules remain disabled when the
package is included as a subproject, and the configured `PACKZERO_*` feature
macros are propagated to consumers.

CMake:

```cmake
add_subdirectory(third_party/packzero)
target_link_libraries(app PRIVATE packzero::packzero)
```

Meson:

```meson
packzero_dep = dependency('packzero', fallback: ['packzero', 'packzero_dep'])
executable('app', 'main.c', dependencies: packzero_dep)
```

The declared variable can also be obtained directly:

```meson
packzero_sp = subproject('packzero')
packzero_dep = packzero_sp.get_variable('packzero_dep')
```

xmake:

```lua
includes("third_party/packzero")

target("app")
    set_kind("binary")
    add_deps("packzero")
    add_files("main.c")
```

Make:

```make
include third_party/packzero/packzero.mk
.DEFAULT_GOAL := app
CFLAGS += $(PACKZERO_CFLAGS)

app: main.c $(PACKZERO_LIB)
	$(CC) $(CFLAGS) main.c $(PACKZERO_LIB) -o $@
```

`packzero.mk` builds the static library in `PACKZERO_BUILD_DIR` and exports
`PACKZERO_INCLUDE_DIR`, `PACKZERO_CFLAGS`, `PACKZERO_LDFLAGS` and
`PACKZERO_LIB`. `make -C third_party/packzero lib` is available as an
alternative when the parent does not use Make.

## Building the library

| Tool | Static library | Shared library | Install |
| --- | --- | --- | --- |
| Make | `make lib` → `build/libpackzero.a` | `make shared` → `build/libpackzero.so` | `make install PREFIX=/usr/local` |
| CMake | `cmake -S . -B build && cmake --build build` | `cmake -S . -B build -DBUILD_SHARED_LIBS=ON && cmake --build build` | `cmake --install build --prefix /usr/local` |
| Meson | `meson setup build && meson compile -C build` | `meson setup build --default-library=shared && meson compile -C build` | — |
| xmake | `xmake f --kind=static && xmake` | `xmake f --kind=shared && xmake` | — |

With CMake the target is `packzero`, also available as `packzero::packzero`.

CMake feature options mirror the header defaults and can be switched off with
`-DPACKZERO_ENABLE_FLOAT=OFF`, `-DPACKZERO_ENABLE_INT64=OFF`,
`-DPACKZERO_USE_LIBC_MEMCPY=OFF`, and so on. Meson uses the same names with an
`enable_` prefix (`-Denable_float=false`, `-Duse_libc_memcpy=false`). Both also
offer `build_tests` / `PACKZERO_BUILD_TESTS` and `build_examples` /
`PACKZERO_BUILD_EXAMPLES`.

## Quick start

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

More examples:

- [`examples/simple.c`](../examples/simple.c) — minimal encode/decode round-trip.
- [`examples/telemetry_demo.c`](../examples/telemetry_demo.c) — a four-field
  telemetry map with a binary payload and validation.

## Error model

Every writer/reader call records the first error in its context. After a failed
call the context stays in the error state and further calls are no-ops, so a
whole object can be written or decoded first and checked once with
`packzero_writer_error()` / `packzero_reader_error()`.

| Code | Meaning |
| --- | --- |
| `PACKZERO_OK` | Success |
| `PACKZERO_ERR_ARG` | NULL or invalid argument |
| `PACKZERO_ERR_TRUNCATED` | Input ended before the object was complete |
| `PACKZERO_ERR_NO_SPACE` | Output buffer is too small |
| `PACKZERO_ERR_TYPE` | Wire type does not match the requested read |
| `PACKZERO_ERR_RANGE` | Value does not fit the requested integer or length |
| `PACKZERO_ERR_FORMAT` | Malformed wire data |
| `PACKZERO_ERR_OVERFLOW` | Size or offset arithmetic overflow |

## API overview

All public identifiers start with `packzero`. Single-byte fast paths are
`static inline` functions in the header; the remaining functions are implemented
in `src/packzero.c`.

| Group | Functions |
| --- | --- |
| Writer | `packzero_writer_init`, `packzero_writer_size`, `packzero_writer_error`, `packzero_write_nil`, `packzero_write_bool`, `packzero_write_uint`, `packzero_write_int`, `packzero_write_u64`, `packzero_write_i64`, `packzero_write_float`, `packzero_write_double`, `packzero_write_str`, `packzero_write_cstr`, `packzero_write_bin`, `packzero_write_ext`, `packzero_write_timestamp`, `packzero_write_array_header`, `packzero_write_map_header` |
| Reader | `packzero_reader_init`, `packzero_reader_remaining`, `packzero_reader_error`, `packzero_peek_type`, `packzero_read_nil`, `packzero_read_bool`, `packzero_read_uint`, `packzero_read_int`, `packzero_read_u64`, `packzero_read_i64`, `packzero_read_float`, `packzero_read_double`, `packzero_read_str`, `packzero_read_bin`, `packzero_read_ext`, `packzero_read_timestamp`, `packzero_read_array_header`, `packzero_read_map_header` |
| Navigation | `packzero_skip`, `packzero_validate` |
| Helpers | `packzero_error_string` (requires `PACKZERO_ENABLE_ERROR_STRING=1`) |
| Types | `packzero_writer`, `packzero_reader`, `packzero_size_t`, `packzero_u8`/`i8`/`u16`/`i16`/`u32`/`i32`, `packzero_error_t`, `packzero_type_t` |

Notes:

- `packzero_read_str()`, `packzero_read_bin()` and `packzero_read_ext()` return
  zero-copy pointers into the input buffer; no payload is copied.
- `packzero_read_uint()` accepts any integer encoding whose value fits in 32
  bits; `packzero_read_int()` accepts any encoding that fits in a signed 32-bit
  integer. 64-bit values are read and written as portable `(high, low)` 32-bit
  word pairs, so no 64-bit integer type is required.
- The exported `*_slow` symbols are the out-of-line halves of the inline fast
  paths. They repeat the buffer-bound check and are safe to call directly; the
  inline public wrappers additionally check NULL arguments and the latched error
  state.

## Configuration

Every switch is optional and defaults to a full-featured build.

| Macro | Default | Purpose |
| --- | --- | --- |
| `PACKZERO_ENABLE_FLOAT` | 1 | float32 helpers |
| `PACKZERO_ENABLE_FLOAT64` | follows `FLOAT` (0 on C51/C251/SDCC mcs51 and when `double` is narrower than 8 bytes) | binary64 helpers |
| `PACKZERO_ENABLE_INT64` | 1 | 64-bit integer helpers (high/low words) |
| `PACKZERO_ENABLE_EXT` | 1 | extension type helpers |
| `PACKZERO_ENABLE_TIMESTAMP` | 1 | timestamp 32/64/96 helpers |
| `PACKZERO_ENABLE_ERROR_STRING` | 0 | compact error-name strings |
| `PACKZERO_USE_LIBC_MEMCPY` | 1 | libc `memcpy` for payloads ≥ 32 B (0 = libc-free) |
| `PACKZERO_SIZE_TYPE` | `unsigned int` | length/capacity type (use `packzero_u32` for > 64 KiB buffers on 16-bit-int targets) |
| `PACKZERO_BIG_ENDIAN` | auto | force big-endian byte order on exotic targets |

Disabling everything except the core gives the minimal build (2,928 B on
Cortex-M0+ `-Os`).
