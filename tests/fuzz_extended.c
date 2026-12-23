/* SPDX-License-Identifier: MIT */
/* libFuzzer harness for the additive API of strictnum.h: _range, platform
 * types, _ex (flags and error position) and sn_scan_*.
 *
 * Build with:
 *   clang -std=c99 -O1 -g -fsanitize=fuzzer,address,undefined \
 *     tests/fuzz_extended.c -o fuzz_extended
 *
 * The strict core is checked by fuzz_strictnum.c against strtoll/strtoull; this
 * harness checks the extended entry points AGAINST THE CORE and against
 * invariants that need no oracle:
 *   - _ex with no flags returns exactly what the core returns;
 *   - an error position never exceeds the input length;
 *   - a scan consumes at most the input, and parsing exactly the consumed
 *     bytes gives the same value;
 *   - a bound equal to the parsed value accepts it, a bound that excludes it
 *     returns SN_ERR_RANGE and leaves the output alone;
 *   - nothing is read past the given length (the input is copied into an
 *     allocation of exactly that size, so AddressSanitizer reports an over-read).
 * Input layout: [type][base][flags] followed by the text.
 */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../strictnum.h"

#ifndef SN_HAVE_64
#  error "fuzz_extended.c needs the 64-bit API"
#endif

#define FUZZ_MAX_INPUT 256u

static void fail(void) { abort(); }

#define CHECK_ONE(TN, T)                                                              \
static void check_##TN(const char *s, size_t n, unsigned base, unsigned flags)       \
{                                                                                    \
    T core = 0, ext = 0, sc = 0, pre = 0, rv = 0, guard = (T)7;                      \
    size_t pos = 0, used = 0;                                                        \
    sn_status c = sn_parse_##TN##_base(s, n, base, &core);                           \
    sn_status e0 = sn_parse_##TN##_ex(s, n, base, 0u, &ext, &pos);                   \
    sn_status e1 = sn_parse_##TN##_ex(s, n, base, flags & 7u, &rv, &pos);            \
    sn_status sc_st = sn_scan_##TN##_base(s, n, base, &sc, &used);                   \
    if (base < 2u || base > 36u) return;                                             \
    if (c != e0) fail();                                                             \
    if (c == SN_OK && core != ext) fail();                                           \
    if (e1 == SN_ERR_SYNTAX && pos > n) fail();                                      \
    if (sc_st == SN_OK) {                                                            \
        if (used == 0u || used > n) fail();                                          \
        if (sn_parse_##TN##_base(s, used, base, &pre) != SN_OK || pre != sc) fail(); \
    }                                                                                \
    if (c == SN_OK) {                                                                \
        T out = guard;                                                               \
        if (sn_parse_##TN##_base_range(s, n, base, core, core, &out) != SN_OK || out != core) fail(); \
        if (core > 0) {                                                              \
            out = guard;                                                             \
            if (sn_parse_##TN##_base_range(s, n, base, (T)0, (T)(core - 1), &out) != SN_ERR_RANGE || out != guard) fail(); \
        }                                                                            \
    }                                                                                \
}

CHECK_ONE(i8, sn_i8)
CHECK_ONE(i16, sn_i16)
CHECK_ONE(i32, sn_i32)
CHECK_ONE(i64, sn_i64)
CHECK_ONE(u8, sn_u8)
CHECK_ONE(u16, sn_u16)
CHECK_ONE(u32, sn_u32)
CHECK_ONE(u64, sn_u64)

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    unsigned type, base, flags;
    size_t n;
    char *exact;
    size_t sz = 0, nat_sz;
    unsigned long ul = 0;
    long sl = 0;

    if (size < 3u || size > FUZZ_MAX_INPUT)
        return 0;
    type = data[0] % 8u;
    base = 2u + (unsigned)data[1] % 35u;
    flags = data[2];
    n = size - 3u;

    /* Exactly-sized copy: any read past n is an out-of-bounds access. */
    exact = (char *)malloc(n == 0u ? 1u : n);
    if (exact == NULL)
        return 0;
    if (n != 0u)
        memcpy(exact, data + 3, n);

    switch (type) {
    case 0: check_i8(exact, n, base, flags); break;
    case 1: check_i16(exact, n, base, flags); break;
    case 2: check_i32(exact, n, base, flags); break;
    case 3: check_i64(exact, n, base, flags); break;
    case 4: check_u8(exact, n, base, flags); break;
    case 5: check_u16(exact, n, base, flags); break;
    case 6: check_u32(exact, n, base, flags); break;
    default: check_u64(exact, n, base, flags); break;
    }
    /* Platform types agree with the fixed-width parser of the same width. */
    nat_sz = sizeof(size_t);
    if (sn_parse_size_base(exact, n, base, &sz) == SN_OK) {
        sn_u64 w = 0;
        if (nat_sz == 8u && (sn_parse_u64_base(exact, n, base, &w) != SN_OK || (sn_u64)sz != w)) fail();
    }
    if (sn_parse_ulong_base(exact, n, base, &ul) == SN_OK && sizeof(unsigned long) == 8u) {
        sn_u64 w = 0;
        if (sn_parse_u64_base(exact, n, base, &w) != SN_OK || (sn_u64)ul != w) fail();
    }
    if (sn_parse_long_base(exact, n, base, &sl) == SN_OK && sizeof(long) == 8u) {
        sn_i64 w = 0;
        if (sn_parse_i64_base(exact, n, base, &w) != SN_OK || (sn_i64)sl != w) fail();
    }
    free(exact);
    return 0;
}
