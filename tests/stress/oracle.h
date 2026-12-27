/* SPDX-License-Identifier: MIT */
/* Independent reference model of the documented grammar. It deliberately does
 * NOT use the library's cutoff/cutlim arithmetic: range is decided by comparing
 * digit STRINGS (length first, then digit by digit) against the limit written
 * in the same base. Common subset of C89..C23 and C++98..C++23. */
#ifndef SN_STRESS_ORACLE_H
#define SN_STRESS_ORACLE_H

#include <string.h>

#ifdef SN_HAVE_64
typedef sn_u64 wide;
#else
typedef sn_u32 wide;
#endif

typedef struct {
    sn_status st;
    wide mag;
    int neg;
    size_t used;   /* valid when st == SN_OK */
    size_t errpos; /* valid when st == SN_ERR_SYNTAX */
} model;

static int m_digit(char c)
{
    static const char lo[] = "0123456789abcdefghijklmnopqrstuvwxyz";
    static const char up[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    const char *p;
    if (c == '\0') return 99;
    p = strchr(lo, c);
    if (p != NULL) return (int)(p - lo);
    p = strchr(up, c);
    if (p != NULL) return (int)(p - up);
    return 99;
}

static int m_space(char c)
{
    return c != '\0' && strchr(" \t\n\v\f\r", c) != NULL;
}

/* Writes v in `base` (digit values, most significant first); returns length. */
static int m_digits_of(wide v, unsigned base, int *d)
{
    int tmp[80], n = 0, i;
    do { tmp[n++] = (int)(v % base); v = (wide)(v / base); } while (v != 0);
    for (i = 0; i < n; ++i) d[i] = tmp[n - 1 - i];
    return n;
}

/* is the digit run s[0..len) (in `base`) strictly greater than lim? */
static int m_exceeds(const char *s, size_t len, unsigned base, wide lim)
{
    int ld[80], ln, i;
    while (len > 1 && *s == '0') { ++s; --len; }
    ln = m_digits_of(lim, base, ld);
    if (len != (size_t)ln) return len > (size_t)ln;
    for (i = 0; i < ln; ++i) {
        int d = m_digit(s[i]);
        if (d != ld[i]) return d > ld[i];
    }
    return 0;
}

/* umax: the type's largest value (unsigned types) or largest positive value
 * (signed types). prefix != 0 models sn_scan_*. */
static model m_parse(const char *s, size_t n, unsigned base, unsigned flags,
                     int is_signed, wide umax, int prefix)
{
    model r;
    size_t i = 0, ds, e, k, j;
    wide lim;
    r.st = SN_OK; r.mag = 0; r.neg = 0; r.used = 0; r.errpos = 0;
    if (n == 0) { r.st = SN_ERR_EMPTY; return r; }
    if (flags & SN_F_TRIM_SPACE) {
        while (i < n && m_space(s[i])) ++i;
        if (i == n) { r.st = SN_ERR_EMPTY; return r; }
    }
    if (is_signed && s[i] == '-') { r.neg = 1; ++i; }
    else if ((flags & SN_F_ALLOW_PLUS) && s[i] == '+') ++i;
    ds = e = i;
    while (e < n && m_digit(s[e]) < (int)base) ++e;
    if (e == ds) { r.st = SN_ERR_SYNTAX; r.errpos = ds; return r; }
    if ((flags & SN_F_NO_LEADING_ZERO) && e - ds > 1 && s[ds] == '0') {
        r.st = SN_ERR_SYNTAX; r.errpos = ds; return r;
    }
    if (!prefix) {
        k = e;
        if (flags & SN_F_TRIM_SPACE) while (k < n && m_space(s[k])) ++k;
        if (k != n) { r.st = SN_ERR_SYNTAX; r.errpos = k; return r; }
    }
    lim = r.neg ? (wide)(umax + 1u) : umax;
    if (m_exceeds(s + ds, e - ds, base, lim)) { r.st = SN_ERR_RANGE; return r; }
    for (j = ds; j < e; ++j) r.mag = (wide)(r.mag * base + (unsigned)m_digit(s[j]));
    r.used = e;
    return r;
}

#endif
