# Portability contract and verification status

This page states exactly what `strictnum.h` supports, what the project
verifies and how, and what is **not** verified. "Supported" always means
"covered by a configuration listed here"; the language-feature subset the
source uses is a design property, not a compatibility claim.

## What "C89 / C++98" means here

The source uses only the common subset of C89 and C++98: no `//` comments, no
declarations after statements, no `long long` unless enabled, no
compiler-specific syntax outside guarded blocks. This is *checked* by compiling
the header and the whole test suite with `-std=c89 -pedantic-errors` (GCC and
Clang) and `-std=c++98`, in both the `<stdint.h>` and the
`STRICTNUM_NO_STDINT` fallback configurations.

It is **not** a claim that every historical C89 compiler (Borland, Watcom, Sun
Studio, early MSVC, vendor embedded compilers, and so on) works. Those are
unverified unless listed below.

## Hard requirements (enforced at compile time)

| Requirement | Behaviour if violated |
|---|---|
| `CHAR_BIT == 8` | `#error` "requires CHAR_BIT == 8" |
| Exact-width 8/16/32-bit integer types (from `<stdint.h>` or derived from `<limits.h>`) | `#error` "cannot find exact N-bit types" |
| 64-bit API | Optional; `SN_HAVE_64` is defined only when verified 64-bit types exist, or `STRICTNUM_NO_64` is set |

These failures are themselves tested (`tests/test_unsupported.sh` simulates
each unsupported integer model), so an unsupported platform fails loudly
instead of compiling into something subtly wrong.

The implementation does not depend on: byte order, the size of `long`, signed
bitwise representation, `errno`, locale, or ASCII letter ordering. Signed
results are constructed without signed overflow.

## Verification matrix

"Runtime" means the full test suite and the semantic vectors are *executed*.
"Compile-only" means the header and a hygiene translation unit are compiled
with `-Werror` and the target is not executed.

| Target | Toolchain | Verification | How |
|---|---|---|---|
| Linux x86-64 | GCC 9, 13, 14; Clang 15, 18 | Runtime | CI `unix-native`, `compiler-matrix` |
| Linux x86-64 | TinyCC (independent front end) | Runtime (portable suite) | CI `compiler-matrix` |
| Linux arm64 | GCC 13, Clang | Runtime | CI `unix-native` |
| macOS arm64 and x86-64 | Apple Clang | Runtime | CI `unix-native` |
| Windows x64 and x86 | MSVC (C11; C++14/17/20) | Runtime | CI `windows-msvc` |
| Linux x86 32-bit (ILP32) | GCC multilib | Runtime | CI `linux-32-bit` |
| s390x, **big-endian**, LP64 | GCC cross + qemu-user | Runtime | CI `cross-targets` |
| PowerPC32, **big-endian**, ILP32 | GCC cross + qemu-user | Runtime | CI `cross-targets` |
| AVR ATmega328P (8-bit MCU, 16-bit `int`) | avr-gcc | Compile-only | CI `cross-targets` |
| ARM Cortex-M0 | arm-none-eabi-gcc | Compile-only | CI `cross-targets` |
| Sanitizers (ASan, UBSan) and libFuzzer | Clang | Runtime | CI `unix-native`, `semantic-fuzz`, nightly fuzz |
| Languages | C89, C99, C11, C17, C23; C++98 through C++23 | See `tests/run_all.sh` | CI |

The big-endian targets are verified to *be* big-endian by the test harness
before results are trusted.

## Additions to the verified surface

The additive API (bounded parsing, platform types, flags, scans) is held to the
same contract as the core and runs in the same language modes through
`tests/test_extended.c`, including `-std=c89 -pedantic-errors` with
`STRICTNUM_NO_STDINT` and `STRICTNUM_NO_64`, the `long long` extension without
`-Wno-long-long`, C++98, and TinyCC. Platform-type parsers (`sn_parse_size`,
`sn_parse_int`, `sn_parse_long`, ...) accept the native type's range on each
platform, so their maxima differ between ILP32, LP64 and LLP64 by design. The
must-use annotation (`SN_NODISCARD`) is `[[nodiscard]]` on C++17 and C23,
`warn_unused_result` on GCC and Clang, `_Check_return_` on MSVC 2012 and later,
and empty elsewhere; `STRICTNUM_NO_NODISCARD` removes it. On a compiler the
header does not recognise, plain `static` may draw unused-function warnings;
define `STRICTNUM_INLINE` to supply the right keyword.

## Not verified (no claim made)

- Real EBCDIC systems. The letter-table fallback that does not assume ASCII
  letter ordering is exercised by forcing it on ASCII machines
  (`tests/run_all.sh`, "Forced non-ASCII letter-table fallback"); no EBCDIC
  hardware or emulator is part of the project.
- Executing on 8-/16-bit microcontrollers. AVR and Cortex-M0 are
  compile-only; the semantics are identical C and are covered by the other
  targets, but no AVR code is run.
- Non-two's-complement signed representations. The code is written not to
  depend on representation; no such machine is available to test.
- Pre-C89 compilers, Visual C++ before 2010 beyond its declared fallback,
  and any vendor compiler not named above.
- Compilers other than the versions named above. Newer versions are expected
  to work; the project's CI will say.

## Evidence for a given release

Each release attaches `release-evidence-<version>.txt`: the commit, runner
and compiler versions, target triples, the stages executed and every skipped
check for each CI job. A skipped check is never presented as a pass; CI fails a
job whose skips are not on its documented allow-list
([`engineering-policy.md`](project/engineering-policy.md)).

CI status as of a specific commit is only what that run shows. This page is
the contract; the release evidence file is the proof.
