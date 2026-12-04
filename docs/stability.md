# Stability, versioning and API policy

strictnum follows [Semantic Versioning](https://semver.org/) for its
**source-level** interface. This page defines what that interface is, what may
change in which kind of release, and how changes are controlled.

## What is public

Everything listed in [`api-inventory.txt`](api-inventory.txt), which is
generated from the preprocessed header by `tests/api_inventory.sh`:

- the functions `sn_parse_*` and `sn_status_string`;
- the types `sn_i8 ... sn_u64` and `enum sn_status` with its **numeric values**
  (`SN_OK` = 0, `SN_ERR_EMPTY` = 1, `SN_ERR_SYNTAX` = 2, `SN_ERR_RANGE` = 3,
  `SN_ERR_ARG` = 4);
- the macros `STRICTNUM_VERSION_*`, `SN_HAS_STDINT*`, `SN_HAVE_64`, and the
  user-defined configuration macros `STRICTNUM_NO_STDINT`,
  `STRICTNUM_USE_LONG_LONG`, `STRICTNUM_NO_64`;
- the parsing behaviour specified in [`grammar.md`](grammar.md), checked by
  [`tests/vectors`](../tests/vectors/README.md);
- the installed interface: the header at
  `<prefix>/include/strictnum/strictnum.h`, the CMake package `strictnum`
  with target `strictnum::strictnum` (version compatibility
  `SameMajorVersion`), and the pkg-config module `strictnum`.

Everything named `strictnum_detail_*` or `SN_DETAIL_*` is internal and may
change in any release.

## ABI

There is no ABI: every function is `static` (usually `static inline`) and is
compiled into the including translation unit. The only cross-translation-unit
surface is the *value* of `enum sn_status` and the fixed-width integer
typedefs, both of which are public and stable as described below.

## Change rules

| Change | Allowed in |
|---|---|
| Bug fix that makes the implementation match `grammar.md` | patch |
| Documentation, test, CI, packaging-recipe changes | patch |
| New function or type with a new name; new opt-in configuration macro | minor |
| Behaviour change to an existing accepted/rejected input or status | **major** |
| New `enum sn_status` value (breaks exhaustive `switch` code) | **major** |
| Removing or renaming a public name; changing a signature | **major** |
| Changing the installed header path, CMake target/package name, or pkg-config module name | **major** |
| Moving an installed *auxiliary* file (for example the CMake config directory) when `find_package` / pkg-config keep working | minor, with a migration note |

Deprecation: a public name is marked deprecated in documentation and the
changelog for at least one minor release before removal in the next major.

## How it is enforced

1. `sh tests/api_inventory.sh --check` fails CI if the public surface differs
   from `docs/api-inventory.txt`. A pull request that changes the inventory
   must update it in the same commit (`--update`), which makes the change
   visible in review.
2. `tests/vectors` fails CI if parsing behaviour changes; the oracle in
   `gen_vectors.py` and `grammar.md` must change with it.
3. The pull request template requires stating the version impact.
4. `CHANGELOG.md` has a **Migration** note for every change that alters
   behaviour or installed layout, and `tests/check_release_metadata.sh` refuses
   to release without a changelog section for the version being released.

## Supported versions

Fixes are provided for the latest minor release of the latest major version.
See [`../SECURITY.md`](../SECURITY.md) for reporting vulnerabilities.
