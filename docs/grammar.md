# Normative grammar and error semantics

This is the specification that `strictnum.h` implements and that
[`tests/vectors/`](../tests/vectors/README.md) checks through an independent
reference implementation. If the header and this document disagree, that is a
bug in one of them.

## Inputs

An input is a pointer `s` and a byte count `n` (explicit-length functions) or a
NUL-terminated string (`_z` functions, where `n` is the number of bytes before
the first NUL). Bytes are examined as unsigned values. The `base` is an
`unsigned` integer.

## Grammar

```text
number     = [ "-" ] digits            ; "-" permitted only for signed types
digits     = digit { digit }
digit      = "0".."9" | "a".."z" | "A".."Z"   ; ASCII only, value < base
```

- Digit values: `0`-`9` are 0-9; `a`-`z` and `A`-`Z` are 10-35. No other byte is
  a digit in any base, including bytes with the high bit set, whitespace,
  `+`, `_`, `,`, `.`, and a NUL byte inside an explicit-length input.
- A digit is valid only if its value is **less than `base`**.
- Leading zeros are digits. `"007"` is 7 in base 10; there is no octal or
  hexadecimal prefix handling (`"0x1f"` is a syntax error in base 16, and in
  base 36 it is the digits `0`, `x`, `1`, `f`).
- `"-0"` is accepted for signed types and is zero. Unsigned types reject any
  `-`, including `-0`.
- The whole input must match. No trailing or leading characters are ignored.

## Result

The function returns exactly one status and writes `*out` **only** when the
status is `SN_OK` (transactional output).

| Status | Meaning |
|---|---|
| `SN_OK` | The input matched the grammar and the value fits the type. |
| `SN_ERR_EMPTY` | The input has zero length (including a `NULL` pointer with length 0). |
| `SN_ERR_SYNTAX` | The input is non-empty but does not match the grammar (this includes a lone `-`). |
| `SN_ERR_RANGE` | The input matched the grammar but the value is outside the type's range. |
| `SN_ERR_ARG` | Invalid arguments: `out` is `NULL`; `base` outside 2..36; or `s` is `NULL` while the length is non-zero (and `NULL` passed to a `_z` function). The extended functions add: `lo > hi`, an unknown flag bit, and (scans) `consumed == NULL`. |

## Precedence

Conditions are evaluated in this order; the first that applies wins.

1. **Arguments** (`SN_ERR_ARG`): a bad `base` is reported even for empty input.
2. **Empty** (`SN_ERR_EMPTY`).
3. **Syntax** (`SN_ERR_SYNTAX`): any malformed byte anywhere in the input wins
   over a range error, including a range error already determined by an
   earlier prefix. `"99999999999999999999x"` is a syntax error, not a range
   error, for every type.
4. **Range** (`SN_ERR_RANGE`).

## Ranges

Each type accepts exactly its full two's-complement or unsigned range:
`i8` -128..127, `i16`, `i32`, `i64` likewise, and `u8`..`u64` 0..2^N-1. The most
negative value (for example `-2147483648` for `i32`) is accepted.

## Bounded parsing (`_range`)

`sn_parse_T_range(s, n, lo, hi, &out)` (and the `_base`, `_z` forms) parse
exactly as the plain function and then require `lo <= value <= hi`. Precedence:
`SN_ERR_ARG` first (this includes `lo > hi`), then the plain parse's statuses
(so a syntax error always wins), then `SN_ERR_RANGE` for a value that fits the
type but lies outside `[lo, hi]`. `*out` is written only on `SN_OK`.

## Platform types

`sn_parse_size`, `sn_parse_uint`, `sn_parse_ulong`, `sn_parse_int` and
`sn_parse_long` follow the same grammar and precedence; the range is that of
the native type. With `STRICTNUM_NO_64` it is additionally clamped to the
32-bit accumulator.

## Extended grammar (`_ex`)

With `flags` the grammar becomes:

```text
number     = [ ws ] [ sign ] digits [ ws ]
sign       = "-"                       ; signed types only
           | "+"                       ; only with SN_F_ALLOW_PLUS
ws         = one or more of SP HT LF VT FF CR   ; only with SN_F_TRIM_SPACE
digits     = digit { digit }           ; with SN_F_NO_LEADING_ZERO: "0" or a
                                       ; digit string that does not start with "0"
```

Whitespace is never accepted between the sign and the digits or inside the
digits, and a NUL byte is never whitespace. All-whitespace input is
`SN_ERR_EMPTY` with `SN_F_TRIM_SPACE` and `SN_ERR_SYNTAX` without it. With no
flags the grammar is the one above and the result is identical to the plain
parser's. Any flag bit outside the three defined ones is `SN_ERR_ARG`.

On `SN_ERR_SYNTAX`, `*err_pos` (if not `NULL`) is the zero-based offset of the
first byte that cannot be part of the grammar at that point: the first byte
that is not a digit, the byte after a sign that is not a digit, the first digit
of a rejected leading-zero run, or the first byte after the digits that is
neither allowed trailing whitespace nor the end. If the input ends where a
digit was required (a lone `-`), the offset is the input length.

## Prefix scans (`sn_scan_*`)

```text
prefix     = [ "-" ] digits            ; "-" permitted only for signed types
```

The function matches the longest `prefix` at the start of the input and
ignores everything after it. `SN_ERR_EMPTY` for length 0; `SN_ERR_SYNTAX` if no
digit starts the number (after an optional `-`); `SN_ERR_RANGE` if the digit
run does not fit the type. `*consumed` is the length of the match, including
the sign.

## Complexity and state

O(n) time and O(1) auxiliary space, no allocation, no global state, no use of
`errno`, `<ctype.h>` or locale.
