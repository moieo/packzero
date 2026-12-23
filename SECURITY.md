# Security policy

## Scope

packzero is a parser for untrusted input. Every byte of a MessagePack stream is
treated as hostile: lengths, counts, tags and nesting depth all come from the
peer. The library therefore guarantees the following for **any** input buffer and
**any** call sequence:

- No heap allocation, so no allocation failure path and no heap corruption.
- No recursion, so nesting depth cannot exhaust the stack.
- No global or thread-local state, so concurrent use needs no synchronization.
- No read or write outside `[buf, buf + len)` for the reader, or outside
  `[buf, buf + cap)` for the writer.
- A latched error: once a context reports a non-zero `packzero_error_t`, every
  later call on that context returns the same code and stores no further bytes.

## Reporting a vulnerability

Please report privately. Include a minimal C reproducer, the compiler, the
optimization level and every `PACKZERO_*` macro in effect. Fixes are prepared
against `main` and released as a patch version.

## Assurance

| Activity | Command | Coverage |
|---|---|---|
| Unit tests | `make test` | 249 assertions over the whole public API |
| Sanitized unit tests | `make test-asan` | ASan + UBSan, same suite |
| Configuration matrix | `make matrix` | 4 feature/size builds, strict C89, C++ header, libc-free build |
| Adversarial suite | `make brute` | see below |
| Deep adversarial suite | `make brute-deep` | adds exhaustive 3-byte prefix enumeration |
| Stress and fuzz | `make stress` | MiB-scale payloads, structured fuzzing, allocation counting |
| Static audit | `make audit` | no heap calls, no undefined libc symbols, `packzero_` prefix on every symbol |

### Adversarial suite

`tests/brute_test.c` allocates every input with the exact requested size, so
AddressSanitizer turns any out-of-bounds access into a hard failure. It also
checks library post-conditions after every call: the return code is one of the
eight declared values, `packzero_reader_remaining()` never exceeds the input
length, zero-copy pointers stay inside the input buffer, output parameters are
untouched when a call fails, and a latched error is returned unchanged forever.

Phases, in order of cost:

| Phase | What it enumerates |
|---|---|
| `writer_boundary` | 41 capacities x 9 writer actions, exact-fit and post-error immutability |
| `exported_slow_paths` | full argument validation through the public wrappers (NULL context, NULL output, latched error); buffer memory safety through the exported `_slow` symbols on exhausted and zero-length readers |
| `special_floats` | +-Inf, NaN, -0.0, denormals in binary32 and binary64 |
| `size_domain` | lengths at and above the 32-bit wire limit under 16/32/64-bit size types |
| `huge_lengths` | every length-bearing tag x 9 boundary lengths x 9 payload paddings |
| `unaligned` | the corpus at all 8 byte offsets |
| `deep_nesting` | open and closed containers to 200,000 levels |
| `truncation` | the corpus cut at every length from 0 to full |
| `concatenation` | corpus messages glued pairwise |
| `roundtrip_random` | 40,000 randomized encode/decode properties |
| `random_structured` | 60,000 random byte strings |
| `exhaustive_prefix` | all 65,536 two-byte prefixes x 7 tails |
| `bitflip` | every bit of every corpus message flipped |
| `exhaustive_prefix3` (deep) | all 16,777,216 three-byte prefixes |
| `random_long` (deep) | 3,000,000 structured hostile frames |

Measured assertion counts from the brute-force harness (`make brute` /
`make brute-deep`, output written to `results/brute_output.txt`):

| Configuration | Assertions | Failures |
|---|--:|--:|
| default | 46,356,593 | 0 |
| `PACKZERO_SIZE_TYPE=packzero_u16` | 46,378,186 | 0 |
| `PACKZERO_SIZE_TYPE=uint64_t` | 46,356,599 | 0 |
| all optional features disabled | 28,108,913 | 0 |
| `PACKZERO_USE_LIBC_MEMCPY=0` | 46,356,593 | 0 |
| ext disabled | 43,329,872 | 0 |
| deep mode, `-O2` | 1,231,590,488 | 0 |
| deep mode, ASan + UBSan + LSan | 1,231,590,488 | 0 |

The deep run adds exhaustive enumeration of all 16,777,216 three-byte prefixes
and 300,000 long structured hostile frames, and completes in about 3.5 s at
`-O2`.

## Fixed findings

### V-001 - Writer length truncation on wide size types

| Field | Value |
|---|---|
| CWE | CWE-197 (Numeric Truncation Error) leading to CWE-787 (Out-of-bounds Write) |
| CVSS v3.1 | 8.1 High - `AV:N/AC:H/PR:N/UI:N/S:U/C:H/I:H/A:H` |
| Affected | Pre-release snapshots with `PACKZERO_SIZE_TYPE` wider than 32 bits |
| Fixed in | before the first release |

`packzero_writer_reserve_block()` validated the reservation in 32-bit
arithmetic:

```c
if ((packzero_u32)length > (packzero_u32)PACKZERO_SIZE_MAX - (packzero_u32)header) {
```

With the default `PACKZERO_SIZE_TYPE` (`unsigned int`, 32 bits on every supported
target) the cast is a no-op and the guard is exact. When the size type is
widened - a documented configuration, and the natural one for a 64-bit server
build - `PACKZERO_SIZE_MAX` truncates to `0xFFFFFFFF` and only the low 32 bits of
`length` are compared. A length of `0x100000001` reserved two bytes, selected a
`fixstr` tag and then copied 4 GiB + 1 bytes into the caller's buffer.

Fix: the reservation now computes entirely in the size domain, and every writer
that selects a tag from a length first rejects lengths the 32-bit wire field
cannot hold.

```c
if (header > PACKZERO_SIZE_MAX - length) {          /* size-domain overflow guard */
    w->error = PACKZERO_ERR_NO_SPACE;
    return (packzero_u8 *)0;
}
total = length + header;
if (total > (packzero_size_t)(w->cap - w->pos)) {   /* exact at any size width */
    w->error = PACKZERO_ERR_NO_SPACE;
    return (packzero_u8 *)0;
}
```

```c
if (!packzero_length_is_wide(length)) {             /* new: rejects > 4 GiB - 1 */
    w->error = PACKZERO_ERR_RANGE;
    return;
}
```

`packzero_length_is_wide()` folds to a constant `1` when the size type is 32 bits
or narrower, so default embedded builds pay nothing. The same narrowing was
removed from five reader comparisons that cast a remaining-byte count to
`packzero_u32`; those were already fail-safe but could over-reject buffers larger
than 4 GiB.

### V-002 - Exported slow-path readers skipped their own bound check

| Field | Value |
|---|---|
| CWE | CWE-125 (Out-of-bounds Read) |
| CVSS v3.1 | 4.7 Medium - `AV:N/AC:H/PR:N/UI:N/S:U/C:L/I:N/A:L` |
| Affected | Pre-release snapshots, all configurations |
| Fixed in | before the first release |

`packzero_read_uint_slow()` and `packzero_read_int_slow()` are exported symbols.
Their first statements dereferenced the input buffer unconditionally:

```c
p = r->buf + r->pos;
b = *p;
```

The inline wrappers `packzero_read_uint()` / `packzero_read_int()` validate the
context, the output pointer, the latched error and `pos < cap` before delegating,
so the normal path was safe. A direct call on an exhausted reader read one byte
past the end of the buffer. On a page-aligned allocation that is a segmentation
fault; otherwise the byte influences the returned value.

Fix: all six exported reader slow paths (`read_uint`, `read_int`, `read_str`,
`read_bin`, `read_array_header`, `read_map_header`) now begin with the
buffer-bound check and return `PACKZERO_ERR_TRUNCATED` when nothing is left. The
check reuses the `remaining` value these functions compute anyway, so the added
cost is one comparison on a value that was already live.

Argument validation stays where it already was - in the inline public wrappers -
rather than being duplicated in the out-of-line completion paths. Duplicating it
was measured at +11.4% on the 64 × int32 decode benchmark, because every integer
read crossed the call boundary and paid for the same four checks twice. The
contract is documented on the declarations in `include/packzero.h`: the `*_slow`
symbols are internal completion paths, are not stable public API, guarantee
buffer memory safety, and must be reached through the inline wrappers.
`tests/brute_test.c` phase `exported_slow_paths` asserts both halves of that
contract - full validation through the wrappers, and no out-of-bounds byte
through the slow paths on an exhausted reader and on a zero-length reader over a
NULL buffer.

### H-001 - Inconsistent NULL-context tolerance (hardening)

Not a vulnerability: the header documents the context pointers as non-NULL. It
was a contract inconsistency. Half of the exported entry points returned
`PACKZERO_ERR_ARG` for a NULL context and half dereferenced it. Every **public**
entry point is NULL-tolerant. The checks were added at the three
internal allocation chokepoints (`packzero_writer_reserve`,
`packzero_writer_reserve_block`, `packzero_reader_take`) plus the four exported
writers that delegate to an inline fast path (`write_uint_slow`,
`write_int_slow`, `write_u64`, `write_i64`), which keeps the cost at a handful of
instructions instead of one per public function.

The six exported **reader** slow paths are the deliberate exception. They are
internal completion paths rather than public API, and giving them NULL checks is
what cost the 11.4% described under V-002. They are documented as requiring a
valid, initialised context and as guaranteeing buffer memory safety.

The `PACKZERO_INLINE` fast paths still require a valid context, exactly as
documented, because they are inlined into the caller's hot loop.

## Design invariants that make the above enforceable

- **Bounds are computed as a remaining-byte count, then compared.** The reader
  stores a moving pointer and an end pointer, so the count is
  `PACKZERO_READER_LEFT(r) == (packzero_size_t)(r->end - r->pos)`; the writer
  computes `cap - pos`. Lengths are never added to a position before the
  comparison, so `pos + len` cannot wrap.
- **Narrowing is explicit.** Every conversion from a 32-bit wire value to the
  platform size type goes through `packzero_size_fits()`, which reports
  `PACKZERO_ERR_RANGE` instead of truncating. Every conversion in the other
  direction goes through `packzero_length_is_wide()`.
- **Container walking is iterative.** `packzero_skip()` keeps a `pending` counter
  and rejects a child count that would wrap it, so a 200,000-level nested array
  validates in constant stack.
- **Zero-copy pointers are derived, not stored.** `packzero_read_str()` and
  friends return a pointer into the caller's buffer plus a length that was
  already proven to fit, so a stale or forged pointer cannot escape the buffer.
