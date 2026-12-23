# Engineering policy: releases, fuzzing, static analysis

This page is the project's written process. Every rule here is enforced by a
script or CI job named next to it; nothing relies on memory.

## 1. Release gate and evidence

A release tag (`vX.Y.Z`) publishes only if **all** of these hold, on the tagged
commit, in the same workflow run:

1. Every CI job succeeded (`release-gate` fails the release if any job failed,
   was skipped or was cancelled).
2. `STRICTNUM_RELEASE=1 sh tests/check_release_metadata.sh` passes: header
   version = tag, version consistent everywhere, `CHANGELOG.md` has a section
   for exactly this version, and the documents the README relies on exist.
3. The tagged commit is reachable from `main`.
4. Release assets are built from the commit by `tests/make_release_assets.sh`
   (deterministic tarball, the header, `LICENSE`, `SHA256SUMS`) and the
   released `strictnum.h` is byte-identical to the committed one.
5. Per-job **evidence** (`tests/collect_evidence.sh`) is attached as
   `release-evidence-X.Y.Z.txt`: commit, runner OS, compiler and tool
   versions, target triples, the stages executed and every skipped check.
6. The release notes state the version, the commit SHA, the evidence file, the
   checksums and a link to the platform matrix, followed by the curated
   changelog section.

**The release pipeline is exercised on every pull request.** The
`release-assets` job runs the release metadata check, builds the assets, and
assembles the evidence, checksums and notes with `tests/build_release_bundle.sh`
on every run, not only on tags. A tag therefore adds only the final publish
step (`gh release create`) to steps that CI has already run. The `release` job
re-verifies the checksums of the downloaded bundle before publishing.

### Skips are not passes

`tests/run_all.sh` records every skipped capability with a tag in a ledger.
With `STRICT_SKIPS=1`, any skip whose tag is not in `ALLOW_SKIPS` fails the
run. Each CI job sets its allow-list explicitly:

| Job | Allowed skips | Why |
|---|---|---|
| unix-native, Linux x64 and arm64 | `fuzz-delegated`, `32bit` | fuzzing has a dedicated job; 32-bit execution has its own `linux-32-bit` job, so these runners install no multilib |
| unix-native, macOS | `fuzz-delegated`, `gcc-analyzer`, `32bit` | Apple Clang has no GCC analyzer; no 32-bit user space |
| linux-32-bit | `fuzz-delegated` | everything else must run |
| compiler-matrix (older/newer compilers) | `fuzz-delegated`, `32bit`, `gcc-analyzer` where the compiler lacks it | per-compiler, listed in the workflow |

A toolchain that silently disappears therefore fails the job. Changing an
allow-list is a reviewed change to `ci.yml`.

## 2. Fuzzing policy

- **Every push and pull request** runs a deterministic, seeded libFuzzer
  campaign (`-seed=1`, 250 000 executions, ASan + UBSan, seeded from
  `tests/fuzz_corpus`). The same seed and corpus reproduce the same run.
- **Nightly** (`fuzz-nightly.yml`) runs a time-boxed campaign with a seed
  derived from the date. The seed, corpus and any crash artifact are uploaded
  and the seed is printed in the log.
- A **crash or sanitizer finding** fails the job and uploads the reproducer.
  Triage: reproduce locally with `./fuzz_strictnum <artifact>`; classify as
  library bug or harness bug; fix; add the reproducer to
  `tests/fuzz_corpus/` **and** add a vector row to
  `tests/vectors/gen_vectors.py` if it is a semantic case.
- The harness compares the library against an independent differential model
  of the grammar, so a *semantic* disagreement is reported the same way as a
  memory error.
- Security-relevant findings are handled per `SECURITY.md`.

## 3. Static analysis and warnings

`sh tests/run_static_analysis.sh` (CI job `static-analysis`, with
`STRICT_ANALYSIS=1` so a missing tool is a failure) runs, with every finding an
error:

- GCC strict profile (`-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion
  -Wshadow -Wcast-qual -Wundef -Wswitch-default -Wswitch-enum` and more) in C99,
  C89-fallback, C11, C++98 and C++17, plus `-Wold-style-cast` and
  `-Wuseless-cast` for C++;
- Clang `-Weverything` in C and C++, with **no warning disabled** except the
  language-compatibility warnings listed below;
- `clang-tidy` (`.clang-tidy`, `WarningsAsErrors: '*'`) on the header and the
  examples;
- `cppcheck --enable=all`;
- `shellcheck` over every shell script.

`gcc -fanalyzer` and the Clang static analyzer run in `tests/run_all.sh`.

### Suppressions

There is **no baseline file and no blanket suppression**. A suppression is
allowed only if it has (1) a written rationale, (2) the narrowest possible
scope, (3) an owner, and (4) a review trigger. The complete list:

| Where | What | Rationale | Review when |
|---|---|---|---|
| `strictnum.h`, implementation region | clang `-Wunsafe-buffer-usage` | A pointer+length API must index its input; each access is bounded by the caller-supplied length. Scoped with `push`/`pop`; only active on Clang versions that know the warning. | each LLVM major, or if bounds-annotation support lands |
| `strictnum.h`, implementation region (C++ with GCC only) | `-Wuseless-cast` | Generic casts are required in some integer models and redundant in others. Scoped with `push`/`pop`. | if the integer-model derivation is simplified |
| `strictnum.h`, 64-bit `long long` typedefs (GCC and Clang, only with `STRICTNUM_NO_STDINT` and `STRICTNUM_USE_LONG_LONG`) | `-Wlong-long` (and `__extension__` on the typedefs) | `long long` is a deliberate, opt-in C89 extension; the user asked for it with `STRICTNUM_USE_LONG_LONG`, so the header must not warn about it. Scoped with `push`/`pop` around the typedefs; verified without `-Wno-long-long` in `tests/run_all.sh`. | if the extension path is removed |
| `.clang-tidy` | `bugprone-easily-swappable-parameters` | Internal helper with a single caller pattern; public order is documented and fully covered by vectors. | if a public function gains swappable parameters |
| `.clang-tidy` | `bugprone-macro-parentheses` | Macro arguments are a type name and a pasted token; they cannot be parenthesized. | never (structural) |
| `.clang-tidy` | `cert-err33-c` | Ignored `printf`/`fprintf` results in example programs; no library code is affected. | if examples gain recoverable I/O |
| `run_static_analysis.sh` | `-Wno-c++-compat` (C), `-Wno-c++98-compat*` (C++) | These warn about portability to *other* language modes, which the header is tested in directly. | never (structural) |
| shell scripts (inline) | `SC2317`, `SC2086` | Functions invoked through `trap`; deliberate word-list variable. Marked at the line. | with the script |

Owner of all entries: the project maintainers.

### Coverage and mutation testing

Test counts say little about whether the tests would notice a regression, so
two measurements back them:

- **Coverage** (`tests/run_coverage.sh`, CI job `coverage`): line and function
  coverage of `strictnum.h`, merged across the configuration matrix (C89 without
  stdint, the `long long` extension, the non-ASCII letter table, 64-bit on and
  off, C and C++). The floors are line 100%, function 100% and a branch floor
  that only ever moves up (95% when introduced; compiler-generated branches in
  macro-expanded code make 100% unrealistic). A change that lowers coverage must
  add tests, not lower the floor.
- **Mutation testing** (`tests/mutate.py`, CI job `mutation`, weekly and on
  demand, report only): every operator and constant in the implementation is
  changed one at a time and the fast tests must fail. A surviving mutant is
  either added to the `EQUIVALENT` list in the script with a written reason, or
  it exposes a missing test and the test is written. The last full run found two
  real gaps (an over-read of the byte after the given length, and the whitespace
  set), both now covered by `tests/test_extended.c`.

## 4. Secure-development checklist

For contributors changing the header:

- [ ] No new dependence on `errno`, locale, `<ctype.h>`, allocation or global state.
- [ ] No signed overflow, no shift of a signed value, no out-of-bounds read for any `n`.
- [ ] Every new input class has a vector row (and oracle rule) before the code change.
- [ ] `sh tests/run_all.sh`, `sh tests/run_static_analysis.sh`, and the vectors pass.
- [ ] Public surface change: `api_inventory.sh --update` and a changelog entry.

Caller responsibilities (what the library cannot check) are in
[`security.md`](../security.md).
