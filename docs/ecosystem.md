# Ecosystem and integration status

One page, one answer to "can I use strictnum with X, and who looks after it?"
The status of every integration is updated as part of each release
([`maintenance.md`](maintenance.md), "Releasing").

## Status labels

| Label | Meaning |
|---|---|
| **maintained** | Supported. Built and consumed from a clean directory by CI on every commit; breakage is treated as a bug and fixed by the owner. |
| **tested** | Built and consumed by CI on every commit, but not published where users normally obtain it (for example, not yet in a package registry). |
| **experimental** | Present, but not covered by CI. May break without notice. |
| **not provided** | Nothing exists. Not planned unless stated. No speculative integrations are listed as available. |

## Status

| Integration | Status | How it is tested | Owner |
|---|---|---|---|
| Direct vendoring (copy `strictnum.h`) | **maintained** | Every CI job compiles the header directly | @Bombay-Boyz |
| CMake `find_package(strictnum CONFIG)` | **maintained** | `tests/test_install.sh`: install, move, `DESTDIR`, `--prefix`, `-m32` consumer; CMake 3.15.7 job | @Bombay-Boyz |
| CMake `FetchContent` | **maintained** | `tests/test_cmake_integration.sh` (local source and a real git fetch) | @Bombay-Boyz |
| CMake `add_subdirectory` | **maintained** | `tests/test_cmake_integration.sh` | @Bombay-Boyz |
| pkg-config (`strictnum.pc`) | **maintained** | `tests/test_install.sh` (verified with pkgconf; relocatable) | @Bombay-Boyz |
| Conan 2 | **tested** | `packaging/conan`: `conan create` plus a consumer `test_package`. Not published to ConanCenter. | @Bombay-Boyz |
| vcpkg | **tested** | `packaging/vcpkg`: overlay port installed and consumed. Not in the vcpkg registry. | @Bombay-Boyz |
| Meson (wrap or `dependency()`) | **not provided** | | |
| Bazel | **not provided** | | |
| OS package managers (apt, dnf, Homebrew, Nix, ...) | **not provided** | | |

The header has no dependencies and no build step, so any build system can use
it by adding the include directory; that route is **maintained** without a
dedicated integration. For a complete walkthrough of the maintained options see
[`integration.md`](integration.md).

## Publishing status

`tested` is not `published`. Registry submissions (ConanCenter, vcpkg) need a
tagged release and a manual step; the procedure is in
[`../packaging/README.md`](../packaging/README.md). When a registry accepts a
recipe, this table changes in the same commit.
