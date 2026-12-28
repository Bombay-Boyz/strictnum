# Changelog

All notable changes are recorded here. The format follows
[Keep a Changelog](https://keepachangelog.com/), and the project follows
[Semantic Versioning](https://semver.org/) as defined in
[`docs/stability.md`](docs/stability.md). Every change that alters behaviour or
the installed layout has a **Migration** note.

## [Unreleased]

No change to what any existing function accepts, rejects or returns: every
addition is a new name or an opt-in, and the full vector suite passes unchanged.

### Testing

- **Added: stress suite** in `tests/stress/`, run by `.github/workflows/stress.yml`
  (see `docs/TESTING.md`). No library code changed.

### Library

- **Faster parsing, same behaviour.** The overflow test now branches
  predictably, and ASCII digits are decoded with a lookup table. The table
  makes each translation unit that parses somewhat larger.

- **Added: bounded parsing.** `sn_parse_<T>_range`, `_base_range`, `_range_z` and
  `_base_range_z` parse and require the value to lie in an inclusive `[lo, hi]`;
  a value outside it is `SN_ERR_RANGE`, `lo > hi` is `SN_ERR_ARG`.
- **Added: platform-type parsers** `sn_parse_size`, `sn_parse_uint`,
  `sn_parse_ulong`, `sn_parse_int` and `sn_parse_long` (each with `_base`, `_z`,
  `_base_z`), so callers need no `#if SIZE_MAX` ladders.
- **Added: flags and error position.** `sn_parse_<T>_ex` and `_ex_z` take
  `SN_F_ALLOW_PLUS`, `SN_F_TRIM_SPACE` and `SN_F_NO_LEADING_ZERO` and report the
  offset of the first bad byte. With no flags they accept exactly what the plain
  parsers accept.
- **Added: prefix scans.** `sn_scan_<T>` and `sn_scan_<T>_base` parse a number at
  the start of a buffer and report the bytes consumed.
- **Added: C++ overloads** (`sn_parse`, `sn_parse_z`) and **C11 generic macros**
  (`SN_PARSE`, `SN_PARSE_Z`), switched off by `STRICTNUM_NO_OVERLOADS` and
  `STRICTNUM_NO_GENERIC`.
- **Added: `SN_NODISCARD`.** Every parser is marked must-use (`[[nodiscard]]`,
  `warn_unused_result` or `_Check_return_`), because ignoring the status silently
  keeps a default value. *Migration:* code that ignores a status now warns; check
  the status, or define `STRICTNUM_NO_NODISCARD`.
- **Changed (performance, no behaviour change): the overflow bound is computed
  once per call** instead of dividing once per digit, and the `_z` functions scan
  the string once instead of twice. With a runtime base this roughly halves the
  time for decimal input in the project's own harness (`docs/benchmarks.md`).
- **Fixed: `-Wlong-long` noise** from the C89 `long long` extension path
  (`STRICTNUM_NO_STDINT` with `STRICTNUM_USE_LONG_LONG`); the typedefs are now
  marked `__extension__` on GCC and Clang, and the project no longer needs
  `-Wno-long-long` to test it.
- **Added: `STRICTNUM_INLINE`**, a keyword override for compilers the header
  does not recognise (plain `static` there draws unused-function warnings).
- **Added:** an `#error` if `SN_OK` or an `SN_ERR_*` name was already defined as
  a macro; the version macros now precede the include guard, so two different
  versions of the header in one translation unit give a macro-redefinition
  diagnostic. `SPDX-License-Identifier: MIT` on the first line of the header, a
  proof comment for the signed-result construction, and a name index in the
  header comment for the macro-generated functions.

### Build and packaging

- **Added** an optional extern-linkage library for language bindings
  (`ffi/`, `-DSTRICTNUM_BUILD_FFI=ON`); **Meson** support (`meson.build`) and a
  **Bazel** `BUILD.bazel`; CMake options for the configuration macros
  (`STRICTNUM_NO_64`, `STRICTNUM_NO_STDINT`, `STRICTNUM_USE_LONG_LONG`,
  `STRICTNUM_NO_NODISCARD`) and `STRICTNUM_BUILD_EXAMPLES`, which builds and tests
  the examples under CTest.
- **Added** `tests/prepare_registry_submission.sh`, which writes the ConanCenter
  and vcpkg submission files from a release (checksums computed, not copied).
- Releases now include an SPDX software bill of materials and signed
  build-provenance attestations for every asset.

### Documentation, examples and project

- **Fixed: `docs/security.md` showed a reader that silently truncated its
  input** (it parsed the first 16 bytes of a longer field, so `0000000000000000042`
  was accepted as 0). The sample now rejects a full buffer, the advice says
  "reject, never truncate", and the sample is compiled **and run** by
  `tests/check_docs.sh`, which now also handles indented code fences (such
  blocks were previously skipped).
- **Added** `docs/README.md` (index), new sections in `API.md`, `grammar.md`,
  the tutorial, `integration.md`, `stability.md`, `portability.md`,
  `migration.md` (bounded parsing, `strtonum` and GLib) and `benchmarks.md` (a C
  harness and a before/after measurement); four new examples (`tokenize.c`,
  `hexmask.c`, `config_ranges.c`, `cpp_string.cpp`); `port.c` now uses the range
  API. The README is shorter and now compares strictnum with the nearest
  alternatives; the stale pre-release `SN_NTS` note was removed; the tutorial's
  section 7 was repaired.
- **Moved:** `TUTORIAL.md` and `TESTING.md` into `docs/`, and the maintainer pages
  (`engineering-policy.md`, `maintenance.md`, `ecosystem.md`) into `docs/project/`.
  *Migration:* update any link to the old paths.
- **Removed** the unenforced `.clang-format`; style is by example
  (`CONTRIBUTING.md`).
- **Verification:** a test suite for the additive API (`tests/test_extended.c`),
  a second libFuzzer harness, MemorySanitizer fuzzing, a coverage job (line and
  function coverage of the header are 100%), a mutation-testing harness
  (`tests/mutate.py`) and tests for the must-use annotation and the version trap.
- **Repository:** Dependabot for the pinned GitHub Actions, a weekly run of the
  full CI matrix, an OpenSSF Scorecard workflow, `CODEOWNERS`, issue-template
  configuration with feature and documentation templates, a code of conduct that
  names an enforcement path, a development container, OSS-Fuzz templates, and a
  maintainer checklist for repository settings and succession.

## [1.0.2] - 2026-12-07

### Fixed

- **`strictnum.pc` was not relocatable.** It embedded the configure-time install
  prefix, so a moved, copied or `DESTDIR`-staged install pointed pkg-config at
  paths that no longer existed (and a prefix containing a space produced an
  unusable `-I` flag). The file now derives every path from its own location
  (`${pcfiledir}`) and contains no absolute path.
  *Migration:* none; rebuild and reinstall.
- **CMake package installed to an architecture-specific directory.** The
  package is architecture independent, but was installed under `LIBDIR`, which
  on Debian/Ubuntu multiarch systems is `lib/<triplet>`; a `-m32` consumer could
  not find it. It now installs to `share/cmake/strictnum`.
  *Migration:* `find_package(strictnum)` with `CMAKE_PREFIX_PATH` works
  unchanged. If you set `strictnum_DIR` to the old `lib*/cmake/strictnum`
  directory, change it to `share/cmake/strictnum`.
- Header no longer triggers `-Wswitch-default` / `-Wcovered-switch-default`
  (`sn_status_string` uses an `if` chain), clang `-Wunsafe-buffer-usage`, or
  GCC C++ `-Wuseless-cast` when compiled under strict warning profiles. The
  last two are scoped suppressions documented in
  [`docs/project/engineering-policy.md`](docs/project/engineering-policy.md).

- The generated public API inventory omitted the public type `sn_status`
  (its typedef spans several lines); it is now listed. No code change.
- Test scripts no longer fail on macOS: temporary directories are canonicalised
  (macOS `TMPDIR` ends in `/` behind a symlink), and `api_inventory.sh` no
  longer depends on locale collation or GNU `sed`.

### Changed

- The header states the `CHAR_BIT == 8` requirement and fails with a precise
  `#error` message (the build already failed on such platforms, with a less
  helpful one). Portability wording now says exactly what is verified; see
  [`docs/portability.md`](docs/portability.md).
- Internal helper `strictnum_detail_prep` takes the length by value. Not public
  API.
- The 32-bit probe in `tests/run_all.sh` now includes the standard headers the
  tests use, so a half-installed multilib toolchain is reported as unavailable
  (fatal under `REQUIRE_32BIT=1`) instead of failing later inside the tests.

### Added

- Language-neutral semantic test vectors (`tests/vectors`, 6 000+ rows) generated
  by an independent Python reference implementation, run through every public
  entry point with a coverage-matrix check.
- Normative grammar ([`docs/grammar.md`](docs/grammar.md)), portability
  contract and verification matrix, stability policy with a generated public
  API inventory, engineering policy, and integration guide.
- Install/relocation matrix test; `FetchContent`, `add_subdirectory` and
  git-fetch integration tests; CMake 3.15 minimum verified in CI.
- Big-endian (s390x, PowerPC32) runtime tests under qemu-user and AVR /
  Cortex-M0 compile-only checks.
- Static-analysis gate (GCC/Clang strict profiles, clang-tidy, cppcheck,
  shellcheck) with no baseline and a documented suppression registry.
- Skip ledger and `STRICT_SKIPS`/`ALLOW_SKIPS` so a skipped check can never be
  mistaken for a pass; per-job release evidence; release gate; deterministic
  release assets with SHA-256 checksums.
- Seeded per-commit fuzz campaign and a nightly time-boxed campaign.
- In-tree Conan 2 recipe and vcpkg overlay port, tested in CI (not yet
  published to the registries).
- [`docs/API.md`](docs/API.md): reference for every public symbol, enforced by
  `tests/check_api_docs.sh` (a public symbol missing from the page, or an
  invented one on it, fails CI).
- [`docs/migration.md`](docs/migration.md): migrating from `atoi`, `strtol`,
  `sscanf` and `std::from_chars`. Its example programs are compiled **and run**
  by `tests/check_docs.sh` on every CI job, so documented claims about other
  APIs' behaviour are verified.
- [`docs/security.md`](docs/security.md) (caller responsibilities),
  [`docs/project/ecosystem.md`](docs/project/ecosystem.md) (integration status and owners),
  [`docs/project/maintenance.md`](docs/project/maintenance.md) (supported versions, reporting,
  release and deprecation policy).
- Reproducible benchmark harness (`bench/`, `tests/run_benchmark.sh`,
  [`docs/benchmarks.md`](docs/benchmarks.md)) that first verifies that
  strictnum, a fully checked `strtol`/`strtoul` and `std::from_chars` agree on
  every input, then times them. The project makes no performance claim.
- The release bundle (evidence file, checksums, release notes with version,
  commit SHA and a link to the platform matrix) is assembled by
  `tests/build_release_bundle.sh`, which CI runs on every pull request
  (`release-assets` job), so only the final publish step is first exercised by
  a real tag.
- `tests/check_release_metadata.sh` now also verifies the version in
  `vcpkg.json` and the `GIT_TAG` pins in the documentation.

## [1.0.1] - 2026-11-19

### Changed

- The release is gated on CI: a tag publishes only if every job succeeded.
- Documented that leading zeros are accepted (`"007"` is 7) and that `-0` is
  accepted for signed types; README corrections.
- The repository now contains only what library users and contributors need
  (internal planning and one-off scripts were removed).

*Migration:* none. No change to parsing behaviour or public API.

## [1.0.0] - 2026-11-18

Initial public release: strict whole-input parsing for `i8` to `i64` and `u8` to
`u64` in decimal and bases 2 to 36, explicit-length and NUL-terminated entry
points, five status codes, transactional output, no dependencies, C89/C++98
compatible and tested across the platform matrix in `docs/portability.md`; a
CMake package, pkg-config file and namespaced include path; a normative grammar,
language-neutral vectors, differential tests, fuzzing, examples and a tutorial.

[Unreleased]: https://github.com/Bombay-Boyz/strictnum/compare/v1.0.2...HEAD
[1.0.2]: https://github.com/Bombay-Boyz/strictnum/compare/v1.0.1...v1.0.2
[1.0.1]: https://github.com/Bombay-Boyz/strictnum/compare/v1.0.0...v1.0.1
[1.0.0]: https://github.com/Bombay-Boyz/strictnum/releases/tag/v1.0.0
