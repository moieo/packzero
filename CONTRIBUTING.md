# Contributing to packzero

Thank you for considering a contribution. Issues, bug reports, documentation
fixes and pull requests are all welcome.

## Reporting bugs

Open an issue with:

- the packzero version (`PACKZERO_VERSION_*` in `include/packzero.h`);
- compiler and version, target architecture and endianness, build flags;
- the smallest input buffer that reproduces the problem (hex bytes help);
- expected and actual behaviour, and the output of `make test` / `make brute`
  when they fail.

For security issues **do not open a public issue** — follow [SECURITY.md](SECURITY.md).

## Ground rules for code changes

The project deliberately keeps a very small surface. Every change must respect
these constraints:

1. **ANSI C89 only.** No `//` comments, no mixed declarations and code, no
   `<stdint.h>`, `<stdbool.h>` or `<stdlib.h>`, no `long long`, no VLAs, no
   compound literals, no compiler extensions. Function definitions use ANSI C89
   prototypes; the K&R brace and indentation style is preserved (opening brace on
   its own line, 4-space indent, one statement per line).
2. **No heap, no recursion, no global or static mutable state.** Buffers are
   owned by the caller; any number of writer/reader pairs must be usable
   concurrently without locks.
3. **Naming.** Every public function and type starts with `packzero_`, and every
   macro starts with `PACKZERO_`.
4. **Comments are documentation only.** File header, public API `@brief`/`@note`/
   `@return` blocks and short rationale where the wire format demands it. Do not
   add change-log comments or commented-out code — history lives in git.
5. **Bounds first.** Every read checks the remaining bytes before it touches
   them; every write checks capacity before it writes. A failed writer or reader
   latches its error and stays failed.
6. **Size matters.** Keep the full Cortex-M0+ `-Os` build near 4.4 KiB and the
   writer/reader contexts at 16/12 bytes on a 32-bit target. New features must be
   behind a `PACKZERO_ENABLE_*` switch that defaults on only when the full build
   still fits the budget.

## Before opening a pull request

Run the checks that match your change (see `Makefile`):

```sh
make test          # unit tests
make matrix        # feature matrix, strict C89, C++ header inclusion
make test-asan     # AddressSanitizer + UBSan unit tests
make stress        # large payloads, 200k-element arrays, fuzzing
make brute         # adversarial brute-force suite (add `make brute-deep` for the long run)
make audit         # API prefix, comment and libc-symbol audit
make demo          # examples
```

For compiler-specific work, `scripts/windows/` contains the MSVC, MinGW-w64,
Keil MDK (AC5/AC6), Keil C51, Keil C251, SDCC and RISC-V GCC verification
scripts; their expected output is recorded in `docs/PORTABILITY.md`.

If behaviour changes, update `CHANGELOG.md` (under the unreleased section, or the
section of the version you are preparing) and the relevant document in `docs/`.

## Commit messages

Use short imperative subjects (`write: reject lengths above PACKZERO_SIZE_MAX`) and
explain *why* in the body when it is not obvious. Keep one logical change per
commit.

## License

By contributing you agree that your contributions are licensed under the
[MIT License](LICENSE).