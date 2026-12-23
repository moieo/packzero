# Changelog

All notable changes to this project are documented in this file.
The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## 1.0.0

First public release.

### Added

- Zero-allocation MessagePack encoder and decoder in portable ANSI C89: one
  header (`include/packzero.h`) plus one source file (`src/packzero.c`), an
  `packzero_`-prefixed API, no heap, no recursion and no global state.
- Full MessagePack type coverage: nil, bool, positive/negative fixint, uint
  8/16/32/64, int 8/16/32/64, float 32/64, fixstr/str 8/16/32, bin 8/16/32,
  fixarray/array 16/32, fixmap/map 16/32, fixext/ext 8/16/32 and timestamp
  32/64/96.
- Iterative `packzero_validate()` and `packzero_skip()` that handle arbitrary
  nesting depth in constant stack space.
- Zero-copy reads for strings, binaries and extensions; 16-byte writer and
  12-byte reader contexts on a 32-bit target (24 + 24 bytes on 64-bit hosts).
- Compile-time feature switches for float, float64, int64, ext, timestamp,
  error strings and libc `memcpy`, plus a configurable `packzero_size_t` width
  for 16-bit targets.
- Portability across 8- to 64-bit targets: ANSI C89 with no extensions, inline
  mapping and endianness detection for MSVC, GCC, Keil MDK, C51, C251, SDCC and
  RISC-V GCC; compilers whose `double` is narrower than 8 bytes (C51, C251,
  SDCC mcs51, AVR) disable the binary64 helpers by default.
- RTOS ports for FreeRTOS, RT-Thread, Zephyr and uC/OS-II/III, built on a shared
  round-trip core.
- Pthread high-concurrency throughput benchmark (`bench/mt_throughput.c`) and a
  five-library comparison benchmark (`bench/bench_compare.c`).
- Examples (`examples/simple.c`, `examples/telemetry_demo.c`), unit tests,
  configuration-matrix tests, stress and fuzz tests, and an adversarial
  brute-force harness (`tests/brute_test.c`, `make brute`, `make brute-deep`).
- Build systems: Makefile, CMake, Meson and xmake, each with static and shared
  library options; CMake exports the `packzero::packzero` target.
- Windows verification scripts (`scripts/windows/`) for MSVC (x64/x86),
  MinGW-w64 GCC (UCRT and MSVCRT), Keil MDK AC5/AC6, Keil C51, Keil C251, SDCC
  (mcs51/z80/stm8) and RISC-V embedded GCC (xPack and WCH MounRiver).
- Documentation: English and Simplified Chinese versions of the README, usage
  guide, portability guide, benchmark report and RTOS guide, plus `SECURITY.md`,
  `CONTRIBUTING.md` and `CODE_OF_CONDUCT.md`.

### Security

- Before this release, three audit findings were fixed: V-001 (CWE-197 →
  CWE-787, CVSS v3.1 8.1), length truncation in the writer reservation path when
  `PACKZERO_SIZE_TYPE` is wider than 32 bits; V-002 (CWE-125, CVSS v3.1 4.7), a
  missing bounds check in the exported `packzero_read_uint_slow()` and
  `packzero_read_int_slow()` symbols; and H-001, inconsistent NULL-context
  tolerance across the exported API. Details, vectors and before/after code are
  in `SECURITY.md`.
- All exported reader slow paths perform the buffer-bound check, and every
  public entry point is NULL-tolerant.
- `SECURITY.md` added with the guarantees, assurance matrix and audit reports.
