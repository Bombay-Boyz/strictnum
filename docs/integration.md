# Integration guide

Pick the first row that fits. All of them give you the same header and the same
behaviour; they differ only in how the include path is set up. Every path below
is exercised by CI from a clean directory outside the repository.

| You want | Use | Tested by |
|---|---|---|
| Zero build-system involvement | Copy `strictnum.h` | `tests/multi_tu`, every suite |
| A CMake project, source vendored or fetched | `FetchContent` or `add_subdirectory` | `tests/test_cmake_integration.sh` |
| A CMake project, strictnum installed on the system | `find_package(strictnum CONFIG)` | `tests/test_install.sh` |
| Non-CMake build (Make, Meson, Bazel...) with a system install | `pkg-config` | `tests/test_install.sh` |
| A package manager | Conan or vcpkg | `tests/test_packaging.sh` (see status below) |

## 1. Copy the header

Copy `strictnum.h` into your tree and `#include "strictnum.h"`. Nothing to
link. Every function has internal linkage, so including it from many
translation units is safe.

## 2. CMake: FetchContent or add_subdirectory

Pin to a release tag (or a commit hash) so the build is reproducible.

```cmake
include(FetchContent)
FetchContent_Declare(strictnum
    GIT_REPOSITORY https://github.com/Bombay-Boyz/strictnum.git
    GIT_TAG        v1.0.2)
FetchContent_MakeAvailable(strictnum)

target_link_libraries(my_app PRIVATE strictnum::strictnum)
```

or, with the sources in your tree:

```cmake
add_subdirectory(third_party/strictnum)
target_link_libraries(my_app PRIVATE strictnum::strictnum)
```

Behaviour when embedded: strictnum's own tests (`STRICTNUM_BUILD_TESTS`) and
install rules (`STRICTNUM_INSTALL`) default to **OFF**, so it does not add
tests or install files to your project. Set them to `ON` explicitly if you want
them. The target name and include behaviour are identical to the installed
package; `tests/cmake_consumer` builds the *same* C and C++ sources in all three
modes to prove it. If your own project installs or exports a target that links
`strictnum::strictnum` publicly, set `STRICTNUM_INSTALL=ON` so CMake can
resolve the dependency in your export set.

Requires CMake 3.15 or newer; this minimum is verified in CI with CMake 3.15.7.

## 3. CMake: installed package

```sh
cmake -S . -B build -DCMAKE_INSTALL_PREFIX="$HOME/.local"
cmake --build build
cmake --install build
```

```cmake
find_package(strictnum 1 CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE strictnum::strictnum)
```

Set `CMAKE_PREFIX_PATH` to the prefix if CMake does not already search it.

### Installed layout

```text
<prefix>/include/strictnum/strictnum.h
<prefix>/share/cmake/strictnum/strictnumConfig.cmake
<prefix>/share/cmake/strictnum/strictnumConfigVersion.cmake
<prefix>/share/cmake/strictnum/strictnumTargets.cmake
<prefix>/share/pkgconfig/strictnum.pc
```

The CMake package is architecture independent, so it lives under `share/`, not
`lib*/`: on Debian/Ubuntu multiarch systems `lib*` is architecture specific, and
a `-m32` consumer would not find a package installed under
`lib/x86_64-linux-gnu`. (`tests/test_install.sh` checks this with a real
`-m32` consumer.)

### Relocation and staging

The installed tree contains **no absolute path**. You can move or copy the
prefix, install through `DESTDIR` and package the staged tree, or override the
prefix at install time (`cmake --install build --prefix ...`); both the CMake
package and `strictnum.pc` keep working. `strictnum.pc` derives its prefix from
its own location (`${pcfiledir}`) and does not quote paths, because
pkg-config/pkgconf escape spaces in expanded values. This is verified by the
install matrix (space in the prefix, move, DESTDIR, `--prefix` override,
non-default include directory, `-m32` consumer) and was verified with
pkgconf. Reading the `${pcfiledir}` variable is a documented feature of both
pkgconf and pkg-config 0.29 and newer, but only pkgconf is exercised by CI.

## 4. pkg-config

```sh
cc $(pkg-config --cflags strictnum) -c main.c
```

`--cflags` yields one `-I<prefix>/include/strictnum` flag, so write
`#include "strictnum.h"`. If you add `-I<prefix>/include` by hand instead,
write `#include <strictnum/strictnum.h>`. There is no library to link.

## 5. Meson and Bazel

Meson: put the repository under `subprojects/strictnum` (or use a wrap) and
write

```meson
strictnum_dep = dependency('strictnum', fallback: ['strictnum', 'strictnum_dep'])
```

then `#include <strictnum.h>`. `meson install` also installs the header and a
pkg-config file. This path is exercised by `tests/test_meson.sh`.

Bazel: `BUILD.bazel` defines `//:strictnum`, a header-only `cc_library`. It is
provided as a convenience and is not exercised by this repository's CI.

## 6. Which include spelling to use

Prefer `#include <strictnum/strictnum.h>` with the *prefix* include directory
on the search path: it names the library, so it cannot collide with another
`strictnum.h`. `#include "strictnum.h"` also works (through the CMake target,
pkg-config or Meson, which add the directory holding the header) and is the
form the examples use. Pick one per project. If a vendored copy and an
installed copy are both visible, a different version in the same translation
unit is reported as a macro redefinition; the same version is silently
identical.

## 7. CMake options

The header's configuration macros are available as options on the `strictnum`
target (`STRICTNUM_NO_64`, `STRICTNUM_NO_STDINT`, `STRICTNUM_USE_LONG_LONG`,
`STRICTNUM_NO_NODISCARD`). Setting one before `add_subdirectory` or
`FetchContent_MakeAvailable` makes every consumer of `strictnum::strictnum`
compile with the definition:

```cmake
set(STRICTNUM_NO_64 ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(strictnum)
```

`STRICTNUM_BUILD_EXAMPLES` (default ON for a top-level build, OFF when
embedded) builds and tests the examples, and `STRICTNUM_BUILD_FFI` (default
OFF) builds the library described next.

## 8. Language bindings (FFI)

`strictnum.h` has internal linkage, so its functions cannot be reached from a
shared library or through `ctypes`, `cffi`, `bindgen`, `cgo` and similar tools.
For those, build the optional library in [`ffi/`](../ffi): configure with
`-DSTRICTNUM_BUILD_FFI=ON` (or compile `ffi/strictnum_ffi.c` yourself). It
exports `sn_ffi_parse_<T>` and `sn_ffi_parse_<T>_z` for every fixed-width type,
returning the `sn_status` value as an `int`, plus `sn_ffi_version` and
`sn_ffi_status_string`. It does not change the header or its stability rules,
and C and C++ programs should keep including the header directly.

## 9. Package managers

| Manager | Status |
|---|---|
| Conan 2 | Recipe in [`packaging/conan`](../packaging/conan), built and consumed by CI against every commit. **Not yet published to ConanCenter.** (Full status, with owners: [`project/ecosystem.md`](project/ecosystem.md).) |
| vcpkg | Overlay port in [`packaging/vcpkg`](../packaging/vcpkg), installed and consumed by CI against every commit. **Not yet in the vcpkg registry.** |

Both recipes are tested in-tree. Publishing to the registries is a separate,
manual step performed after a tagged release; the procedure is in
[`packaging/README.md`](../packaging/README.md). Until then, use options 1 to 4.

## Why the header-only model is the default

The header-only model duplicates each used entry point once per translation
unit that uses it. Measured with GCC 13 on x86-64
(`tests/measure_code_size.sh`), one translation unit calling `sn_parse_u32_z`
costs about 461 bytes at `-Os` and 518 bytes at `-O2`, including a 256-byte
digit table; a ten-translation-unit program therefore carries about 4.6 KB
(`-Os`) to 5.2 KB (`-O2`) in total. That is still too small to justify making a
compiled library the default. The one audience a header cannot serve,
foreign-language bindings, has the optional `ffi/` library (section 8).
If you measure a real program where header-only code size matters, open an
issue with the numbers.
