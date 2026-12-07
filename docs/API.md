# API reference

Complete reference for everything public in `strictnum.h`. The public surface
is defined by [`api-inventory.txt`](api-inventory.txt), which is generated from
the preprocessed header; `sh tests/check_api_docs.sh` fails CI if any public
symbol is missing from this page, or if this page names a symbol that does not
exist. Behaviour is specified by [`grammar.md`](grammar.md); versioning by
[`stability.md`](stability.md).

```c
#include "strictnum.h"
```

## Types

| Type | Meaning | Always available |
|---|---|---|
| `sn_i8`, `sn_i16`, `sn_i32` | Exact-width signed integers | yes |
| `sn_u8`, `sn_u16`, `sn_u32` | Exact-width unsigned integers | yes |
| `sn_i64`, `sn_u64` | Exact-width 64-bit integers | only if `SN_HAVE_64` is defined |

These are typedefs of the platform's exact-width types (`int32_t` and so on, or
types derived from `<limits.h>` with `STRICTNUM_NO_STDINT`). Each accepts its
full range; for example `sn_i32` accepts `-2147483648`.

## `sn_status`

Every parser returns one `sn_status`. The numeric values are stable
([`stability.md`](stability.md)).

| Enumerator | Value | Returned when |
|---|---|---|
| `SN_OK` | 0 | The whole input is a number and fits the type. `*out` was written. |
| `SN_ERR_EMPTY` | 1 | The input has length zero (including `NULL` with length 0). |
| `SN_ERR_SYNTAX` | 2 | The input is non-empty but is not `[-]digits` (see grammar), including a lone `-`. |
| `SN_ERR_RANGE` | 3 | Valid syntax, but the value is outside the type's range. |
| `SN_ERR_ARG` | 4 | Invalid arguments: `out == NULL`; `base` outside 2..36; `s == NULL` with a non-zero length; or `NULL` passed to a `_z` function. |

If several conditions apply the first in this order wins: argument, empty,
syntax, range. A syntax error anywhere in the input beats a range error, so
`"99999999999999999999x"` is `SN_ERR_SYNTAX` for every type.

### `const char *sn_status_string(sn_status st)`

Returns a static, never-`NULL`, human-readable description of `st`
(`"ok"`, `"empty input"`, `"not a valid number"`, `"number out of range"`,
`"invalid argument"`). Any value that is not an `sn_status` enumerator yields
`"unknown status"`. The string must not be modified or freed.

## Parsing functions

Every type has the same four entry points. Replace `T` with the type suffix
(`i8`, `i16`, `i32`, `i64`, `u8`, `u16`, `u32`, `u64`):

| Entry point | Signature | Input form | Base |
|---|---|---|---|
| `sn_parse_T` | `sn_status sn_parse_T(const char *s, size_t n, sn_T *out)` | explicit length | 10 |
| `sn_parse_T_base` | `sn_status sn_parse_T_base(const char *s, size_t n, unsigned base, sn_T *out)` | explicit length | 2..36 |
| `sn_parse_T_z` | `sn_status sn_parse_T_z(const char *s, sn_T *out)` | NUL-terminated | 10 |
| `sn_parse_T_base_z` | `sn_status sn_parse_T_base_z(const char *s, unsigned base, sn_T *out)` | NUL-terminated | 2..36 |

The complete list of 32 functions:

| Type | Decimal, length | Base, length | Decimal, NUL-terminated | Base, NUL-terminated |
|---|---|---|---|---|
| `sn_i8` | `sn_parse_i8` | `sn_parse_i8_base` | `sn_parse_i8_z` | `sn_parse_i8_base_z` |
| `sn_i16` | `sn_parse_i16` | `sn_parse_i16_base` | `sn_parse_i16_z` | `sn_parse_i16_base_z` |
| `sn_i32` | `sn_parse_i32` | `sn_parse_i32_base` | `sn_parse_i32_z` | `sn_parse_i32_base_z` |
| `sn_i64` | `sn_parse_i64` | `sn_parse_i64_base` | `sn_parse_i64_z` | `sn_parse_i64_base_z` |
| `sn_u8` | `sn_parse_u8` | `sn_parse_u8_base` | `sn_parse_u8_z` | `sn_parse_u8_base_z` |
| `sn_u16` | `sn_parse_u16` | `sn_parse_u16_base` | `sn_parse_u16_z` | `sn_parse_u16_base_z` |
| `sn_u32` | `sn_parse_u32` | `sn_parse_u32_base` | `sn_parse_u32_z` | `sn_parse_u32_base_z` |
| `sn_u64` | `sn_parse_u64` | `sn_parse_u64_base` | `sn_parse_u64_z` | `sn_parse_u64_base_z` |

### Parameters

- **`s`**: the text. For the explicit-length forms it must reference `n`
  readable bytes (it may be `NULL` only when `n` is 0). For `_z` forms it must
  be a valid NUL-terminated string and must not be `NULL`. Embedded NUL bytes
  in an explicit-length input are a syntax error, never a terminator.
- **`n`**: the number of bytes to examine.
- **`base`**: 2 to 36 inclusive; any other value returns `SN_ERR_ARG`, even for
  empty input. Digits are `0`-`9` then letters, case-insensitive; a digit whose
  value is not below `base` is a syntax error. No prefix (`0x`, `0b`, `0`) is
  recognised or inferred.
- **`out`**: where to store the result; must not be `NULL`.

### Return value and output guarantee

Returns one `sn_status`. **`*out` is written only when the result is
`SN_OK`.** On every other status the object is left exactly as it was
(transactional output). Unsigned types reject any `-` (including `-0`);
signed types accept one optional leading `-` followed by at least one digit.

### Preconditions the library cannot check

The library cannot validate arbitrary memory. Passing a dangling pointer, a
pointer to fewer than `n` bytes, or an unterminated string to a `_z` function
is undefined behaviour in the caller. A `NULL` check does not make a pointer
valid. See [`security.md`](security.md).

### Complexity, state and threads

Linear in the number of bytes examined, constant extra space, no allocation, no
global state, no `errno`, no locale dependence. All functions are reentrant;
concurrent calls on independent data are safe.

### Example

```c
#include "strictnum.h"

static int example(void)
{
    sn_u16 port;
    sn_i32 offset;

    if (sn_parse_u16_z("8080", &port) != SN_OK)       /* decimal, NUL-terminated */
        return -1;
    if (sn_parse_i32_base("-ff", 3, 16u, &offset) != SN_OK) /* hex, explicit length */
        return -1;
    return (port == 8080u && offset == -255) ? 0 : -1;
}
```

## Macros

### Version

| Macro | Meaning |
|---|---|
| `STRICTNUM_VERSION_MAJOR` | Major version (integer constant). |
| `STRICTNUM_VERSION_MINOR` | Minor version. |
| `STRICTNUM_VERSION_PATCH` | Patch version. |

### Feature macros (defined by the header)

| Macro | Meaning |
|---|---|
| `SN_HAS_STDINT` | `1` if `<stdint.h>` is used, otherwise `0`. |
| `SN_HAS_STDINT_32` | `1` if exact 8-, 16- and 32-bit `<stdint.h>` types are used. |
| `SN_HAS_STDINT_64` | `1` if `<stdint.h>` provides exact 64-bit types; independent of `STRICTNUM_NO_64`. |
| `SN_HAVE_64` | Defined if the 64-bit API (`sn_i64`, `sn_u64` and their eight parsing functions) is available. Test with `#ifdef SN_HAVE_64`. |

### Configuration macros (define before including the header)

| Macro | Effect |
|---|---|
| `STRICTNUM_NO_STDINT` | Do not use `<stdint.h>`; derive the fixed-width types from `<limits.h>` (for C89 compilers). |
| `STRICTNUM_USE_LONG_LONG` | With `STRICTNUM_NO_STDINT`: use `long long` for the 64-bit types (a common C89 extension). |
| `STRICTNUM_NO_64` | Omit the 64-bit functions entirely. |

Everything named `strictnum_detail_*` or `SN_DETAIL_*` is internal and may
change in any release.

## Platform requirements

`CHAR_BIT` must be 8, and exact-width 8-, 16- and 32-bit integer types must
exist; otherwise the header fails to compile with an explanatory `#error`. See
[`portability.md`](portability.md) for what is tested.
