# API reference

Complete reference for everything public in `strictnum.h`. The strict core is
the 32 functions in "Parsing functions"; everything after it is additive. The public surface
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
| `SN_ERR_RANGE` | 3 | Valid syntax, but the value is outside the type's range (or outside the caller's `[lo, hi]` bound for the `_range` functions). |
| `SN_ERR_ARG` | 4 | Invalid arguments: `out == NULL`; `base` outside 2..36; `s == NULL` with a non-zero length; `NULL` passed to a `_z` function; `lo > hi` for a `_range` function; an unknown flag bit for an `_ex` function; or `consumed == NULL` for a scan. |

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

## Bounded parsing (`_range`)

Parse and require the value to lie in an inclusive range. This is the usual
shape of real input (a port is 1 to 65535, a percentage 0 to 100), so the
library can check it for you and report it as one status.

| Entry point | Signature | Input form | Base |
|---|---|---|---|
| `sn_parse_T_range` | `sn_status sn_parse_T_range(const char *s, size_t n, sn_T lo, sn_T hi, sn_T *out)` | explicit length | 10 |
| `sn_parse_T_base_range` | `sn_status sn_parse_T_base_range(const char *s, size_t n, unsigned base, sn_T lo, sn_T hi, sn_T *out)` | explicit length | 2..36 |
| `sn_parse_T_range_z` | `sn_status sn_parse_T_range_z(const char *s, sn_T lo, sn_T hi, sn_T *out)` | NUL-terminated | 10 |
| `sn_parse_T_base_range_z` | `sn_status sn_parse_T_base_range_z(const char *s, unsigned base, sn_T lo, sn_T hi, sn_T *out)` | NUL-terminated | 2..36 |

`SN_ERR_ARG` is returned if `lo > hi` or `out == NULL`. Otherwise the input is
parsed exactly as by the plain function (so a syntax error always wins), and a
value outside `[lo, hi]`, even one that fits the type, is `SN_ERR_RANGE`.
`*out` is written only on `SN_OK`. The parameters are named `lo` and `hi`
because `min` and `max` are macros in `<windows.h>`.

The complete list of 32 functions:

| Type | Decimal, length | Base, length | Decimal, NUL-terminated | Base, NUL-terminated |
|---|---|---|---|---|
| `sn_i8` | `sn_parse_i8_range` | `sn_parse_i8_base_range` | `sn_parse_i8_range_z` | `sn_parse_i8_base_range_z` |
| `sn_i16` | `sn_parse_i16_range` | `sn_parse_i16_base_range` | `sn_parse_i16_range_z` | `sn_parse_i16_base_range_z` |
| `sn_i32` | `sn_parse_i32_range` | `sn_parse_i32_base_range` | `sn_parse_i32_range_z` | `sn_parse_i32_base_range_z` |
| `sn_i64` | `sn_parse_i64_range` | `sn_parse_i64_base_range` | `sn_parse_i64_range_z` | `sn_parse_i64_base_range_z` |
| `sn_u8` | `sn_parse_u8_range` | `sn_parse_u8_base_range` | `sn_parse_u8_range_z` | `sn_parse_u8_base_range_z` |
| `sn_u16` | `sn_parse_u16_range` | `sn_parse_u16_base_range` | `sn_parse_u16_range_z` | `sn_parse_u16_base_range_z` |
| `sn_u32` | `sn_parse_u32_range` | `sn_parse_u32_base_range` | `sn_parse_u32_range_z` | `sn_parse_u32_base_range_z` |
| `sn_u64` | `sn_parse_u64_range` | `sn_parse_u64_base_range` | `sn_parse_u64_range_z` | `sn_parse_u64_base_range_z` |

```c
#include "strictnum.h"

static int read_port(const char *text, sn_u16 *port)
{
    /* fails for a non-number, for 0, and for anything above 65535 */
    return sn_parse_u16_range_z(text, 1u, 65535u, port) == SN_OK ? 0 : -1;
}
```

## Platform types

For values that are naturally `size_t`, `int`, `long` and friends, so callers
do not map them onto a fixed-width type by hand. Each name has the same four
forms as the fixed-width parsers (`_base`, `_z`, `_base_z`).

| Native type | Decimal, length | Base, length | Decimal, NUL-terminated | Base, NUL-terminated |
|---|---|---|---|---|
| `size_t` | `sn_parse_size` | `sn_parse_size_base` | `sn_parse_size_z` | `sn_parse_size_base_z` |
| `unsigned int` | `sn_parse_uint` | `sn_parse_uint_base` | `sn_parse_uint_z` | `sn_parse_uint_base_z` |
| `unsigned long` | `sn_parse_ulong` | `sn_parse_ulong_base` | `sn_parse_ulong_z` | `sn_parse_ulong_base_z` |
| `int` | `sn_parse_int` | `sn_parse_int_base` | `sn_parse_int_z` | `sn_parse_int_base_z` |
| `long` | `sn_parse_long` | `sn_parse_long_base` | `sn_parse_long_z` | `sn_parse_long_base_z` |

The accepted range is exactly the native type's range on the platform, so the
same source accepts different maxima on different platforms, as the type does.
Signed types accept their full range including the minimum. With
`STRICTNUM_NO_64` the internal accumulator is 32 bits, so a native type wider
than 32 bits accepts at most the 32-bit range.

## Flags and error position (`_ex`)

For callers that want to relax or tighten the strict grammar *explicitly*, and
want to know where it failed.

| Entry point | Signature |
|---|---|
| `sn_parse_i8_ex` | `sn_status sn_parse_i8_ex(const char *s, size_t n, unsigned base, unsigned flags, sn_i8 *out, size_t *err_pos)` |
| `sn_parse_i8_ex_z` | `sn_status sn_parse_i8_ex_z(const char *s, unsigned base, unsigned flags, sn_i8 *out, size_t *err_pos)` |
| `sn_parse_i16_ex` | `sn_status sn_parse_i16_ex(const char *s, size_t n, unsigned base, unsigned flags, sn_i16 *out, size_t *err_pos)` |
| `sn_parse_i16_ex_z` | `sn_status sn_parse_i16_ex_z(const char *s, unsigned base, unsigned flags, sn_i16 *out, size_t *err_pos)` |
| `sn_parse_i32_ex` | `sn_status sn_parse_i32_ex(const char *s, size_t n, unsigned base, unsigned flags, sn_i32 *out, size_t *err_pos)` |
| `sn_parse_i32_ex_z` | `sn_status sn_parse_i32_ex_z(const char *s, unsigned base, unsigned flags, sn_i32 *out, size_t *err_pos)` |
| `sn_parse_i64_ex` | `sn_status sn_parse_i64_ex(const char *s, size_t n, unsigned base, unsigned flags, sn_i64 *out, size_t *err_pos)` |
| `sn_parse_i64_ex_z` | `sn_status sn_parse_i64_ex_z(const char *s, unsigned base, unsigned flags, sn_i64 *out, size_t *err_pos)` |
| `sn_parse_u8_ex` | `sn_status sn_parse_u8_ex(const char *s, size_t n, unsigned base, unsigned flags, sn_u8 *out, size_t *err_pos)` |
| `sn_parse_u8_ex_z` | `sn_status sn_parse_u8_ex_z(const char *s, unsigned base, unsigned flags, sn_u8 *out, size_t *err_pos)` |
| `sn_parse_u16_ex` | `sn_status sn_parse_u16_ex(const char *s, size_t n, unsigned base, unsigned flags, sn_u16 *out, size_t *err_pos)` |
| `sn_parse_u16_ex_z` | `sn_status sn_parse_u16_ex_z(const char *s, unsigned base, unsigned flags, sn_u16 *out, size_t *err_pos)` |
| `sn_parse_u32_ex` | `sn_status sn_parse_u32_ex(const char *s, size_t n, unsigned base, unsigned flags, sn_u32 *out, size_t *err_pos)` |
| `sn_parse_u32_ex_z` | `sn_status sn_parse_u32_ex_z(const char *s, unsigned base, unsigned flags, sn_u32 *out, size_t *err_pos)` |
| `sn_parse_u64_ex` | `sn_status sn_parse_u64_ex(const char *s, size_t n, unsigned base, unsigned flags, sn_u64 *out, size_t *err_pos)` |
| `sn_parse_u64_ex_z` | `sn_status sn_parse_u64_ex_z(const char *s, unsigned base, unsigned flags, sn_u64 *out, size_t *err_pos)` |

| Flag | Effect |
|---|---|
| `SN_F_ALLOW_PLUS` | Accept one leading `+` (signed and unsigned types). `+-5` and `++5` remain syntax errors. |
| `SN_F_TRIM_SPACE` | Ignore ASCII whitespace (space, `\t`, `\n`, `\v`, `\f`, `\r`) before and after the number. Whitespace after a sign or inside the digits is still a syntax error. All-whitespace input is `SN_ERR_EMPTY`. A NUL byte is not whitespace. |
| `SN_F_NO_LEADING_ZERO` | Reject a digit string of two or more digits that starts with `0` (`007`, `-007`); `0` and `-0` are accepted. |

With `flags == 0` the functions accept exactly what the plain parsers accept.
A flag bit not listed above returns `SN_ERR_ARG`.

`err_pos` may be `NULL`. It is written **only** for `SN_ERR_SYNTAX`, and
receives the zero-based offset of the first byte that could not be accepted,
or the input length when the input ended where a digit was required (for
example `"-"` gives 1). `*out` is written only on `SN_OK`.

## Prefix scans (`sn_scan_*`)

Parse a number at the *start* of a buffer and report how many bytes it used,
for tokenisers and protocol parsers. The accepted form is an optional `-`
(signed types only) followed by the longest run of valid digits; nothing after
the digits is examined, so `"123abc"` yields 123 and 3 consumed bytes. No
whitespace, `+` or prefix is skipped.

| Entry point | Signature |
|---|---|
| `sn_scan_i8` | `sn_status sn_scan_i8(const char *s, size_t n, sn_i8 *out, size_t *consumed)` |
| `sn_scan_i8_base` | `sn_status sn_scan_i8_base(const char *s, size_t n, unsigned base, sn_i8 *out, size_t *consumed)` |
| `sn_scan_i16` | `sn_status sn_scan_i16(const char *s, size_t n, sn_i16 *out, size_t *consumed)` |
| `sn_scan_i16_base` | `sn_status sn_scan_i16_base(const char *s, size_t n, unsigned base, sn_i16 *out, size_t *consumed)` |
| `sn_scan_i32` | `sn_status sn_scan_i32(const char *s, size_t n, sn_i32 *out, size_t *consumed)` |
| `sn_scan_i32_base` | `sn_status sn_scan_i32_base(const char *s, size_t n, unsigned base, sn_i32 *out, size_t *consumed)` |
| `sn_scan_i64` | `sn_status sn_scan_i64(const char *s, size_t n, sn_i64 *out, size_t *consumed)` |
| `sn_scan_i64_base` | `sn_status sn_scan_i64_base(const char *s, size_t n, unsigned base, sn_i64 *out, size_t *consumed)` |
| `sn_scan_u8` | `sn_status sn_scan_u8(const char *s, size_t n, sn_u8 *out, size_t *consumed)` |
| `sn_scan_u8_base` | `sn_status sn_scan_u8_base(const char *s, size_t n, unsigned base, sn_u8 *out, size_t *consumed)` |
| `sn_scan_u16` | `sn_status sn_scan_u16(const char *s, size_t n, sn_u16 *out, size_t *consumed)` |
| `sn_scan_u16_base` | `sn_status sn_scan_u16_base(const char *s, size_t n, unsigned base, sn_u16 *out, size_t *consumed)` |
| `sn_scan_u32` | `sn_status sn_scan_u32(const char *s, size_t n, sn_u32 *out, size_t *consumed)` |
| `sn_scan_u32_base` | `sn_status sn_scan_u32_base(const char *s, size_t n, unsigned base, sn_u32 *out, size_t *consumed)` |
| `sn_scan_u64` | `sn_status sn_scan_u64(const char *s, size_t n, sn_u64 *out, size_t *consumed)` |
| `sn_scan_u64_base` | `sn_status sn_scan_u64_base(const char *s, size_t n, unsigned base, sn_u64 *out, size_t *consumed)` |

`SN_ERR_EMPTY` for `n == 0`; `SN_ERR_SYNTAX` if the buffer does not start with
at least one digit (including a lone `-`); `SN_ERR_RANGE` if the digit run does
not fit the type (and nothing is consumed or written); `SN_ERR_ARG` for
invalid pointers, a base outside 2..36, or `consumed == NULL`. `*out` and
`*consumed` are written only on `SN_OK`. A NUL byte is not a digit, so it ends
the number.

## Must-use status (`SN_NODISCARD`)

Every parser is declared with `SN_NODISCARD`, which expands to `[[nodiscard]]`
(C++17, C23), `__attribute__((warn_unused_result))` (GCC, Clang) or
`_Check_return_` (MSVC), so a call whose status is ignored draws a compiler
warning. Ignoring the status is the usual way a rejected value turns into a
silently kept default. Define `STRICTNUM_NO_NODISCARD` before including the
header to switch it off.

## C++ overloads and C11 generic macros

In C++ (unless `STRICTNUM_NO_OVERLOADS` is defined) the overload set `sn_parse`
chooses the parser from the type of `out`: `sn_parse(s, n, &out)`,
`sn_parse(s, n, base, &out)`, `sn_parse_z(s, &out)` and
`sn_parse_z(s, base, &out)`, for the eight fixed-width types (the 64-bit ones
only if `SN_HAVE_64`). In C11 and later (unless `STRICTNUM_NO_GENERIC` is
defined) `SN_PARSE(s, n, &out)` and `SN_PARSE_Z(s, &out)` do the same with
`_Generic`. They add no behaviour: each forwards to the matching `sn_parse_T`
or `sn_parse_T_z`. Recent Clang versions report every use of a C11 feature under
`-Weverything` (`-Wpre-c11-compat`); if you build with that flag and want to use
these macros, disable that one warning, or define `STRICTNUM_NO_GENERIC` and call
the typed functions.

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
| `SN_HAVE_64` | Defined if the 64-bit API (`sn_i64`, `sn_u64` and their parsing functions) is available. Test with `#ifdef SN_HAVE_64`. |
| `SN_NODISCARD` | Must-use annotation placed on every parser (see above); empty when disabled or unsupported. |
| `SN_F_ALLOW_PLUS`, `SN_F_TRIM_SPACE`, `SN_F_NO_LEADING_ZERO` | Flag bits for the `_ex` functions. |
| `SN_PARSE`, `SN_PARSE_Z` | C11 type-generic parsing macros (not defined in C++ or before C11). |

### Configuration macros (define before including the header)

| Macro | Effect |
|---|---|
| `STRICTNUM_NO_STDINT` | Do not use `<stdint.h>`; derive the fixed-width types from `<limits.h>` (for C89 compilers). |
| `STRICTNUM_USE_LONG_LONG` | With `STRICTNUM_NO_STDINT`: use `long long` for the 64-bit types (a common C89 extension). |
| `STRICTNUM_NO_64` | Omit the 64-bit functions entirely. |
| `STRICTNUM_NO_NODISCARD` | Do not mark the parsers as must-use. |
| `STRICTNUM_NO_OVERLOADS` | C++: do not define the `sn_parse` overload set. |
| `STRICTNUM_NO_GENERIC` | C11: do not define `SN_PARSE` and `SN_PARSE_Z`. |
| `STRICTNUM_INLINE` | Keyword or attribute used after `static` on compilers the header does not recognise (for example `__inline`). |

Everything named `strictnum_detail_*` or `SN_DETAIL_*` is internal and may
change in any release.

### Names

The public names are the short prefixes `sn_` and `SN_` (plus
`STRICTNUM_`). The status enumerators are plain enumerators, not macros; if
other code has already defined `SN_OK` or one of the error enumerators (for example `SN_ERR_RANGE`) as a macro, the
header stops with an `#error` that says so instead of silently changing the
meaning of the enumerators. See [`stability.md`](stability.md).

### Two copies of the header

The version macros are defined before the include guard. If two different
versions of `strictnum.h` reach one translation unit (a vendored copy and an
installed one, say), the compiler reports a macro redefinition instead of
silently using whichever came first. Two copies of the same version are fine.

## Platform requirements

`CHAR_BIT` must be 8, and exact-width 8-, 16- and 32-bit integer types must
exist; otherwise the header fails to compile with an explanatory `#error`. See
[`portability.md`](portability.md) for what is tested.
