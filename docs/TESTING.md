# Testing and verification

Run the local test driver from any working directory:

```sh
sh tests/run_all.sh
```

The script uses `CC` and `CXX` when set, otherwise `cc` and `c++`. It creates
its build products in a temporary directory and removes them on exit.

## Local checks

The driver runs the C99 differential/property suite with and without the
optional 64-bit API, C89 fallback suites (including native 64-bit `long` when
available), C11/C17 and available C23 modes, the full portable suite in supported C++
standards, documentation compilation, example runtime tests, and available
Clang sanitizer/fuzzer checks. It also attempts native x86 32-bit execution.

Optional local facilities may be skipped when the compiler/runtime is absent.
Every skip is recorded with a tag and listed at the end of the run. To fail on
unexpected skips (as CI does), set `STRICT_SKIPS=1` and list the tolerated tags
in `ALLOW_SKIPS`:

```sh
STRICT_SKIPS=1 ALLOW_SKIPS="fuzz-delegated" RUN_FUZZER=0 sh tests/run_all.sh
```

To require specific facilities locally:

```sh
REQUIRE_FUZZER=1 sh tests/run_all.sh
REQUIRE_32BIT=1 sh tests/run_all.sh
REQUIRE_SANITIZERS=1 sh tests/run_all.sh
```

The runner probes toolchain/runtime availability with a minimal program first.
Once a capability is established, compilation or execution failures in the
actual project tests are failures, not skips. CI requires sanitizer execution
on the native Unix matrix.

A local skip is not evidence that a platform passed. The corresponding CI job
must run before claiming that target is verified.

## Stress suite

`tests/stress/` complements the driver above. Run it on every change:

```sh
sh tests/stress/run_stress.sh quick
sh tests/stress/run_stress.sh full
```

`.github/workflows/stress.yml` runs it on each push and pull request, and runs
`full` nightly. To run it before every local push, put the `quick` command in
`.git/hooks/pre-push` and make that file executable.

It covers a differential test against a separately written model of the
grammar, guard-page and sanitizer memory checks, threads and signal handlers,
C and C++ standard modes, required compile failures, object-file symbol checks,
CBMC proofs, and (in `full`) fuzzing and planted-bug checks. A new public
function with no test fails the `tools` part.

It needs a POSIX system. GCC, G++, Clang, Clang++, multilib, TCC, Valgrind,
CBMC, binutils and Python 3 are used when present; a missing tool is listed as
skipped, and fails the run with `STRICT_SKIPS=1`.

Limits: a passing run is not a proof of correctness. The CBMC proofs cover only
the strict `_base` and `_base_z` parsers for `i8`, `u8`, `i16` and `u16`, up to
10 bytes in base 2 and 6 bytes in bases 10, 16 and 36 (`quick`: base 16 only).
The suite does not run on MSVC, macOS, big-endian or EBCDIC targets.

## The additive API

`tests/test_extended.c` covers everything beyond the 32 strict parsers:
bounded parsing, platform types, flags and error positions, prefix scans, the
C++ overloads and the C11 macros. It is written in the common subset of C89 and
C++98 and runs in every language mode. Its checks are of four kinds: the
extended entry points are compared with the strict core on random input (with
no flags they must accept exactly what the core accepts); error positions and
prefix lengths are compared with a deliberately naive separate scanner; flags
and boundaries are checked against hand-written tables; and a differential
check proves that **no byte after the given length is ever read**, by changing
the byte after a prefix and requiring an unchanged result (the test also runs
under AddressSanitizer). `tests/test_ffi.c` checks the extern-linkage wrappers
without including the header, as a binding would see them. `tests/test_nodiscard.sh`
proves that an ignored status draws a warning and that the opt-out works, and
`tests/test_version_trap.sh` proves that two different header versions in one
translation unit are reported.

## Coverage and mutation testing

```sh
sh tests/run_coverage.sh        # line/function/branch coverage of strictnum.h, floors enforced
python3 tests/mutate.py --sample 80   # does the suite notice deliberate bugs?
```

Coverage is merged across the whole configuration matrix (needs GCC and
`gcovr`); line and function coverage must be 100% and the branch floor only
moves up. `tests/mutate.py` changes one operator or constant of the
implementation at a time and checks that a test fails; survivors are reviewed
(see [`project/engineering-policy.md`](project/engineering-policy.md)). The
coverage job gates a release; the mutation job reports.

## Reproducing CI locally

`.devcontainer/Dockerfile` contains every tool the runner and the analysis
script can use (GCC and Clang, multilib for 32-bit, qemu-user, clang-tidy,
cppcheck, shellcheck, CMake, Meson, gcovr, TinyCC, cross compilers):

```sh
docker build -t strictnum-dev -f .devcontainer/Dockerfile .
docker run --rm -v "$PWD":/work -w /work strictnum-dev sh tests/run_all.sh
```

CTest is the portable entry point for the suites that need no toolchain
juggling: after `cmake -S . -B build`, `ctest --test-dir build` runs the
differential, portable, extended, vector, hygiene, multi-translation-unit and
example tests on any platform. `tests/run_all.sh` adds the toolchain-specific
stages (other compilers, sanitizers, fuzzing, cross targets, packaging).

## Documentation and example checks

```sh
sh tests/check_docs.sh
sh tests/test_examples.sh
```

The example tests compile `examples/port.c`, `examples/kv.c`, and
`examples/max_lines.c` (including the C89 no-64 fallback), then exercise
normal input, port-zero/range rejection, embedded NUL rejection, LF/CRLF and
bare-CR handling, empty input, and overlong physical-line draining.

## Semantic fuzzing

`tests/fuzz_strictnum.c` is a libFuzzer entry point. It compares the parser's
status and result against an independent shape validator plus `strtoll` /
`strtoull`, checks that output sentinels remain unchanged on failure, and
compares explicit-length and NUL-terminated calls when no embedded NUL exists.
The input is capped at 256 bytes and each input is checked in one or two
selected bases to keep the campaign bounded.

For a longer local campaign, use a temporary corpus directory so that
libFuzzer does not add generated inputs to the checked-in regression corpus:

```sh
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM
mkdir -p "$tmp/corpus"
cp -R tests/fuzz_corpus/. "$tmp/corpus/"
clang -std=c99 -O1 -g -fsanitize=fuzzer,address,undefined \
  tests/fuzz_strictnum.c -o "$tmp/fuzz_strictnum"
"$tmp/fuzz_strictnum" -max_len=256 -max_total_time=3600 \
  -rss_limit_mb=512 -timeout=5 "$tmp/corpus"
```

Keep minimized crashing or mismatching inputs as regression corpus entries
and convert important discoveries into deterministic tests.


## Additional test programs

| Command | What it checks |
|---|---|
| `sh tests/run_static_analysis.sh` | GCC/Clang strict warning profiles, clang-tidy, cppcheck, shellcheck. `STRICT_ANALYSIS=1` makes a missing tool fatal. |
| `sh tests/test_install.sh` | Install layout, relocation (moved prefix, `DESTDIR`, `--prefix`, space in path, custom include dir), no build-path leaks, pkg-config and CMake consumers, `-m32` consumer. |
| `sh tests/test_cmake_integration.sh` | `FetchContent` (local and git fetch) and `add_subdirectory`, C and C++. |
| `sh tests/test_unsupported.sh` | Unsupported integer models fail at compile time with a precise message. |
| `sh tests/run_cross.sh` | Big-endian runtime under qemu-user; embedded compile-only. `REQUIRE_CROSS=1` makes a missing target fatal. Not combinable with `gcc-multilib` on one machine. |
| `sh tests/test_packaging.sh` | Conan and vcpkg recipes (set `VCPKG_ROOT`; `REQUIRE_PACKAGING=1`). |
| `sh tests/api_inventory.sh --check` | The public surface equals `docs/api-inventory.txt`. |
| `python3 tests/vectors/gen_vectors.py --check` | The vector file equals the oracle's output. |
| `sh tests/measure_code_size.sh` | Per-translation-unit code size (evidence for [`docs/integration.md`](integration.md)). |
| `sh tests/collect_evidence.sh <job>` | Environment record used for release evidence. |
| `sh tests/check_api_docs.sh` | Every public symbol is documented in `docs/API.md`; no invented symbols. |
| `sh tests/check_docs.sh` | Documentation code blocks compile; blocks marked `c run` / `cpp17 run` (the migration examples) are compiled **and executed**; relative links resolve. |
| `sh tests/run_benchmark.sh [--quick]` | Optional benchmark. `--quick` (used by `run_all.sh`) builds it and verifies strictnum, checked `strtol`/`strtoul` and `std::from_chars` agree on every input; no timings are kept. |
| `sh tests/make_release_assets.sh` and `sh tests/build_release_bundle.sh` | Build the release assets and the evidence/notes/checksum bundle (the same scripts the release uses). |

CTest and the scripts that call `ctest --test-dir` need CMake 3.20 or newer;
the library itself needs only 3.15.

## CI coverage

`.github/workflows/ci.yml` defines these jobs (the release job requires every
one to succeed):

- `unix-native`: Linux x86-64 and ARM64, macOS Intel and Apple Silicon;
- `linux-32-bit`: x86 32-bit execution (ILP32);
- `compiler-matrix`: GCC 9, GCC 14 and Clang 15 in addition to the defaults;
- `tinycc`: an independent compiler front end;
- `cross-targets`: big-endian s390x and PowerPC32 execution under qemu-user,
  AVR and Cortex-M0 compile-only;
- `windows-msvc`: MSVC x64 and x86;
- `cmake-minimum`: CMake 3.15.7;
- `semantic-fuzz`: seeded Clang/libFuzzer campaign (plus the nightly campaign
  in `fuzz-nightly.yml`);
- `static-analysis`: the static analysis gate, API inventory and vector
  freshness;
- `packaging`: Conan and vcpkg recipes;
- `release-assets`: builds the complete release bundle on every run (pull
  requests included) so the release path is exercised before a tag exists;
- `release-gate` and `release`: tags only; `release` only publishes.

The Windows job uses MSVC's supported C language mode; it does not claim
strict C89 compiler conformance.

All jobs that run `tests/run_all.sh` set `STRICT_SKIPS=1` with an explicit
allow-list. The Unix native jobs require sanitizer execution. The Linux 32-bit job
requires actual 32-bit compilation and execution. The dedicated fuzzing
job requires the Clang libFuzzer runtime and executes a mandatory
semantic fuzzing campaign.

A green run verifies only the listed configurations. It does not establish
compatibility with every compiler, operating system, architecture or C
implementation. The CI badge in the README shows the current status.

EBCDIC systems and execution on 8-/16-bit microcontrollers are not verified;
see [`docs/portability.md`](portability.md) for the full matrix.


## Header and integration checks

The local runner also verifies that private implementation macros do not leak,
that the header can be included by multiple C and C++ translation units without
linker collisions, and (with Clang) that the header declares no
implementation-reserved identifiers. When CMake is installed, it installs the
package into a temporary prefix and builds a separate consumer using
`find_package(strictnum CONFIG REQUIRED)`.

The semantic fuzzer starts from the checked-in seeds in `tests/fuzz_corpus/`.
Fuzzing is still probabilistic: retain every minimized crash or semantic
mismatch as a deterministic regression test before changing the implementation.


## CTest and CMake integration

For a top-level checkout, CMake enables the CTest suite by default
(`strictnum.core`, `core_no64`, `portable`, `portable_no_stdint_no64`,
`digit_fallback`, `hygiene`, `multi_tu` and `namespace`):

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

When strictnum is added with `add_subdirectory()`, installation and its
standalone CTest suite default to OFF. A parent project can opt in explicitly
with `STRICTNUM_INSTALL=ON` or `STRICTNUM_BUILD_TESTS=ON`.

The shell runner remains the authoritative cross-standard and portability
suite. `tests/check_docs.sh` compiles each Markdown C/C++ snippet; complete
examples are separately linked and executed by `tests/test_examples.sh`.
CTest is an integration point, not a replacement for that matrix.
