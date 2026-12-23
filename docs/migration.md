# Migrating from `atoi`, `strtol`, `sscanf`, `strtonum`, GLib and `std::from_chars`

Every program on this page marked **run** is compiled and executed by
`sh tests/check_docs.sh` (CI job `static-analysis` and `tests/run_all.sh`).
Each exits non-zero if one of its claims stops being true, so the behaviour
described here is checked, not just written down.

## Quick mapping

| You have | Typical problem | Use instead |
|---|---|---|
| `atoi(s)`, `atol(s)` | Cannot report failure; garbage reads as 0; trailing text ignored; overflow is undefined behaviour | `sn_parse_<type>_z(s, &v)` then your own range rule |
| `strtol(s, &end, 10)` | Needs three separate checks (end pointer, `errno`, target range) every time | `sn_parse_i32_z` (or the type you need) |
| `strtoul(s, &end, 10)` | Accepts `"-1"` and returns a huge value with no error | `sn_parse_u32_z` / `sn_parse_u64_z`: a `-` is a syntax error |
| `sscanf(s, "%d", &v)` | Partial matches; overflow is undefined behaviour | `sn_parse_i32_z` |
| `std::stoi` | Throws; accepts leading whitespace and trailing text | `sn_parse_i32_z` (no exceptions) |
| `std::from_chars` | Parses a prefix; you must check the end pointer yourself | `sn_parse_<type>`, or `sn_scan_<type>` for a prefix; see [When `from_chars` is the better tool](#when-stdfrom_chars-is-the-better-tool) |
| `strtonum(s, lo, hi, &errstr)` (OpenBSD, `libbsd`), NetBSD `strtoi`, GLib `g_ascii_string_to_*` | Already whole-input with bounds, but tied to a platform or a library, to `long long`/64-bit results, and to its own error reporting | `sn_parse_<type>_range_z(s, lo, hi, &v)`; see [section 6](#6-from-strtonum-netbsd-strtoi-and-glib) |

## 1. Replacing `atoi`

`atoi` returns 0 for `"abc"`, 80 for `"80abc"`, and cannot tell either apart
from a real `0` or `80`. The replacement also makes the *application* rule
(here: a port is 1..65535) an explicit, separate step.

```c run
#include <stdio.h>
#include <stdlib.h>
#include "strictnum.h"

/* Before: failure is invisible. */
static int port_before(const char *s)
{
    return atoi(s);
}

/* After: one status, and the application rule is explicit. */
static int port_after(const char *s, unsigned *out)
{
    sn_u16 port;

    if (sn_parse_u16_z(s, &port) != SN_OK)
        return -1;
    if (port == 0)          /* the type allows 0; a port does not */
        return -1;
    *out = (unsigned)port;
    return 0;
}

int main(void)
{
    unsigned port = 0;

    /* The atoi traps. */
    if (port_before("abc") != 0) return 1;      /* garbage reads as 0 */
    if (port_before("80abc") != 80) return 1;   /* trailing text ignored */

    /* The same inputs with strictnum. */
    if (port_after("abc", &port) == 0) return 1;
    if (port_after("80abc", &port) == 0) return 1;
    if (port_after("0", &port) == 0) return 1;      /* application rule */
    if (port_after("65536", &port) == 0) return 1;  /* out of range */
    if (port_after("65535", &port) != 0 || port != 65535u) return 1;

    printf("atoi accepted garbage; strictnum rejected it\n");
    return 0;
}
```

## 2. `strtol` done correctly

Correct `strtol` use needs the end pointer, `errno`, *and* a narrowing check
(`long` is 64 bits on LP64 systems and 32 bits on Windows). The first program
shows the traps; the second shows that a careful `strtol` wrapper and
`sn_parse_i32_z` agree on every input in a table, so migrating changes no
valid result and removes the chance of forgetting a check.

```c run
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include "strictnum.h"

int main(void)
{
    char *end;
    long v;
    unsigned long u;
    sn_u32 su32;
    sn_i32 si32;

    /* Trap 1: a partial conversion is not an error unless you look. */
    v = strtol("12abc", &end, 10);
    if (v != 12 || *end != 'a') return 1;
    if (sn_parse_i32_z("12abc", &si32) != SN_ERR_SYNTAX) return 1;

    /* Trap 2: empty input returns 0; only the end pointer reveals it. */
    v = strtol("", &end, 10);
    if (v != 0) return 1;
    if (sn_parse_i32_z("", &si32) != SN_ERR_EMPTY) return 1;

    /* Trap 3: overflow is reported only through errno, with a clamped value. */
    errno = 0;
    v = strtol("99999999999999999999", &end, 10);
    if (v != LONG_MAX || errno != ERANGE) return 1;
    if (sn_parse_i32_z("99999999999999999999", &si32) != SN_ERR_RANGE) return 1;

    /* Trap 4: strtoul accepts a minus sign and wraps, with no error. */
    u = strtoul("-1", &end, 10);
    if (u != ULONG_MAX || *end != '\0') return 1;
    if (sn_parse_u32_z("-1", &su32) != SN_ERR_SYNTAX) return 1;

    printf("all four strtol traps are closed by strictnum\n");
    return 0;
}
```

```c run
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include "strictnum.h"

/* strtol() used correctly for "whole string, base 10, 32-bit signed". */
static int parse_i32_strtol(const char *s, long *out)
{
    char *end;
    long v;

    if (s[0] == '\0') return 0;                       /* nothing to parse */
    if (s[0] == '+' || s[0] == ' ' || (s[0] >= '\t' && s[0] <= '\r'))
        return 0;   /* strtol accepts these; strictnum does not */
    errno = 0;
    v = strtol(s, &end, 10);
    if (end == s || *end != '\0') return 0;           /* no digits / trailing text */
    if (errno == ERANGE) return 0;                    /* does not fit long */
    if (v < -2147483647L - 1L || v > 2147483647L) return 0;   /* narrowing */
    *out = v;
    return 1;
}

static const char *const cases[] = {
    "0", "-0", "007", "2147483647", "-2147483648", "2147483648",
    "-2147483649", "99999999999999999999", "12abc", "abc", "", "-", "--1",
    "+5", " 5", "5 ", "0x10", "1_000"
};

int main(void)
{
    unsigned i;
    int bad = 0;

    for (i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        long a = 0;
        sn_i32 b = 0;
        int ok_a = parse_i32_strtol(cases[i], &a);
        int ok_b = sn_parse_i32_z(cases[i], &b) == SN_OK;

        if (ok_a != ok_b || (ok_a && a != (long)b)) {
            printf("MISMATCH on \"%s\"\n", cases[i]);
            bad = 1;
        }
    }
    if (!bad) printf("careful strtol and strictnum agree on %u inputs\n",
                     (unsigned)(sizeof cases / sizeof cases[0]));
    return bad;
}
```

### `strtol` with base 0

`strtol(s, &end, 0)` infers octal and hexadecimal from a prefix. strictnum never
infers a base. If you need `0x` support, make it explicit:

```c
#include "strictnum.h"

/* Accepts "0x1f", "0X1F" or plain decimal "31". */
static sn_status parse_u32_maybe_hex(const char *s, sn_u32 *out)
{
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
        return sn_parse_u32_base_z(s + 2, 16u, out);
    return sn_parse_u32_z(s, out);
}
```

Note that a leading zero is never octal: `"010"` is ten in base 10.

## 3. When `std::from_chars` is the better tool

`std::from_chars` (C++17) and strictnum have the same core syntax: no leading
whitespace, no `+`, no base prefix. The difference is that `from_chars` parses
a **prefix** and tells you where it stopped, and strictnum requires the
**whole** input to be a number.

- Choose **`from_chars`** when you parse a number out of the *middle* of a
  larger buffer (tokenizers, protocol parsers, formats with separators), when
  you also need floating-point parsing, and when your code is C++17 or newer.
- Choose **strictnum** when the input is one complete field, when you need the
  same behaviour from C, C89 or C++98 code, when you want exact-width types
  including 8-bit ones, and when you want one status that distinguishes empty
  input, bad syntax and out-of-range.

Used strictly (end pointer checked), the two agree on every input in the
table; the second part shows the tokenizing case where `from_chars` fits
naturally and the equivalent strictnum code, which splits first and then
parses each field with an explicit length.

```cpp17 run
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <system_error>
#include "strictnum.h"

// from_chars used strictly: the whole input must be consumed.
static bool parse_i32_from_chars(const char *s, std::int32_t &out)
{
    const char *last = s + std::strlen(s);
    std::int32_t v = 0;
    std::from_chars_result r = std::from_chars(s, last, v);
    if (r.ec != std::errc() || r.ptr != last)
        return false;
    out = v;
    return true;
}

int main()
{
    static const char *const cases[] = {
        "0", "-0", "007", "2147483647", "-2147483648", "2147483648",
        "-2147483649", "99999999999999999999", "12abc", "abc", "", "-", "--1",
        "+5", " 5", "5 ", "0x10", "1_000"
    };
    int bad = 0;

    for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        std::int32_t a = 0;
        sn_i32 b = 0;
        bool ok_a = parse_i32_from_chars(cases[i], a);
        bool ok_b = sn_parse_i32_z(cases[i], &b) == SN_OK;
        if (ok_a != ok_b || (ok_a && a != b)) {
            std::printf("MISMATCH on \"%s\"\n", cases[i]);
            bad = 1;
        }
    }

    // Where from_chars fits: walk fields of one buffer.
    {
        const char text[] = "10,20,30";
        const char *p = text;
        const char *const end = text + sizeof text - 1;
        int sum = 0;
        while (p < end) {
            std::int32_t v = 0;
            std::from_chars_result r = std::from_chars(p, end, v);
            if (r.ec != std::errc()) return 1;
            sum += v;
            p = r.ptr;
            if (p < end && *p == ',') ++p; else break;
        }
        if (sum != 60) return 1;

        // The strictnum equivalent: split on ',' then parse each field.
        int sum2 = 0;
        const char *field = text;
        for (const char *q = text; q <= end; ++q) {
            if (q == end || *q == ',') {
                sn_i32 v = 0;
                if (sn_parse_i32(field, static_cast<std::size_t>(q - field), &v) != SN_OK)
                    return 1;
                sum2 += v;
                field = q + 1;
            }
        }
        if (sum2 != 60) return 1;
    }
    return bad;
}
```

## 4. Mapping statuses to application errors

Keep strictnum statuses out of your public error surface. Map them once, at
the boundary, to the errors your application already has, and use
`sn_status_string` for logs.

```c run
#include <stdio.h>
#include <string.h>
#include "strictnum.h"

enum app_err {
    APP_OK = 0,
    APP_MISSING,        /* option present but empty */
    APP_NOT_A_NUMBER,   /* malformed */
    APP_TOO_BIG,        /* does not fit the field's type */
    APP_INTERNAL,       /* a bug in the caller: should never reach users */
    APP_POLICY          /* a valid number that breaks an application rule */
};

static enum app_err map_status(sn_status st)
{
    switch (st) {
    case SN_OK:         return APP_OK;
    case SN_ERR_EMPTY:  return APP_MISSING;
    case SN_ERR_SYNTAX: return APP_NOT_A_NUMBER;
    case SN_ERR_RANGE:  return APP_TOO_BIG;
    case SN_ERR_ARG:    return APP_INTERNAL;
    default:            return APP_INTERNAL;   /* future statuses */
    }
}

/* Parsing succeeds => the value is a valid u16. Whether it is a valid PORT is
 * the application's decision, made afterwards. */
static enum app_err parse_port(const char *s, unsigned *out)
{
    sn_u16 v;
    enum app_err e = map_status(sn_parse_u16_z(s, &v));

    if (e != APP_OK) return e;
    if (v == 0) return APP_POLICY;
    *out = v;
    return APP_OK;
}

int main(void)
{
    unsigned p = 0;

    if (parse_port("8080", &p) != APP_OK || p != 8080u) return 1;
    if (parse_port("", &p) != APP_MISSING) return 1;
    if (parse_port("80x", &p) != APP_NOT_A_NUMBER) return 1;
    if (parse_port("70000", &p) != APP_TOO_BIG) return 1;
    if (parse_port("0", &p) != APP_POLICY) return 1;

    /* A message for the log, never a hard-coded string per status. */
    if (strcmp(sn_status_string(SN_ERR_RANGE), "number out of range") != 0) return 1;
    printf("statuses mapped to application errors\n");
    return 0;
}
```

## 5. Validate after parsing

A successful parse proves only that the text is a valid integer of the chosen
type. It does **not** make the value safe to use as an allocation size, an
array index, a loop bound, a port, a timeout or a file offset. Apply the
domain rule next, with the narrowest type that can hold the rule:

```c run
#include <stdio.h>
#include <stdlib.h>
#include "strictnum.h"

#define MAX_BUFFER 1048576UL   /* the application's own limit */

/* Parse, then enforce the domain rule, then (and only then) allocate. */
static void *alloc_from_text(const char *s)
{
    sn_u32 n;

    if (sn_parse_u32_z(s, &n) != SN_OK) return NULL;  /* not a number */
    if (n == 0 || n > MAX_BUFFER) return NULL;        /* domain rule */
    return malloc((size_t)n);
}

static int index_from_text(const char *s, unsigned count, unsigned *out)
{
    sn_u32 i;

    if (sn_parse_u32_z(s, &i) != SN_OK) return -1;
    if (i >= count) return -1;                        /* bounds, not just range */
    *out = (unsigned)i;
    return 0;
}

int main(void)
{
    void *p;
    unsigned idx = 0;

    p = alloc_from_text("4096");
    if (p == NULL) return 1;
    free(p);
    if (alloc_from_text("4294967295") != NULL) return 1;  /* valid u32, absurd size */
    if (alloc_from_text("0") != NULL) return 1;
    if (alloc_from_text("12abc") != NULL) return 1;

    if (index_from_text("2", 3, &idx) != 0 || idx != 2u) return 1;
    if (index_from_text("3", 3, &idx) == 0) return 1;     /* valid u32, past the end */
    printf("domain rules applied after parsing\n");
    return 0;
}
```

When the domain rule is a plain interval, put it in the call instead: the
bounded parsers report a value outside `[lo, hi]` as `SN_ERR_RANGE`, so there
is no second check to forget (see section 6). Rules that are not an interval
(a multiple of 8, a member of a set, a bound that depends on other data) still
belong after the parse, as above.

## 6. From `strtonum`, NetBSD `strtoi` and GLib

These functions already combine whole-input parsing with caller-supplied
bounds, which is exactly what `sn_parse_<type>_range_z` does. The differences
are mostly about reach: `strtonum` (OpenBSD, available on Linux through
`libbsd`) is base 10 and returns `long long`; NetBSD's `strtoi` and `strtou`
are BSD-only; GLib's `g_ascii_string_to_signed` and
`g_ascii_string_to_unsigned` take a base, a minimum and a maximum but need
GLib and a `GError`. strictnum gives the same shape with exact-width output
types, any base from 2 to 36, five statuses instead of a message, and no
dependency. Check the documentation of the function you are replacing for how
it treats leading whitespace and a leading sign; strictnum accepts neither
unless you pass the `_ex` flags (`SN_F_TRIM_SPACE`, `SN_F_ALLOW_PLUS`).

```c run
#include <stdio.h>
#include "strictnum.h"

int main(void)
{
    sn_u16 port = 0;
    sn_i32 temp = 0;

    /* strtonum("8080", 1, 65535, &errstr) */
    if (sn_parse_u16_range_z("8080", 1u, 65535u, &port) != SN_OK || port != 8080u) return 1;
    if (sn_parse_u16_range_z("0", 1u, 65535u, &port) != SN_ERR_RANGE) return 1;
    if (sn_parse_u16_range_z("65536", 1u, 65535u, &port) != SN_ERR_RANGE) return 1;
    if (sn_parse_u16_range_z("80x", 1u, 65535u, &port) != SN_ERR_SYNTAX) return 1;

    /* a signed interval, base 16 (g_ascii_string_to_signed(s, 16, -128, 127, ...)) */
    if (sn_parse_i32_base_range_z("-80", 16u, -128, 127, &temp) != SN_OK || temp != -128) return 1;
    if (sn_parse_i32_base_range_z("80", 16u, -128, 127, &temp) != SN_ERR_RANGE) return 1;
    printf("bounded parsing behaves as documented\n");
    return 0;
}
```

See [`security.md`](security.md) for the caller responsibilities and
[`API.md`](API.md) for every function.
