# Benchmarks

packzero is compared with mpack, CWPack, CMP and msgpack-c using the same
compiler, flags and workloads. All results are reported as measured physical
quantities: nanoseconds per operation, megabytes per second, bytes and
allocation counts.

## 1. Method

- **Host**: AMD EPYC 9Y24 (4 vCPU container), Linux x86-64, GCC,
  `-O2 -DNDEBUG -fno-stack-protector` (no `-flto`). All five libraries are
  built with the same compiler and flags.
- **Timing**: adaptive loop to at least 25 ms per sample, 7 samples, median;
  the complete benchmark is repeated three times and the median is reported.
  Lower `ns/op` and higher `MB/s` are better.
- **Correctness**: every library encodes the same 121-byte telemetry payload;
  timing starts only after byte-identical output and successful decoding of
  every field have been verified.
- **Workloads**:
  - `telemetry`: 10-key map (`seq`, `temp`, `pressure`, `online`, `humidity`,
    `ratio`, `device`, `fw`, `tags`, `raw`), 121 bytes on the wire; covers
    strings, floats, negative and large integers, arrays and binary values.
  - `ints64`: array of 64 `int32` elements; the name refers to the element
    count.
  - `bin4k`: 4,096-byte binary payload, including the caller-side copy for the
    zero-copy view on decode.

## 2. Speed

Linux x86-64 host. Bold marks the best value in each row.

| Scenario | packzero | mpack | CWPack | CMP | msgpack-c |
|---|--:|--:|--:|--:|--:|
| telemetry encode, 121 B (ns/op) | 67.46 | **63.66** | 80.72 | 270.39 | 180.63 |
| telemetry encode (MB/s) | 1,793.7 | **1,900.7** | 1,499.0 | 447.5 | 669.9 |
| telemetry decode, 121 B (ns/op) | **76.90** | 155.13 | 106.99 | 429.62 | 279.99 |
| telemetry decode (MB/s) | **1,573.6** | 780.0 | 1,130.9 | 281.6 | 432.2 |
| 64 × int32 encode (ns/op) | **129.99** | 189.10 | 213.32 | 800.15 | 367.83 |
| 64 × int32 encode (MB/s) | **2,361.8** | 1,623.5 | 1,439.2 | 383.7 | 834.6 |
| 64 × int32 decode (ns/op) | **272.76** | 569.85 | 303.16 | 1,319.85 | 613.15 |
| 64 × int32 decode (MB/s) | **1,125.6** | 538.7 | 1,012.7 | 232.6 | 500.7 |
| 4 KiB bin encode (ns/op) | 53.42 | 55.24 | **49.52** | 60.43 | 52.08 |
| 4 KiB bin encode (MB/s) | 76,727 | 74,201 | **82,769** | 67,826 | 78,707 |
| 4 KiB bin decode (ns/op) | **52.24** | 55.87 | 52.88 | 69.74 | 95.12 |
| 4 KiB bin decode (MB/s) | **78,472** | 73,373 | 77,509 | 58,778 | 43,095 |

The `bin4k` results are dominated by memory bandwidth: encoding is one header
plus a 4 KiB `memcpy`, and all five libraries fall within 49.5–60.4 ns.
Run-to-run variation is about ±5%.

## 3. Memory footprint

### 3.1 Code size

`text` in bytes at `-Os`. Cortex-M0+ values are produced with the ARM embedded
toolchain, RISC-V RV32IMAC values with xPack RISC-V GCC, x86-64 values with
host GCC, and 8/16-bit values with Keil C51, Keil C251 and SDCC on 8051
(mcs51). mpack core covers the reader and writer objects used by the workloads;
the all-objects figure adds expect and node.

| Library / configuration | Cortex-M0+ | RISC-V RV32IMAC | x86-64 | C51 (LARGE) | C251 (LARGE) | SDCC mcs51 (LARGE) | `.data` | `.bss` |
|---|--:|--:|--:|--:|--:|--:|--:|--:|
| packzero full (default memcpy) | 4,432 | 6,274 | 7,306 | 19,003 | 11,797 | 29,907 | 0 | 0 |
| packzero full (no libc) | 4,424 | 6,232 | — | 18,960 | 11,771 | 29,818 | 0 | 0 |
| packzero minimal | 2,928 | 4,140 | — | 15,060 | 9,012 | 24,112 | 0 | 0 |
| mpack (4-object core) | 8,277 | 11,251 | 17,906 | — | — | — | 0 | 0 |
| mpack (all 6 objects) | 17,044 | 22,620 | 34,862 | — | — | — | 0 | 0 |
| msgpack-c (5 objects) | 7,555 | 10,994 | 13,784 | — | — | — | 0 | 0 |
| CMP | 10,248 | 14,380 | 20,636 | — | — | — | 0 | 0 |
| CWPack | 5,800 | 8,528 | 10,170 | — | — | — | 0 | 0 |

Baseline libraries rely on C99 integer headers or 32-bit target assumptions and
do not compile with C51, C251 or SDCC mcs51; dashes indicate no comparable
build. C51 and C251 values are LARGE-model module sizes; SDCC values are mcs51
module sizes built with `--model-large --stack-auto --opt-code-size`.

`packzero minimal` disables float, float64, int64, ext, timestamp and error
strings. The full build uses the moving-pointer reader and a packed-value helper
for timestamp header checks; the minimal build keeps the basic types, str, bin,
array and map.

### 3.2 Runtime memory

Cortex-M0+, 32-bit target:

| Metric (unit) | packzero | mpack | CWPack | CMP | msgpack-c |
|---|--:|--:|--:|--:|--:|
| Writer context (B) | 16 | 68 | 32 | 20 (shared) | 8 |
| Reader context (B) | 12 | 40 | 48 | 20 (shared) | 32 |
| Context total (B) | 28 | 108 | 80 | 20 | 40 + zone |
| Heap allocations per decode (count) | 0 | 0 | 0 | 0 | 5 |
| Largest static stack frame (B) | 56 | 48 | 32 | 48 | 1,872 |

The 12-byte reader is
`{ const packzero_u8 *pos; const packzero_u8 *end; signed char error; }`.
A moving pointer and an end pointer remove the separate base pointer and index
of a `buf`/`cap`/`pos` layout. On x86-64 both layouts occupy 24 bytes because of
alignment padding. The writer stays at 16 bytes on a 32-bit target because
`packzero_writer_size()` reports bytes written since `packzero_writer_init()`,
which requires the buffer base.

## 4. Stress and robustness

### 4.1 Stress results

| Test | Scale | Measured result |
|---|---|---|
| 1 MiB bin encode | 1,048,576 B × 32 | 27,121 MB/s (27.12 GB/s) |
| 1 MiB bin zero-copy decode | 200,000 iterations | 3.42 ns/op, independent of payload size |
| 1 MiB bin validate / skip | 200,000 each | 7.90 ns/op / 7.80 ns/op |
| 200k `int32` array encode | 802,853 B × 16 | 455.1 Melem/s |
| 200k `int32` array decode | × 32 | 247.6 Melem/s |
| 200k array validate / skip | × 32 each | 138.8 / 138.4 Melem/s |
| 200,000-level nested arrays | 200,001 B wire | validate and skip pass, 0 B extra stack |
| Random/valid fuzz | 14,147 chunks / 2,000,210 B / 7,074 valid | 0 crashes, 0 false rejects |
| Zero-allocation loop | 100,000 map round-trips | `alloc_calls=0`, `alloc_bytes=0` |

### 4.2 Unit, boundary and fuzz tests

| Test set | Result |
|---|---|
| Unit, boundary, malformed input, deep nesting and fuzz (`-O2`) | 249 checks, 0 failures |
| Same suite with ASan + UBSan | 249 checks, 0 failures |
| Random-byte fuzz | 200,000 rounds |
| Mutation fuzz | 100,000 rounds |
| Integer round-trip property | 100,000 rounds |
| Config matrix: full | 38 checks, 0 failures |
| Config matrix: minimal | 28 checks, 0 failures |
| Config matrix: 16-bit size type | 41 checks, 0 failures |
| Config matrix: ext off, timestamp on | 36 checks, 0 failures |
| Strict C89, libc memcpy | compile passes |
| Strict C89, no libc | compile passes |
| Strict C89 header inline calls | compile passes |
| C++11 header include and link | passes |
| Static audit | 59 documentation comments / 59 total; 54 ANSI definitions, 0 K&R definitions; `packzero_` prefix; 0 heap calls; 0 undefined libc symbols |

### 4.3 Adversarial brute-force coverage (`tests/brute_test.c`)

Every input buffer is allocated at its exact length, so AddressSanitizer turns
any out-of-bounds read or write into a hard failure. Each input is passed to all
18 reader entry points and the post-conditions are checked: the return code is
one of the eight declared values, `packzero_reader_remaining()` never exceeds
the input length, every zero-copy pointer lies inside the buffer, output
parameters are unchanged on failure, and a latched error is returned unchanged
by all subsequent calls.

| Configuration | Assertions | Failures |
|---|--:|--:|
| default | 46,356,593 | 0 |
| 16-bit size type | 46,378,186 | 0 |
| 64-bit size type | 46,356,599 | 0 |
| minimal (all optional features off) | 28,108,913 | 0 |
| no libc | 46,356,593 | 0 |
| ext off | 43,329,872 | 0 |
| deep mode, `-O2`, all 16,777,216 three-byte prefixes | 1,231,590,488 | 0 |
| deep mode with ASan + UBSan + LSan | 1,231,590,488 | 0 |

Phases: writer boundary (41 capacities × 9 write actions), exported slow-path
contract, special floats, size-domain arithmetic, huge declared lengths
(13 tags × 9 boundary lengths × 9 paddings), 8 unaligned offsets, nesting to
200,000 levels, byte-by-byte truncation, pairwise concatenation, 40,000 random
round-trips, 60,000 random structured frames, exhaustive 2-byte prefixes
(65,536 × 7 tails), single-bit flips, exhaustive 3-byte prefixes (deep mode),
300,000 long random frames (deep mode).

The harness identified and fixed two defects before the first release; CWE
classes, CVSS vectors and before/after code are documented in
[SECURITY.md](../SECURITY.md).

## 5. Feature comparison

| Dimension | packzero | mpack | CWPack | CMP | msgpack-c |
|---|---|---|---|---|---|
| Language style | ANSI C89 prototypes with K&R brace style | C99 | C99 | C99 | C99 |
| Standard headers | `<limits.h>`; optional `<string.h>` for `memcpy` (`<stddef.h>` on SDCC) | stdint/stdbool/string/stdlib/stdio | stdint/stdbool/time | stdbool/stdint | stdint/stdlib/string/stdio |
| Dynamic memory | none | optional fixed-buffer mode | none | none (callback I/O) | zone/heap |
| Heap allocations per 100 telemetry decodes | 0 | 0 | 0 | 0 | 500 |
| Writer + reader context, 32-bit target (B) | 16 + 12 = 28 | 68 + 40 = 108 | 32 + 48 = 80 | 20 (shared) | 8 + 32 = 40 + zone |
| Cortex-M0+ ROM (`-Os`, `.text`, B) | 4,432 full; 4,424 no libc; 2,928 minimal | 8,277 core; 17,044 all | 5,800 | 10,248 | 7,555 |
| x86-64 ROM (`-Os`, `.text`, B) | 7,306 | 17,906 core; 34,862 all | 10,170 | 20,636 | 13,784 |
| `.data` / `.bss` (B) | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| Largest static stack frame, Cortex-M0+ (B) | 56 (`packzero_read_timestamp`); skip 48 | 48 | 32 | 48 | 1,872 |
| 64-bit integers | high/low 32-bit word pairs, no `long long` | `int64_t` | `int64_t` | `int64_t` | `int64_t` |
| float32 / float64 | yes; binary64 disabled on C51/C251/SDCC 8051 | yes | yes | yes | yes |
| str / bin / ext / array / map | yes | yes | yes | yes | yes |
| timestamp 32/64/96 API | yes | yes | yes (`cw_pack_time`) | no dedicated API (manual ext) | yes |
| Streaming / callback I/O | no (fixed buffer) | yes | flush handler | read/write callbacks | unpacker/zone |
| Zero-copy str/bin view | yes | yes (inplace) | yes | yes (callback memory) | zone-managed |

## 6. Speed by toolchain on Windows x64

Median of five runs, `ns/op`, lower is better; bold marks the best value in each
scenario. GCC toolchains use `-O2 -DNDEBUG -fno-stack-protector`; MSVC uses
`/O2` and `QueryPerformanceCounter`.

### 6.1 MSVC (x64, `/O2`)

| Library | Telemetry encode | Telemetry decode | 64 × int32 encode | 64 × int32 decode | 4 KiB bin encode | 4 KiB bin decode |
|---|---:|---:|---:|---:|---:|---:|
| packzero | 66.02 | **56.10** | 159.50 | **242.03** | **33.51** | **34.15** |
| mpack | 73.00 | 144.24 | **149.64** | 597.75 | 43.34 | 53.94 |
| msgpack-c | 172.89 | 209.15 | 328.35 | 475.01 | 46.06 | 130.76 |
| CMP | 194.38 | 430.70 | 600.22 | 1291.93 | 49.39 | 53.33 |
| CWPack | 77.68 | 95.88 | 229.61 | 243.74 | 42.11 | 40.86 |

### 6.2 MinGW-w64 GCC, UCRT runtime (x86-64)

| Library | Telemetry encode | Telemetry decode | 64 × int32 encode | 64 × int32 decode | 4 KiB bin encode | 4 KiB bin decode |
|---|---:|---:|---:|---:|---:|---:|
| packzero | 50.69 | **56.28** | 102.65 | **178.18** | 36.13 | **34.14** |
| mpack | **47.45** | 111.99 | 130.36 | 512.93 | 38.86 | 46.45 |
| msgpack-c | 56.19 | 238.47 | **78.10** | 493.27 | **35.60** | 102.06 |
| CMP | 195.29 | 326.61 | 545.83 | 976.01 | 46.82 | 49.61 |
| CWPack | 52.97 | 83.71 | 160.04 | 219.58 | 39.03 | 38.16 |

### 6.3 MinGW-w64 GCC, MSVCRT runtime (x86-64)

| Library | Telemetry encode | Telemetry decode | 64 × int32 encode | 64 × int32 decode | 4 KiB bin encode | 4 KiB bin decode |
|---|---:|---:|---:|---:|---:|---:|
| packzero | 54.12 | **58.04** | 103.87 | **187.68** | **60.90** | **61.15** |
| mpack | **49.72** | 118.05 | 141.72 | 533.09 | 68.93 | 78.10 |
| msgpack-c | 71.94 | 275.12 | **90.01** | 551.57 | 64.69 | 160.07 |
| CMP | 245.17 | 378.50 | 726.30 | 1049.34 | 79.46 | 83.13 |
| CWPack | 56.42 | 92.21 | 189.43 | 237.84 | 67.92 | 69.10 |

The MSVCRT `memcpy` is slower than the UCRT one, which raises the 4 KiB figures
of every library by roughly 25 ns compared with section 6.2.

### 6.4 Context sizes (x64 host)

| Library | Writer context | Reader context | Total | Heap allocations per 100 telemetry decodes |
|---|---:|---:|---:|---:|
| packzero | 24 B | 24 B | 48 B | 0 |
| mpack | 136 B | 80 B | 216 B | 0 |
| msgpack-c | 16 B | 32 B | 48 B | 500 |
| CMP | 40 B | 40 B | 80 B | 0 |
| CWPack | 56 B | 64 B | 120 B | 0 |

On a 32-bit target (MSVC x86), packzero measures writer 16 B + reader 12 B =
28 B.

## 7. Notes

1. **Verification scope**: built with warnings as errors on MSVC (x64/x86),
   MinGW-w64 GCC (UCRT and MSVCRT), Keil MDK AC5 and AC6
   (Cortex-M0+/M3/M4), Keil C51 and C251, SDCC (mcs51/z80/stm8),
   xPack RISC-V GCC (rv32imac/rv32imc/rv32ec/rv64gc) and WCH MounRiver
   RISC-V GCC (rv32imac/rv32ec). Flags and firmware ROM tables are in
   [PORTABILITY.md](PORTABILITY.md).
2. **K&R to ANSI**: function definitions use ANSI C89 prototypes with K&R brace
   style, because MSVC rejects old-style K&R definitions.
3. **Host-relative numbers**: performance figures correspond to the host and
   compiler configuration in section 1; MCU cycle counts vary with core,
   compiler and memory wait states.
4. **Feature-set differences**: mpack's six-object build includes additional
   expect and node APIs, so both the four-object core and the all-objects values
   are listed. CMP, CWPack and msgpack-c are measured with the object set
   required by the workloads; ROM figures do not imply feature equivalence.
5. **msgpack-c defaults**: the 1,872-byte stack frame and 5 allocations per
   decode belong to the default `msgpack_unpack`/zone path, not to every
   msgpack-c configuration.
6. **Baselines**: the third-party libraries are not bundled in this repository
   and keep their own licenses (mpack MIT, CMP MIT, CWPack MIT, msgpack-c
   Boost 1.0). `make bench` and `make size` read them from `PACKZERO_BASELINES`
   (default `../third_party`).

## 8. Reproduction and raw data

The `results/` directory is not tracked in the repository; run the script
below to generate it locally.

```sh
cd packzero
ARM_CC=/path/to/arm-none-eabi-gcc bash scripts/reproduce.sh
```
