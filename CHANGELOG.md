# Changelog

All notable changes are recorded here. The format follows
[Keep a Changelog](https://keepachangelog.com/), and the project follows
[Semantic Versioning](https://semver.org/) as defined in
[`docs/stability.md`](docs/stability.md). Every change that alters behaviour or
the installed layout has a **Migration** note.

## [Unreleased]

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
  [`docs/engineering-policy.md`](docs/engineering-policy.md).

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

## [1.0.1]

See the GitHub release notes for `v1.0.1`.

## [1.0.0]

See the GitHub release notes for `v1.0.0`.
