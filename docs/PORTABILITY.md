# Portability

packzero is written for C89 compilers and 8- to 64-bit targets, from 8051
firmware to multi-core servers. This page lists the language guarantees, the
verified toolchains and the compiler notes relevant to integration.

## Language guarantees

- Pure **ANSI C89**: no `<stdint.h>`, `<stdbool.h>`, `<stdlib.h>`, `long long`,
  variable-length arrays, compound literals, `//` comments or mixed declarations.
- Function definitions use ANSI C89 prototypes with K&R brace and indentation
  style, so the library also compiles as C89 under MSVC, where old-style K&R
  definitions are rejected.
- Only `<limits.h>` and, optionally, `<string.h>` (`<stddef.h>` on SDCC) are
  included. Define `PACKZERO_USE_LIBC_MEMCPY=0` for a build with no libc
  dependency at all.
- No heap, no recursion, no global or static mutable state: `.data = .bss = 0`.
- `PACKZERO_INLINE` expands to `static __inline` on MSVC and IAR,
  `static __inline__` on GCC/Clang, and plain `static` on Keil C51/C251, SDCC
  and other compilers.
- Endianness is detected from `_MSC_VER` and `__BYTE_ORDER__`; define
  `PACKZERO_BIG_ENDIAN` to override on exotic targets.
- `packzero_size_t` defaults to `unsigned int`. On targets where `int` is 16 bits
  (C51, SDCC mcs51, AVR) define `PACKZERO_SIZE_TYPE=packzero_u32` to address
  buffers larger than 64 KiB.
- `PACKZERO_ENABLE_FLOAT64` defaults to 0 on C51/C251 and on any compiler where
  `double` is narrower than 8 bytes, including SDCC on mcs51.
- Identifiers avoid C51/C251 memory-space keywords (`data`, `code`, `xdata`,
  `pdata`, `idata`, `bdata`).

## Verified toolchains

All configurations below were compiled with warnings treated as errors where
the compiler supports it.

| Toolchain | Target | Key flags | Result |
| --- | --- | --- | --- |
| MSVC | x64, x86 | `/std:c11`, `/std:c17`, legacy C, `/Za`, `/W4 /WX` | 0 warnings; full test suite passes; examples, static and shared libraries |
| MinGW-w64 GCC (UCRT) | x86-64 | `-std=c99 -O2 -Wall -Wextra -Werror`; `-std=c89 -pedantic-errors -Wdeclaration-after-statement` | 0 warnings; full test suite passes with `memcpy` on and off |
| MinGW-w64 GCC (MSVCRT) | x86-64 | same as above | 0 warnings; full test suite passes |
| Keil MDK AC5 (armcc) | Cortex-M0+/M3/M4 | `--c90 --strict --diag_error=warning`, `-O2`/`-O3`/`-Ospace` | 0 warnings, 0 errors |
| Keil MDK AC6 (armclang) | Cortex-M0+/M3/M4 | `-std=c90 -pedantic-errors -Wall -Wextra -Werror -ffreestanding`, `-O2`/`-Oz`/`-O3` | 0 warnings, 0 errors; includes no-libc and minimal builds, C++14 header check |
| Keil C51 | 8051 (SMALL/LARGE) | default optimisation | 0 warnings, 0 errors; LARGE link 0 errors (`code=24001 xdata=630 data=9`) |
| Keil C251 | 80251 (SMALL/LARGE) | default optimisation | 0 errors (5 expected `C174` unused-static warnings); LARGE link 0 errors (`code=13606 xdata=384 data=8`) |
| SDCC | 8051 (mcs51), Z80, STM8 | `-mmcs51 --std=c90 --model-large --stack-auto --opt-code-size --Werror --disable-warning=110 --disable-warning=126`; `-mz80`, `-mstm8` compile | 0 warnings, 0 errors; full, no-libc and minimal builds; mcs51 LARGE link 0 errors (`ROM 36678`) |
| RISC-V GCC (xPack) | rv32imac, rv32imc, rv32ec, rv64gc | `-std=c89 -pedantic-errors -Wall -Wextra -Werror -ffreestanding`, `-Os`/`-O2`/`-O3` | 0 warnings; full, no-libc and minimal builds; C++11 header, tests and examples compile; `-nostdlib` bare-metal link with 0 undefined symbols |
| RISC-V GCC (WCH MounRiver) | rv32imac, rv32ec | same | 0 warnings; full builds |

## Compiler notes

- **Keil C51/C251 memory model**: locals live in `DATA` by default. Link a full
  build with the `LARGE` model, or enlarge `DATA`. The default SMALL model runs
  out of `DATA` by a few bytes when linking with a standard startup file.
- **C251 `double` is 32 bits**, so the binary64 helpers are disabled by default
  there; `float` helpers remain available.
- **C251 inline functions**: C251 has no `__inline`; `PACKZERO_INLINE` falls back
  to `static`, which can produce expected `C174` warnings for header helpers not
  used by a translation unit.
- **SDCC**: on mcs51 `double` is 32 bits, so the binary64 helpers are disabled
  by default. `packzero_float_arg` is `float` under SDCC (and `double` on other
  compilers), matching the SDCC floating-point model for `packzero_write_float`.
  `PACKZERO_INLINE` falls back to `static`. SDCC's `<string.h>` is not C90-clean,
  so the library source declares `memcpy` directly using `<stddef.h>` instead.
  The mcs51 full build links with `--model-large --stack-auto`, because default
  static local allocation exceeds internal RAM. Verification disables SDCC
  optimizer warnings 110 and 126.
- **RISC-V**: builds are little-endian and use no target-specific code. On
  rv32imac `-Os`, `-fstack-usage` reports a maximum single stack frame of 64
  bytes (`packzero_read_timestamp`). The full soft-float build references only
  `memcpy` and the libgcc helpers `__extendsfdf2`/`__truncdfsf2`; the no-libc
  build references no libc symbol and links with `-nostdlib -nostartfiles -lgcc`.

### Firmware ROM

Bytes reported by `fromelf --text -z` for the ARM toolchains, by GNU `size` for
RISC-V (`text` includes `.rodata`), by the compiler listing files for C51/C251,
and by the CSEG area size in the compiler object files for SDCC.

| Compiler | Target / options | Code (B) | Inline data (B) | RO data (B) | Notes |
| --- | --- | ---: | ---: | ---: | --- |
| ARMCC | Cortex-M0+ `-O2` | 4,654 | 80 | 0 | full build |
| ARMCC | Cortex-M0+ `-O3` | 4,666 | 84 | 0 | full build |
| ARMCC | Cortex-M0+ `-O2`, `PACKZERO_USE_LIBC_MEMCPY=0` | 4,642 | 78 | 0 | no libc |
| ARMCC | Cortex-M0+ `-O2`, minimal | 3,302 | 62 | 0 | float/float64/int64/ext/timestamp off |
| ARMCC | Cortex-M3 `-O2` | 4,540 | 46 | 0 | full build |
| ARMCC | Cortex-M4 `-O3` | 4,516 | 44 | 0 | full build |
| armclang | Cortex-M0+ `-O2` | 6,238 | 96 | 304 | full build |
| armclang | Cortex-M0+ `-Oz` | 4,708 | 84 | 368 | full build |
| armclang | Cortex-M0+ `-O2`, no libc | 6,446 | 92 | 304 | no libc |
| armclang | Cortex-M0+ `-Oz`, minimal | 3,166 | 64 | 224 | trimmed |
| armclang | Cortex-M3 `-O2` | 6,210 | 68 | 304 | full build |
| armclang | Cortex-M4 `-O3` | 6,902 | 56 | 312 | full build |
| C51 | 8051 SMALL (default) | 13,734 | — | — | `DATA` (overlayable) 669 B |
| C51 | 8051 LARGE | 19,003 | — | — | `XDATA` (overlayable) 669 B |
| C251 | 80251 SMALL (default) | 8,060 | — | — | `DATA` (overlayable) 238 B |
| C251 | 80251 LARGE | 11,797 | — | — | `XDATA` (overlayable) 381 B |
| SDCC | 8051 mcs51 LARGE `--stack-auto` | 29,907 | — | — | full build |
| SDCC | 8051 mcs51 LARGE `--stack-auto`, no libc | 29,818 | — | — | no libc |
| SDCC | 8051 mcs51 LARGE `--stack-auto`, minimal | 24,112 | — | — | float/float64/int64/ext/timestamp/error strings off |
| xpack GCC | rv32imac `-Os` | 6,274 | — | — | full build |
| xpack GCC | rv32imac `-O2` | 7,090 | — | — | full build |
| xpack GCC | rv32imac `-O3` | 9,136 | — | — | full build |
| xpack GCC | rv32imac `-Os`, `PACKZERO_USE_LIBC_MEMCPY=0` | 6,232 | — | — | no libc |
| xpack GCC | rv32imac `-Os`, minimal | 4,140 | — | — | float/float64/int64/ext/timestamp off |
| xpack GCC | rv32imc `-Os` | 6,274 | — | — | full build |
| xpack GCC | rv32ec `-Os` | 6,174 | — | — | full build, ilp32e |
| xpack GCC | rv64gc `-Os` | 6,492 | — | — | full build, lp64d |
| WCH GCC | rv32imac `-Os` | 6,366 / 6,274 | — | — | full build, two toolchain releases |
| WCH GCC | rv32ec `-Os` | 6,308 / 6,174 | — | — | full build, two toolchain releases |

ARMCC folds string constants into the code region (`RO data = 0`); armclang
lists them separately. All RISC-V and SDCC builds have `.data = .bss = 0`.

## RTOS ports

| RTOS | Integration | Status | Directory |
| --- | --- | --- | --- |
| FreeRTOS | upstream POSIX simulator port | measured | `ports/freertos/` |
| RT-Thread | `SConscript` + native thread | port included | `ports/rt-thread/` |
| Zephyr | module + `native_sim` sample | port included | `ports/zephyr/` |
| uC/OS-II/III | task + tick timing | port included | `ports/ucos/` |

All four ports share one round-trip core (`ports/rtos_roundtrip.h`). The codec
makes no OS calls, allocates nothing and holds no global state, so its cost on a
given CPU is the same on every RTOS; only scheduler overhead around the call
differs. See [RTOS.md](RTOS.md) for the FreeRTOS results and integration
details.