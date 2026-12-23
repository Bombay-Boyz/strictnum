# strictnum

[![CI](https://github.com/Bombay-Boyz/strictnum/actions/workflows/ci.yml/badge.svg)](https://github.com/Bombay-Boyz/strictnum/actions/workflows/ci.yml)
[![OpenSSF Scorecard](https://api.securityscorecards.dev/projects/github.com/Bombay-Boyz/strictnum/badge)](https://securityscorecards.dev/viewer/?uri=github.com/Bombay-Boyz/strictnum)

**`strictnum.h`: strict, fixed-width integer parsing for C and C++.** One
header, no dependencies, the same behaviour from C89 and C++98 to C23 and C++23.

It converts a *complete* byte sequence to an exact-width integer, or returns a
specific error. It is meant for configuration values, protocol fields and other
input where partial conversion and silent wrapping are unacceptable.

```c
#include <stdio.h>
#include "strictnum.h"

int main(int argc, char **argv)
{
    sn_u16 port;
    if (argc != 2) {
        fprintf(stderr, "usage: %s PORT (1..65535)\n", argv[0]);
        return 1;
    }
    if (sn_parse_u16_range_z(argv[1], 1u, 65535u, &port) != SN_OK) {
        fprintf(stderr, "invalid port; expected 1..65535\n");
        return 1;
    }
    printf("port = %u\n", (unsigned)port);
    return 0;
}
```

**Parsing untrusted input? Read [what the caller must guarantee](docs/security.md)
first** (pointer validity, `_z` termination, bounding the length, never
truncating).

## Why not `atoi` or `strtol`?

| | `atoi` | `strtol` / `strtoul` | `strictnum` |
|---|---|---|---|
| Reports errors | No: returns 0 on garbage | Only if you check `errno` and the end pointer | Always: one status code |
| `"12abc"` | Accepted as 12 | Accepted unless you check the end pointer | Rejected |
| Leading space or `+` | Accepted | Accepted | Rejected (opt in with flags) |
| Overflow | Undefined behaviour | `ERANGE`, only for `long` | Detected for every fixed-width type |
| Target type | `int` | `long` / `unsigned long` | `i8` to `i64`, `u8` to `u64`, plus `size_t`, `int`, `long` |
| Valid range in the call | No | No | Yes (`_range`) |
| Output on failure | n/a | Modified | Left unchanged |

## How it compares with the other strict parsers

| | Whole input | Bounds in the call | Prefix parse | Output types | Needs |
|---|---|---|---|---|---|
| `strtonum` (OpenBSD; `libbsd` on Linux) | Yes | Yes | No | `long long` | BSD libc or `libbsd`; base 10 |
| NetBSD `strtoi` / `strtou` | Yes | Yes | Yes | `intmax_t` | NetBSD |
| GLib `g_ascii_string_to_*` | Yes | Yes | No | 64-bit | GLib and `GError` |
| `std::from_chars` | No (check the end pointer) | No | Yes | any integer type | C++17 or later |
| **strictnum** | **Yes** | **Yes** | **Yes** (`sn_scan_*`) | **exact-width and native** | **one header; C89 to C23, C++98 to C++23** |

Choose `std::from_chars` if you are already on C++17 and want standard-library
integration; choose GLib if you already depend on it; choose strictnum when you
need identical, strict semantics in C and C++ across old and new toolchains
with nothing to link. See [`docs/migration.md`](docs/migration.md) for each
replacement and [`docs/benchmarks.md`](docs/benchmarks.md) for how to measure
it yourself (the project makes no performance claim).

## What it does, precisely

- **Whole-input validation.** `"12abc"`, `" 12"` and `"12 "` are rejected.
- **Plain syntax.** Signed types accept an optional leading `-`. Leading zeros
  are accepted (`"007"` is 7), and `-0` is accepted for signed types. `+`,
  whitespace, digit separators and automatic prefixes are rejected unless you
  ask for them with flags.
- **No unsigned negation.** Unsigned parsers reject `-`, including `-0`.
- **Checked range.** Overflow is detected before the multiply/add.
- **Transactional output.** `*out` is written only on `SN_OK`.
- **Defined error precedence.** A syntax error anywhere beats an earlier range
  error ([`docs/grammar.md`](docs/grammar.md) is the normative grammar).
- **Locale independent, reentrant.** No `<ctype.h>`, locale, `errno`, global
  state or allocation; O(n) time and O(1) space.
- **Explicit lengths.** Parse a non-NUL-terminated slice directly.

## Install

**Copy the header.** Put `strictnum.h` in your tree and `#include "strictnum.h"`.
Every function has internal linkage, so it can be included from any number of
translation units.

**CMake.**

```cmake
include(FetchContent)
FetchContent_Declare(strictnum
    GIT_REPOSITORY https://github.com/Bombay-Boyz/strictnum.git
    GIT_TAG        v1.0.2)
FetchContent_MakeAvailable(strictnum)
target_link_libraries(my_application PRIVATE strictnum::strictnum)
```

or `find_package(strictnum 1 CONFIG REQUIRED)` after `cmake --install`.
**Meson:** `dependency('strictnum', fallback: ['strictnum', 'strictnum_dep'])`.
**pkg-config, Bazel, Conan, vcpkg, language bindings (FFI)** and the exact
status of each are in [`docs/integration.md`](docs/integration.md).

## API at a glance

```text
sn_status sn_parse_<type>(text, len, &out);              /* decimal, explicit length   */
sn_status sn_parse_<type>_base(text, len, base, &out);   /* base 2..36, no prefixes    */
sn_status sn_parse_<type>_z(text, &out);                 /* NUL-terminated             */
sn_status sn_parse_<type>_base_z(text, base, &out);
sn_status sn_parse_<type>_range(text, len, lo, hi, &out);      /* + _base, _z, _base_z */
sn_status sn_parse_<type>_ex(text, len, base, flags, &out, &err_pos);   /* + _z       */
sn_status sn_scan_<type>(text, len, &out, &consumed);    /* a number at the START      */
sn_status sn_parse_size / _uint / _ulong / _int / _long(...);   /* platform types      */
const char *sn_status_string(sn_status);
```

`<type>` is `i8 i16 i32 i64 u8 u16 u32 u64`. The status is one of `SN_OK`,
`SN_ERR_EMPTY`, `SN_ERR_SYNTAX`, `SN_ERR_RANGE`, `SN_ERR_ARG`, and every parser
is marked must-use, so a compiler warns if you ignore it. The `_ex` flags are
`SN_F_ALLOW_PLUS`, `SN_F_TRIM_SPACE` and `SN_F_NO_LEADING_ZERO`. C++ gets the
overload `sn_parse(text, len, &out)` and C11 gets `SN_PARSE(...)`. The full
reference, every signature and every macro are in
[`docs/API.md`](docs/API.md), checked against the header in CI.

## Documentation

Start at [`docs/README.md`](docs/README.md); the usual entry points are:

- [`docs/TUTORIAL.md`](docs/TUTORIAL.md): a guided tour, from the first parse to
  ranges, bases, scans and C++.
- [`docs/API.md`](docs/API.md), [`docs/grammar.md`](docs/grammar.md): reference.
- [`docs/migration.md`](docs/migration.md): from `atoi`, `strtol`, `sscanf`,
  `strtonum`, GLib and `std::from_chars`.
- [`docs/security.md`](docs/security.md), [`docs/portability.md`](docs/portability.md),
  [`docs/stability.md`](docs/stability.md), [`docs/integration.md`](docs/integration.md).
- [`docs/TESTING.md`](docs/TESTING.md), [`docs/benchmarks.md`](docs/benchmarks.md),
  [`CHANGELOG.md`](CHANGELOG.md).
- Maintainers: [`docs/project/engineering-policy.md`](docs/project/engineering-policy.md),
  [`docs/project/maintenance.md`](docs/project/maintenance.md),
  [`docs/project/ecosystem.md`](docs/project/ecosystem.md).

Runnable examples are in [`examples/`](examples): `port.c`, `kv.c`,
`max_lines.c`, `tokenize.c`, `hexmask.c`, `config_ranges.c` and `cpp_string.cpp`.

## Provenance and assurance

`strictnum` started as a learning exercise in C and was built with AI
assistance (Claude, by Anthropic). That is stated plainly so you can weigh it;
what it rests on is evidence you can inspect and rerun:

- a normative [grammar](docs/grammar.md) and a language-neutral vector file
  (6,000+ rows) generated by an independent reference implementation and run
  through every entry point;
- differential testing against `strtoll`/`strtoull` and a naive oracle,
  libFuzzer harnesses under ASan, UBSan and MSan, and **100% line and function
  coverage** of the header across its configuration matrix, plus mutation
  testing of the tests themselves;
- strict warning profiles, clang-tidy, cppcheck, shellcheck and the Clang
  analyzer as gates, and a CI matrix covering GCC, Clang, MSVC, TinyCC, 32-bit,
  big-endian and embedded targets, with skipped checks recorded rather than
  counted as passes.

What is and is not verified is spelled out in
[`docs/portability.md`](docs/portability.md); releases carry a per-job evidence
file, an SBOM and build-provenance attestations. Review it as you would any
dependency, and please report bugs.

## Reentrancy and concurrency

No mutable global state, allocation, locale changes or `errno` side effects.
Calls are reentrant and may run concurrently provided each call has valid input
memory that is not being modified concurrently and its own output object.

## Non-goals

Floating-point conversion, locale-aware parsing and automatic base or prefix
inference are outside the library's scope. (Whitespace trimming and a leading
`+` are available only when you ask for them with `_ex` flags.)

## Contributing and conduct

See [`CONTRIBUTING.md`](CONTRIBUTING.md) and the
[code of conduct](CODE_OF_CONDUCT.md). Report vulnerabilities privately as
described in [`SECURITY.md`](SECURITY.md). For a bug report include a minimal
failing input, the expected and actual result, the compiler and version, the
target architecture and the exact build command.

## License

MIT. See [`LICENSE`](LICENSE).
