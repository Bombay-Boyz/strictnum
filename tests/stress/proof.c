/* SPDX-License-Identifier: MIT */
/* CBMC harness: for EVERY byte string up to LEN bytes, the checked entry points
 * agree with a reference model, and (via CBMC's checks) never read out of
 * bounds or overflow. Bounded: it says nothing about longer inputs. */
#include "strictnum.h"
#include <assert.h>

#ifndef LEN
#define LEN 6
#endif
unsigned nondet_uint(void);
char nondet_char(void);

static int dg(unsigned char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'z') return c - 'a' + 10;
    if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
    return 99;
}

/* z != 0: NUL-terminated. */
static sn_status ref(const char *s, unsigned n, int z, unsigned base, int sgn,
                     unsigned long long umax, long long *val)
{
    unsigned i = 0;
    unsigned long long acc = 0;
    int neg = 0, over = 0;
    if (z) { for (n = 0; s[n] != 0; ++n) {} }
    if (n == 0) return SN_ERR_EMPTY;
    if (sgn && s[0] == '-') { neg = 1; i = 1; }
    if (i == n) return SN_ERR_SYNTAX;
    for (; i < n; ++i) {
        int d = dg((unsigned char)s[i]);
        if (d >= (int)base) return SN_ERR_SYNTAX;
        if (!over) { acc = acc * base + (unsigned)d; if (acc > umax + (unsigned)neg) over = 1; }
    }
    if (over) return SN_ERR_RANGE;
    *val = neg ? -(long long)acc : (long long)acc;
    return SN_OK;
}

#define PROVE(TN, T, SGN, UMAX) do {                                       \
    T o = 1; long long want = 0;                                          \
    sn_status st = sn_parse_##TN##_base(buf, n, BASE, &o);                \
    sn_status w = ref(buf, n, 0, BASE, SGN, UMAX, &want);                 \
    assert(st == w); assert(st == SN_OK ? (long long)o == want : o == 1);  \
    o = 1;                                                                \
    st = sn_parse_##TN##_base_z(zbuf, BASE, &o);                          \
    w = ref(zbuf, 0, 1, BASE, SGN, UMAX, &want);                          \
    assert(st == w); assert(st == SN_OK ? (long long)o == want : o == 1);  \
} while (0)

int main(void)
{
    char buf[LEN], zbuf[LEN + 1];
    unsigned n = nondet_uint(), i;
    __CPROVER_assume(n <= LEN);
    for (i = 0; i < LEN; ++i) { buf[i] = nondet_char(); zbuf[i] = nondet_char(); }
    zbuf[LEN] = 0;
    PROVE(i8, sn_i8, 1, 127u);
    PROVE(u8, sn_u8, 0, 255u);
    PROVE(i16, sn_i16, 1, 32767u);
    PROVE(u16, sn_u16, 0, 65535u);
    return 0;
}
