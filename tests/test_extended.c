/* SPDX-License-Identifier: MIT */
/* Tests for the additive API: bounded parsing (_range), platform types
 * (size/uint/ulong/int/long), flags and error positions (_ex), prefix scans
 * (sn_scan_*), and the C++ overloads / C11 generic macros.
 *
 * Written in the common subset of C89 and C++98, like test_portable.c, so the
 * same file runs in every language mode:
 *   cc  -std=c89 -pedantic-errors -DSTRICTNUM_NO_STDINT -DSTRICTNUM_NO_64 ...
 *   cc  -std=c11 ...        c++ -std=c++98 -x c++ ...
 *
 * Oracles: the strict core is verified by the other suites, so the extended
 * entry points are compared with it (flags == 0 must accept exactly what the
 * core accepts); error positions and prefix lengths are checked against a
 * separate, deliberately naive string scanner; flag behaviour is checked
 * against hand-written tables.
 */
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../strictnum.h"
#include "support.h"

/* ---- deterministic PRNG (32-bit safe) ---------------------------------- */
static unsigned long g_rng = 2463534242UL;
static unsigned long rnd(void)
{
    g_rng ^= (g_rng << 13) & 0xFFFFFFFFUL;
    g_rng ^= (g_rng >> 17);
    g_rng ^= (g_rng << 5) & 0xFFFFFFFFUL;
    return g_rng & 0xFFFFFFFFUL;
}

static int ref_valid_digit(char c, unsigned base)
{
    static const char lo[] = "0123456789abcdefghijklmnopqrstuvwxyz";
    static const char up[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    unsigned i;
    for (i = 0; i < base; ++i)
        if (c == lo[i] || c == up[i])
            return 1;
    return 0;
}

/* Naive offset of the first offending byte of "[-]digits" (the grammar with
 * flags == 0). *is_syntax is 0 for empty or valid input. */
static size_t ref_err_pos(const char *s, size_t n, unsigned base, int is_signed, int *is_syntax)
{
    size_t i = 0;
    *is_syntax = 0;
    if (n == 0)
        return 0;
    if (is_signed && s[0] == '-')
        i = 1;
    if (i == n) {
        *is_syntax = 1;
        return n;
    }
    for (; i < n; ++i) {
        if (!ref_valid_digit(s[i], base)) {
            *is_syntax = 1;
            return i;
        }
    }
    return 0;
}

/* Length of the longest "[-]digits" prefix; 0 if there is none. */
static size_t ref_prefix_len(const char *s, size_t n, unsigned base, int is_signed)
{
    size_t i = 0, ds;
    if (is_signed && n > 0 && s[0] == '-')
        i = 1;
    ds = i;
    while (i < n && ref_valid_digit(s[i], base))
        ++i;
    return i == ds ? 0u : i;
}

static void random_text(char *buf, size_t *len)
{
    static const char alpha[] = "0123456789abcdefABCDEF-+ x\t";
    static const char digits[] = "0123456789";
    size_t i, n = (size_t)(rnd() % 26UL);
    unsigned long kind = rnd() % 4UL;
    for (i = 0; i < n; ++i) {
        if (kind < 2UL)
            buf[i] = digits[rnd() % 10UL];
        else
            buf[i] = alpha[rnd() % (unsigned long)(sizeof alpha - 1u)];
    }
    if (n > 0 && kind == 0UL && rnd() % 3UL == 0UL)
        buf[0] = '-';
    if (n > 3 && rnd() % 5UL == 0UL)
        buf[rnd() % (unsigned long)n] = (char)(rnd() % 3UL == 0UL ? 'x' : ' ');
    buf[n] = '\0';
    *len = n;
}

static unsigned random_base(void)
{
    unsigned long r = rnd() % 8UL;
    if (r < 3UL) return 10u;
    if (r < 5UL) return 16u;
    return 2u + (unsigned)(rnd() % 35UL);
}

/* ---- per-type differential tests (flags == 0, prefix, range) ---------- */
#define DIFF_TEST(TN, T, IS_SIGNED)                                              \
static void diff_##TN(void)                                                      \
{                                                                                \
    long it;                                                                     \
    for (it = 0; it < 60000L; ++it) {                                            \
        char buf[40];                                                            \
        size_t n, pos = 12345u, cons = 99u, rpos;                                \
        unsigned base = random_base();                                           \
        T core = 0, ext = 0, sc = 0;                                             \
        sn_status s_core, s_ext, s_scan;                                         \
        int syn;                                                                 \
        random_text(buf, &n);                                                    \
        s_core = sn_parse_##TN##_base(buf, n, base, &core);                      \
        s_ext = sn_parse_##TN##_ex(buf, n, base, 0u, &ext, &pos);                \
        CHECK(s_core == s_ext);                                                  \
        if (s_core == SN_OK) CHECK(core == ext);                                 \
        rpos = ref_err_pos(buf, n, base, IS_SIGNED, &syn);                       \
        if (s_ext == SN_ERR_SYNTAX) CHECK(syn && pos == rpos);                   \
        else CHECK(pos == 12345u);                                               \
        s_ext = sn_parse_##TN##_ex_z(buf, base, 0u, &ext, NULL);                 \
        CHECK(s_ext == sn_parse_##TN##_base_z(buf, base, &core));                \
        /* prefix scan: status class follows the naive prefix, value follows */  \
        s_scan = sn_scan_##TN##_base(buf, n, base, &sc, &cons);                  \
        {                                                                        \
            size_t pl = ref_prefix_len(buf, n, base, IS_SIGNED);                 \
            if (n == 0) CHECK(s_scan == SN_ERR_EMPTY);                           \
            else if (pl == 0u) CHECK(s_scan == SN_ERR_SYNTAX);                   \
            else {                                                               \
                T pv = 0;                                                        \
                sn_status s_pref = sn_parse_##TN##_base(buf, pl, base, &pv);     \
                CHECK(s_scan == s_pref);                                         \
                if (s_scan == SN_OK) CHECK(sc == pv && cons == pl);              \
                else CHECK(cons == 99u);                                         \
            }                                                                    \
        }                                                                        \
        /* Bytes after the given length must never matter: change the byte right   \
         * after a prefix of the input and the result must not change. */         \
        {                                                                        \
            size_t k = (size_t)(rnd() % (unsigned long)(n + 1u));                \
            unsigned fl = (unsigned)(rnd() % 8UL);                               \
            char keep = buf[k];                                                  \
            T a = 0, b = 0, c = 0;                                               \
            size_t pa = 11u, pb = 11u, pc = 11u, ua = 1u, ub = 1u, uc = 1u;      \
            sn_status ra, rb, rc, s1, s2, s3;                                    \
            ra = sn_parse_##TN##_ex(buf, k, base, fl, &a, &pa);                  \
            s1 = sn_scan_##TN##_base(buf, k, base, &a, &ua);                     \
            buf[k] = '7';                                                        \
            rb = sn_parse_##TN##_ex(buf, k, base, fl, &b, &pb);                  \
            s2 = sn_scan_##TN##_base(buf, k, base, &b, &ub);                     \
            buf[k] = ' ';                                                        \
            rc = sn_parse_##TN##_ex(buf, k, base, fl, &c, &pc);                  \
            s3 = sn_scan_##TN##_base(buf, k, base, &c, &uc);                     \
            buf[k] = keep;                                                       \
            CHECK(ra == rb && rb == rc && s1 == s2 && s2 == s3);                \
            if (ra == SN_ERR_SYNTAX) CHECK(pa == pb && pb == pc);                \
            if (s1 == SN_OK) CHECK(ua == ub && ub == uc && a == b && b == c);    \
        }                                                                        \
        /* bounded parse: type range first, then [lo, hi] */                     \
        if (s_core == SN_OK) {                                                   \
            T v2 = 0;                                                            \
            CHECK(sn_parse_##TN##_base_range(buf, n, base, core, core, &v2) == SN_OK && v2 == core); \
            if (core > 0) {                                                      \
                T v3 = 0;                                                        \
                CHECK(sn_parse_##TN##_base_range(buf, n, base, (T)0, (T)(core - 1), &v3) == SN_ERR_RANGE && v3 == 0); \
            } else if (core != 0) {                                              \
                T v4 = 0;                                                        \
                CHECK(sn_parse_##TN##_base_range(buf, n, base, (T)(core + 1), (T)0, &v4) == SN_ERR_RANGE && v4 == 0); \
            }                                                                    \
        }                                                                        \
    }                                                                            \
}

DIFF_TEST(i8, sn_i8, 1)
DIFF_TEST(i16, sn_i16, 1)
DIFF_TEST(i32, sn_i32, 1)
DIFF_TEST(u8, sn_u8, 0)
DIFF_TEST(u16, sn_u16, 0)
DIFF_TEST(u32, sn_u32, 0)
#ifdef SN_HAVE_64
DIFF_TEST(i64, sn_i64, 1)
DIFF_TEST(u64, sn_u64, 0)
#endif

/* ---- every entry point, every type: argument, empty, syntax, range -------- */
#define ARG_TEST(TN, T)                                                              \
static void args_##TN(void)                                                          \
{                                                                                    \
    T v = 5, lo = 1, hi = 0;                                                         \
    size_t used = 7u, pos = 7u;                                                      \
    static const char big[] = "99999999999999999999";                                \
    /* plain */                                                                      \
    CHECK(sn_parse_##TN("1", 1u, NULL) == SN_ERR_ARG);                               \
    CHECK(sn_parse_##TN##_base("1", 1u, 1u, &v) == SN_ERR_ARG);                      \
    CHECK(sn_parse_##TN##_base("1", 1u, 37u, &v) == SN_ERR_ARG);                     \
    CHECK(sn_parse_##TN##_base(NULL, 1u, 10u, &v) == SN_ERR_ARG);                    \
    CHECK(sn_parse_##TN##_base(NULL, 0u, 10u, &v) == SN_ERR_EMPTY);                  \
    CHECK(sn_parse_##TN##_z(NULL, &v) == SN_ERR_ARG);                                \
    CHECK(sn_parse_##TN##_z("1", NULL) == SN_ERR_ARG);                               \
    CHECK(sn_parse_##TN##_base_z("1", 1u, &v) == SN_ERR_ARG);                        \
    CHECK(sn_parse_##TN##_base_z("1", 37u, &v) == SN_ERR_ARG);                       \
    CHECK(sn_parse_##TN##_z("", &v) == SN_ERR_EMPTY);                                \
    CHECK(sn_parse_##TN##_z("x", &v) == SN_ERR_SYNTAX);                              \
    CHECK(sn_parse_##TN##_z(big, &v) == SN_ERR_RANGE && v == 5);                     \
    /* bounded */                                                                    \
    CHECK(sn_parse_##TN##_range("1", 1u, 0, 9, NULL) == SN_ERR_ARG);                 \
    CHECK(sn_parse_##TN##_range("1", 1u, lo, hi, &v) == SN_ERR_ARG);                 \
    CHECK(sn_parse_##TN##_base_range("1", 1u, 1u, 0, 9, &v) == SN_ERR_ARG);          \
    CHECK(sn_parse_##TN##_range("", 0u, 0, 9, &v) == SN_ERR_EMPTY);                  \
    CHECK(sn_parse_##TN##_range("x", 1u, 0, 9, &v) == SN_ERR_SYNTAX);                \
    CHECK(sn_parse_##TN##_range(big, 20u, 0, 9, &v) == SN_ERR_RANGE && v == 5);      \
    CHECK(sn_parse_##TN##_range("7", 1u, 0, 9, &v) == SN_OK && v == 7);              \
    CHECK(sn_parse_##TN##_range("10", 2u, 0, 9, &v) == SN_ERR_RANGE && v == 7);      \
    CHECK(sn_parse_##TN##_range_z("7", 0, 9, NULL) == SN_ERR_ARG);                   \
    CHECK(sn_parse_##TN##_range_z("7", lo, hi, &v) == SN_ERR_ARG);                   \
    CHECK(sn_parse_##TN##_range_z(NULL, 0, 9, &v) == SN_ERR_ARG);                    \
    CHECK(sn_parse_##TN##_base_range_z("7", 99u, 0, 9, &v) == SN_ERR_ARG);           \
    CHECK(sn_parse_##TN##_range_z("", 0, 9, &v) == SN_ERR_EMPTY);                    \
    CHECK(sn_parse_##TN##_range_z("x", 0, 9, &v) == SN_ERR_SYNTAX);                  \
    CHECK(sn_parse_##TN##_range_z(big, 0, 9, &v) == SN_ERR_RANGE);                   \
    CHECK(sn_parse_##TN##_range_z("9", 0, 9, &v) == SN_OK && v == 9);                \
    CHECK(sn_parse_##TN##_range_z("10", 0, 9, &v) == SN_ERR_RANGE && v == 9);        \
    /* flags and positions */                                                        \
    v = 5;                                                                           \
    CHECK(sn_parse_##TN##_ex("1", 1u, 10u, 0u, NULL, &pos) == SN_ERR_ARG);           \
    CHECK(sn_parse_##TN##_ex("1", 1u, 1u, 0u, &v, &pos) == SN_ERR_ARG);              \
    CHECK(sn_parse_##TN##_ex(NULL, 2u, 10u, 0u, &v, &pos) == SN_ERR_ARG);            \
    CHECK(sn_parse_##TN##_ex("1", 1u, 10u, 0x80u, &v, &pos) == SN_ERR_ARG);          \
    CHECK(sn_parse_##TN##_ex("", 0u, 10u, 0u, &v, &pos) == SN_ERR_EMPTY);            \
    CHECK(sn_parse_##TN##_ex("x", 1u, 10u, 0u, &v, &pos) == SN_ERR_SYNTAX && pos == 0u); \
    CHECK(sn_parse_##TN##_ex(big, 20u, 10u, 0u, &v, &pos) == SN_ERR_RANGE && v == 5); \
    CHECK(sn_parse_##TN##_ex(" 6", 2u, 10u, SN_F_TRIM_SPACE, &v, NULL) == SN_OK && v == 6); \
    CHECK(sn_parse_##TN##_ex_z(NULL, 10u, 0u, &v, &pos) == SN_ERR_ARG);              \
    CHECK(sn_parse_##TN##_ex_z("1x", 10u, 0u, &v, &pos) == SN_ERR_SYNTAX && pos == 1u); \
    CHECK(sn_parse_##TN##_ex_z("+7", 10u, SN_F_ALLOW_PLUS, &v, &pos) == SN_OK && v == 7); \
    /* prefix scans */                                                               \
    CHECK(sn_scan_##TN("1", 1u, NULL, &used) == SN_ERR_ARG);                         \
    CHECK(sn_scan_##TN("1", 1u, &v, NULL) == SN_ERR_ARG);                            \
    CHECK(sn_scan_##TN##_base("1", 1u, 1u, &v, &used) == SN_ERR_ARG);                \
    CHECK(sn_scan_##TN(NULL, 1u, &v, &used) == SN_ERR_ARG);                          \
    CHECK(sn_scan_##TN("", 0u, &v, &used) == SN_ERR_EMPTY);                          \
    CHECK(sn_scan_##TN("x", 1u, &v, &used) == SN_ERR_SYNTAX && used == 7u);          \
    CHECK(sn_scan_##TN(big, 20u, &v, &used) == SN_ERR_RANGE && used == 7u);          \
    CHECK(sn_scan_##TN("8,", 2u, &v, &used) == SN_OK && v == 8 && used == 1u);       \
}

ARG_TEST(i8, sn_i8)
ARG_TEST(i16, sn_i16)
ARG_TEST(i32, sn_i32)
ARG_TEST(u8, sn_u8)
ARG_TEST(u16, sn_u16)
ARG_TEST(u32, sn_u32)
#ifdef SN_HAVE_64
ARG_TEST(i64, sn_i64)
ARG_TEST(u64, sn_u64)
#endif

/* Argument handling of the platform-type parsers. */
#define NATIVE_ARG_TEST(TN, T)                                                       \
static void nargs_##TN(void)                                                         \
{                                                                                    \
    T v = 5;                                                                         \
    CHECK(sn_parse_##TN("1", 1u, NULL) == SN_ERR_ARG);                               \
    CHECK(sn_parse_##TN##_base("1", 1u, 1u, &v) == SN_ERR_ARG);                      \
    CHECK(sn_parse_##TN##_base(NULL, 1u, 10u, &v) == SN_ERR_ARG);                    \
    CHECK(sn_parse_##TN("", 0u, &v) == SN_ERR_EMPTY);                                \
    CHECK(sn_parse_##TN("x", 1u, &v) == SN_ERR_SYNTAX);                              \
    CHECK(sn_parse_##TN##_z(NULL, &v) == SN_ERR_ARG);                                \
    CHECK(sn_parse_##TN##_z("1", NULL) == SN_ERR_ARG);                               \
    CHECK(sn_parse_##TN##_base_z("1", 37u, &v) == SN_ERR_ARG);                       \
    CHECK(sn_parse_##TN##_z("", &v) == SN_ERR_EMPTY);                                \
    CHECK(sn_parse_##TN##_z("x", &v) == SN_ERR_SYNTAX);                              \
    CHECK(sn_parse_##TN##_z("99999999999999999999", &v) == SN_ERR_RANGE && v == 5);  \
    CHECK(sn_parse_##TN##_z("9", &v) == SN_OK && v == 9);                            \
    CHECK(sn_parse_##TN##_base_z("a", 16u, &v) == SN_OK && v == 10);                 \
    CHECK(sn_parse_##TN("12", 2u, &v) == SN_OK && v == 12);                          \
}

NATIVE_ARG_TEST(size, size_t)
NATIVE_ARG_TEST(uint, unsigned int)
NATIVE_ARG_TEST(ulong, unsigned long)
NATIVE_ARG_TEST(int, int)
NATIVE_ARG_TEST(long, long)

/* ---- bounded parsing: tables ------------------------------------------- */
static void test_range(void)
{
    sn_u16 u = 7;
    sn_i32 i = 7;
    sn_u8 b = 7;

    CHECK(sn_parse_u16_range("0", 1u, 1u, 65535u, &u) == SN_ERR_RANGE && u == 7u);
    CHECK(sn_parse_u16_range("1", 1u, 1u, 65535u, &u) == SN_OK && u == 1u);
    CHECK(sn_parse_u16_range("65535", 5u, 1u, 65535u, &u) == SN_OK && u == 65535u);
    u = 7u;
    CHECK(sn_parse_u16_range("65536", 5u, 1u, 65535u, &u) == SN_ERR_RANGE && u == 7u);
    CHECK(sn_parse_u16_range("80", 2u, 1u, 1023u, &u) == SN_OK && u == 80u);
    CHECK(sn_parse_u16_range("1024", 4u, 1u, 1023u, &u) == SN_ERR_RANGE && u == 80u);
    CHECK(sn_parse_u16_range("x", 1u, 1u, 1023u, &u) == SN_ERR_SYNTAX);
    CHECK(sn_parse_u16_range("", 0u, 1u, 1023u, &u) == SN_ERR_EMPTY);
    CHECK(sn_parse_u16_range(NULL, 0u, 1u, 1023u, &u) == SN_ERR_EMPTY);
    CHECK(sn_parse_u16_range(NULL, 3u, 1u, 1023u, &u) == SN_ERR_ARG);
    CHECK(sn_parse_u16_range("5", 1u, 9u, 3u, &u) == SN_ERR_ARG);          /* lo > hi */
    CHECK(sn_parse_u16_range("5", 1u, 1u, 9u, NULL) == SN_ERR_ARG);
    CHECK(sn_parse_u16_range("5", 1u, 5u, 5u, &u) == SN_OK && u == 5u);     /* lo == hi */
    /* syntax wins over range, as everywhere else */
    CHECK(sn_parse_u8_range("999x", 4u, 1u, 9u, &b) == SN_ERR_SYNTAX);

    CHECK(sn_parse_i32_range("-6", 2u, -5, 5, &i) == SN_ERR_RANGE && i == 7);
    CHECK(sn_parse_i32_range("-5", 2u, -5, 5, &i) == SN_OK && i == -5);
    CHECK(sn_parse_i32_range("5", 1u, -5, 5, &i) == SN_OK && i == 5);
    CHECK(sn_parse_i32_range("6", 1u, -5, 5, &i) == SN_ERR_RANGE && i == 5);
    CHECK(sn_parse_i32_range("-0", 2u, 0, 0, &i) == SN_OK && i == 0);

    CHECK(sn_parse_u8_base_range("ff", 2u, 16u, 16u, 255u, &b) == SN_OK && b == 255u);
    CHECK(sn_parse_u8_base_range("0f", 2u, 16u, 16u, 255u, &b) == SN_ERR_RANGE && b == 255u);
    CHECK(sn_parse_u8_base_range("ff", 2u, 1u, 0u, 255u, &b) == SN_ERR_ARG);   /* bad base */

    CHECK(sn_parse_u16_range_z("443", 1u, 65535u, &u) == SN_OK && u == 443u);
    CHECK(sn_parse_u16_range_z("0", 1u, 65535u, &u) == SN_ERR_RANGE && u == 443u);
    CHECK(sn_parse_u16_range_z(NULL, 1u, 65535u, &u) == SN_ERR_ARG);
    CHECK(sn_parse_u16_range_z("1", 9u, 3u, &u) == SN_ERR_ARG);
    CHECK(sn_parse_i32_range_z("-3", -5, 5, &i) == SN_OK && i == -3);
    CHECK(sn_parse_u8_base_range_z("7f", 16u, 0u, 127u, &b) == SN_OK && b == 127u);
    CHECK(sn_parse_u8_base_range_z("80", 16u, 0u, 127u, &b) == SN_ERR_RANGE && b == 127u);
}

/* ---- platform types ----------------------------------------------------- */
static void copy_str(char *dst, const char *src)
{
    memcpy(dst, src, strlen(src) + 1u);
}

static void fmt_ulong(char *buf, unsigned long v)
{
    char rev[40];
    size_t c = 0;
    do { rev[c++] = (char)('0' + (int)(v % 10UL)); v /= 10UL; } while (v != 0UL);
    while (c != 0) *buf++ = rev[--c];
    *buf = '\0';
}

#ifdef SN_HAVE_64
/* Same, for a size_t: on LLP64 platforms (64-bit Windows) size_t is wider than
 * unsigned long, so a size_t must never be squeezed through fmt_ulong. */
static void fmt_size(char *buf, size_t v)
{
    char rev[40];
    size_t c = 0;
    do { rev[c++] = (char)('0' + (int)(v % 10u)); v /= 10u; } while (v != 0u);
    while (c != 0) *buf++ = rev[--c];
    *buf = '\0';
}
#endif

/* Adds one to a non-negative decimal string in place (may grow by one digit). */
static void dec_add_one(char *s)
{
    size_t n = strlen(s), i = n;
    while (i > 0) {
        --i;
        if (s[i] == '9') { s[i] = '0'; }
        else { ++s[i]; return; }
    }
    memmove(s + 1, s, n + 1);
    s[0] = '1';
}

#ifdef SN_HAVE_64
#  define TEST_HAVE_64 1
#else
#  define TEST_HAVE_64 0
#endif

static void test_native(void)
{
    char buf[64], big[64];
    size_t sz = 5u;
    unsigned int ui = 5u;
    unsigned long ul = 5UL;
    int si = 5;
    long sl = 5L;

    /* maxima */
    fmt_ulong(buf, (unsigned long)~0UL);
    copy_str(big, buf);
    dec_add_one(big);
#ifdef SN_HAVE_64
    /* unsigned long (32 or 64 bits) is fully supported */
    CHECK(sn_parse_ulong_z(buf, &ul) == SN_OK && ul == (unsigned long)~0UL);
    ul = 5UL;
    CHECK(sn_parse_ulong_z(big, &ul) == SN_ERR_RANGE && ul == 5UL);
    CHECK(sn_parse_ulong(buf, strlen(buf), &ul) == SN_OK && ul == (unsigned long)~0UL);
    sz = 5u;
    fmt_size(buf, (size_t)~(size_t)0);
    copy_str(big, buf);
    dec_add_one(big);
    CHECK(sn_parse_size_z(buf, &sz) == SN_OK && sz == (size_t)~(size_t)0);
    sz = 5u;
    CHECK(sn_parse_size_z(big, &sz) == SN_ERR_RANGE && sz == 5u);
#endif
    fmt_ulong(buf, (unsigned long)UINT_MAX);
    copy_str(big, buf);
    dec_add_one(big);
    CHECK(sn_parse_uint_z(buf, &ui) == SN_OK && ui == UINT_MAX);
    ui = 5u;
    CHECK(sn_parse_uint_z(big, &ui) == SN_ERR_RANGE && ui == 5u);

    /* signed limits */
    fmt_ulong(buf, (unsigned long)INT_MAX);
    CHECK(sn_parse_int_z(buf, &si) == SN_OK && si == INT_MAX);
    copy_str(big, buf);
    dec_add_one(big);
    si = 5;
    CHECK(sn_parse_int_z(big, &si) == SN_ERR_RANGE && si == 5);
    {
        unsigned long mag = (unsigned long)INT_MAX + 1UL;
        buf[0] = '-';
        fmt_ulong(buf + 1, mag);
        CHECK(sn_parse_int_z(buf, &si) == SN_OK && si == INT_MIN);
        si = 5;
        dec_add_one(buf + 1);
        CHECK(sn_parse_int_z(buf, &si) == SN_ERR_RANGE && si == 5);
    }
    /* With STRICTNUM_NO_64 a 64-bit long is clamped to the 32-bit accumulator
     * (documented), so full-width long checks apply only when it fits. */
    if (TEST_HAVE_64 || sizeof(long) <= sizeof(sn_u32)) {
        fmt_ulong(buf, (unsigned long)LONG_MAX);
        CHECK(sn_parse_long_z(buf, &sl) == SN_OK && sl == LONG_MAX);
        copy_str(big, buf);
        dec_add_one(big);
        sl = 5L;
        CHECK(sn_parse_long_z(big, &sl) == SN_ERR_RANGE && sl == 5L);
        buf[0] = '-';
        fmt_ulong(buf + 1, (unsigned long)LONG_MAX + 1UL);
        CHECK(sn_parse_long_z(buf, &sl) == SN_OK && sl == LONG_MIN);
        sl = 5L;
        dec_add_one(buf + 1);
        CHECK(sn_parse_long_z(buf, &sl) == SN_ERR_RANGE && sl == 5L);
    } else {
        sl = 5L;
        CHECK(sn_parse_long_z("2147483647", &sl) == SN_OK && sl == 2147483647L);
        CHECK(sn_parse_long_z("2147483648", &sl) == SN_ERR_RANGE && sl == 2147483647L);
    }

    /* the usual contract: syntax, empty, null, base */
    CHECK(sn_parse_int_z("12x", &si) == SN_ERR_SYNTAX);
    CHECK(sn_parse_int("", 0u, &si) == SN_ERR_EMPTY);
    CHECK(sn_parse_size(NULL, 2u, &sz) == SN_ERR_ARG);
    CHECK(sn_parse_ulong_base_z("zz", 36u, &ul) == SN_OK && ul == 1295UL);
    CHECK(sn_parse_ulong_base_z("zz", 37u, &ul) == SN_ERR_ARG);
    CHECK(sn_parse_uint_z("-1", &ui) == SN_ERR_SYNTAX);
    CHECK(sn_parse_long("-17", 3u, &sl) == SN_OK && sl == -17L);
    CHECK(sn_parse_size_base("1f", 2u, 16u, &sz) == SN_OK && sz == 31u);
    CHECK(sn_parse_int_base("-ff", 3u, 16u, &si) == SN_OK && si == -255);
}

/* ---- flags and error positions ---------------------------------------- */
static void test_ex(void)
{
    sn_i32 i = 99;
    sn_u8 u = 99;
    size_t pos = 77u;

#define EX_I(str, flags, want_st, want_val, want_pos)                          \
    do {                                                                       \
        sn_i32 o_ = 99; size_t p_ = 77u;                                       \
        sn_status st_ = sn_parse_i32_ex((str), strlen(str), 10u, (flags), &o_, &p_); \
        CHECK(st_ == (want_st));                                               \
        if ((want_st) == SN_OK) CHECK(o_ == (want_val)); else CHECK(o_ == 99); \
        if ((want_st) == SN_ERR_SYNTAX) CHECK(p_ == (size_t)(want_pos)); else CHECK(p_ == 77u); \
    } while (0)

    /* no flags: identical to the strict grammar */
    EX_I("42", 0u, SN_OK, 42, 0);
    EX_I("+5", 0u, SN_ERR_SYNTAX, 0, 0);
    EX_I(" 5", 0u, SN_ERR_SYNTAX, 0, 0);
    EX_I("5 ", 0u, SN_ERR_SYNTAX, 0, 1);
    EX_I("-", 0u, SN_ERR_SYNTAX, 0, 1);
    EX_I("12ab", 0u, SN_ERR_SYNTAX, 0, 2);
    EX_I("", 0u, SN_ERR_EMPTY, 0, 0);
    EX_I("99999999999", 0u, SN_ERR_RANGE, 0, 0);
    EX_I("99999999999x", 0u, SN_ERR_SYNTAX, 0, 11);

    /* SN_F_ALLOW_PLUS */
    EX_I("+5", SN_F_ALLOW_PLUS, SN_OK, 5, 0);
    EX_I("+0", SN_F_ALLOW_PLUS, SN_OK, 0, 0);
    EX_I("+-5", SN_F_ALLOW_PLUS, SN_ERR_SYNTAX, 0, 1);
    EX_I("++5", SN_F_ALLOW_PLUS, SN_ERR_SYNTAX, 0, 1);
    EX_I("+", SN_F_ALLOW_PLUS, SN_ERR_SYNTAX, 0, 1);
    EX_I("-5", SN_F_ALLOW_PLUS, SN_OK, -5, 0);

    /* SN_F_TRIM_SPACE */
    EX_I("  42\t\n", SN_F_TRIM_SPACE, SN_OK, 42, 0);
    EX_I("-7 ", SN_F_TRIM_SPACE, SN_OK, -7, 0);
    EX_I("   ", SN_F_TRIM_SPACE, SN_ERR_EMPTY, 0, 0);
    EX_I("4 2", SN_F_TRIM_SPACE, SN_ERR_SYNTAX, 0, 2);
    EX_I(" 12 x ", SN_F_TRIM_SPACE, SN_ERR_SYNTAX, 0, 4);
    EX_I("- 5", SN_F_TRIM_SPACE, SN_ERR_SYNTAX, 0, 1);       /* no space after the sign */
    EX_I(" x", SN_F_TRIM_SPACE, SN_ERR_SYNTAX, 0, 1);

    /* SN_F_NO_LEADING_ZERO */
    EX_I("0", SN_F_NO_LEADING_ZERO, SN_OK, 0, 0);
    EX_I("-0", SN_F_NO_LEADING_ZERO, SN_OK, 0, 0);
    EX_I("10", SN_F_NO_LEADING_ZERO, SN_OK, 10, 0);
    EX_I("00", SN_F_NO_LEADING_ZERO, SN_ERR_SYNTAX, 0, 0);
    EX_I("007", SN_F_NO_LEADING_ZERO, SN_ERR_SYNTAX, 0, 0);
    EX_I("-007", SN_F_NO_LEADING_ZERO, SN_ERR_SYNTAX, 0, 1);
    EX_I("007", 0u, SN_OK, 7, 0);

    /* combined */
    EX_I(" +007 ", SN_F_TRIM_SPACE | SN_F_ALLOW_PLUS | SN_F_NO_LEADING_ZERO, SN_ERR_SYNTAX, 0, 2);
    EX_I(" +7 ", SN_F_TRIM_SPACE | SN_F_ALLOW_PLUS | SN_F_NO_LEADING_ZERO, SN_OK, 7, 0);
#undef EX_I

    /* unsigned types: '+' only with the flag, '-' never */
    CHECK(sn_parse_u8_ex("+255", 4u, 10u, SN_F_ALLOW_PLUS, &u, &pos) == SN_OK && u == 255u);
    u = 99u; pos = 77u;
    CHECK(sn_parse_u8_ex("-0", 2u, 10u, SN_F_ALLOW_PLUS, &u, &pos) == SN_ERR_SYNTAX && pos == 0u && u == 99u);
    CHECK(sn_parse_u8_ex("+256", 4u, 10u, SN_F_ALLOW_PLUS, &u, &pos) == SN_ERR_RANGE && u == 99u);

    /* argument handling */
    CHECK(sn_parse_i32_ex("1", 1u, 10u, 8u, &i, &pos) == SN_ERR_ARG);         /* unknown flag bit */
    CHECK(sn_parse_i32_ex("1", 1u, 10u, 0xF0u, &i, &pos) == SN_ERR_ARG);
    CHECK(sn_parse_i32_ex("1", 1u, 10u, 0u, NULL, &pos) == SN_ERR_ARG);
    CHECK(sn_parse_i32_ex("1", 1u, 1u, 0u, &i, &pos) == SN_ERR_ARG);
    CHECK(sn_parse_i32_ex("1", 1u, 37u, 0u, &i, &pos) == SN_ERR_ARG);
    CHECK(sn_parse_i32_ex(NULL, 3u, 10u, 0u, &i, &pos) == SN_ERR_ARG);
    CHECK(sn_parse_i32_ex(NULL, 0u, 10u, 0u, &i, &pos) == SN_ERR_EMPTY);
    pos = 77u;
    CHECK(sn_parse_i32_ex("1x", 2u, 10u, 0u, &i, NULL) == SN_ERR_SYNTAX);     /* err_pos optional */
    CHECK(sn_parse_i32_ex_z(NULL, 10u, 0u, &i, &pos) == SN_ERR_ARG);
    CHECK(sn_parse_i32_ex_z("  9", 10u, SN_F_TRIM_SPACE, &i, &pos) == SN_OK && i == 9);
    CHECK(sn_parse_i32_ex_z("9z", 10u, 0u, &i, &pos) == SN_ERR_SYNTAX && pos == 1u && i == 9);
    /* a NUL inside an explicit-length input is a syntax error at its offset */
    CHECK(sn_parse_i32_ex("1\0" "2", 3u, 10u, 0u, &i, &pos) == SN_ERR_SYNTAX && pos == 1u);
    /* with TRIM, a NUL is still not whitespace */
    CHECK(sn_parse_i32_ex("1 \0", 3u, 10u, SN_F_TRIM_SPACE, &i, &pos) == SN_ERR_SYNTAX && pos == 2u);
    /* hex with flags */
    CHECK(sn_parse_i32_ex(" ff ", 4u, 16u, SN_F_TRIM_SPACE, &i, &pos) == SN_OK && i == 255);
    CHECK(sn_parse_i32_ex("0f", 2u, 16u, SN_F_NO_LEADING_ZERO, &i, &pos) == SN_ERR_SYNTAX && pos == 0u);
}

/* ---- whitespace: exactly the six ASCII characters --------------------- */
static void test_whitespace(void)
{
    static const char ws[] = " \t\n\v\f\r";
    static const char notws[] = "\x01\x08\x0e\x1c\x1f!\x7f\x85\xa0";
    size_t i;
    for (i = 0; i < sizeof ws - 1u; ++i) {
        char buf[4];
        sn_i32 v = 99;
        size_t pos = 77u;
        buf[0] = ws[i]; buf[1] = '5'; buf[2] = ws[i]; buf[3] = '\0';
        CHECK(sn_parse_i32_ex(buf, 3u, 10u, SN_F_TRIM_SPACE, &v, &pos) == SN_OK && v == 5);
        v = 99;
        CHECK(sn_parse_i32_ex(buf, 3u, 10u, 0u, &v, &pos) == SN_ERR_SYNTAX && pos == 0u && v == 99);
        CHECK(sn_parse_i32_ex(buf, 1u, 10u, SN_F_TRIM_SPACE, &v, &pos) == SN_ERR_EMPTY);
        CHECK(sn_parse_i32_ex(buf, 1u, 10u, 0u, &v, &pos) == SN_ERR_SYNTAX && pos == 0u);
    }
    for (i = 0; i < sizeof notws - 1u; ++i) {
        char buf[4];
        sn_i32 v = 99;
        size_t pos = 77u;
        buf[0] = notws[i]; buf[1] = '5'; buf[2] = notws[i]; buf[3] = '\0';
        CHECK(sn_parse_i32_ex(buf, 3u, 10u, SN_F_TRIM_SPACE, &v, &pos) == SN_ERR_SYNTAX && pos == 0u && v == 99);
        buf[0] = '5'; buf[1] = notws[i];
        CHECK(sn_parse_i32_ex(buf, 2u, 10u, SN_F_TRIM_SPACE, &v, &pos) == SN_ERR_SYNTAX && pos == 1u);
    }
}

/* ---- prefix scans -------------------------------------------------------- */
static void test_scan(void)
{
    sn_i32 i = 99;
    sn_u8 u = 99;
    size_t used = 77u;

    CHECK(sn_scan_i32("123abc", 6u, &i, &used) == SN_OK && i == 123 && used == 3u);
    CHECK(sn_scan_i32("-45,6", 5u, &i, &used) == SN_OK && i == -45 && used == 3u);
    CHECK(sn_scan_i32("12", 2u, &i, &used) == SN_OK && i == 12 && used == 2u);
    CHECK(sn_scan_i32("007x", 4u, &i, &used) == SN_OK && i == 7 && used == 3u);
    i = 99; used = 77u;
    CHECK(sn_scan_i32("-", 1u, &i, &used) == SN_ERR_SYNTAX && i == 99 && used == 77u);
    CHECK(sn_scan_i32("abc", 3u, &i, &used) == SN_ERR_SYNTAX && used == 77u);
    CHECK(sn_scan_i32("+5", 2u, &i, &used) == SN_ERR_SYNTAX);
    CHECK(sn_scan_i32(" 5", 2u, &i, &used) == SN_ERR_SYNTAX);
    CHECK(sn_scan_i32("", 0u, &i, &used) == SN_ERR_EMPTY);
    CHECK(sn_scan_i32(NULL, 0u, &i, &used) == SN_ERR_EMPTY);
    CHECK(sn_scan_i32(NULL, 2u, &i, &used) == SN_ERR_ARG);
    CHECK(sn_scan_i32("1", 1u, &i, NULL) == SN_ERR_ARG);
    CHECK(sn_scan_i32("1", 1u, NULL, &used) == SN_ERR_ARG);
    CHECK(sn_scan_i32("99999999999 z", 13u, &i, &used) == SN_ERR_RANGE && i == 99 && used == 77u);
    CHECK(sn_scan_i32("12\0" "34", 5u, &i, &used) == SN_OK && i == 12 && used == 2u);   /* NUL ends the digits */

    CHECK(sn_scan_u8("300x", 4u, &u, &used) == SN_ERR_RANGE && u == 99u);
    CHECK(sn_scan_u8("255x", 4u, &u, &used) == SN_OK && u == 255u && used == 3u);
    CHECK(sn_scan_u8("-1", 2u, &u, &used) == SN_ERR_SYNTAX);

    CHECK(sn_scan_i32_base("0x1f", 4u, 16u, &i, &used) == SN_OK && i == 0 && used == 1u);  /* no prefix handling */
    CHECK(sn_scan_i32_base("ffg", 3u, 16u, &i, &used) == SN_OK && i == 255 && used == 2u);
    CHECK(sn_scan_i32_base("FF", 2u, 16u, &i, &used) == SN_OK && i == 255 && used == 2u);
    CHECK(sn_scan_i32_base("1", 1u, 99u, &i, &used) == SN_ERR_ARG);

    {   /* tokenising a list in place */
        const char *list = "10,-20,30";
        size_t off = 0, total = strlen(list);
        long sum = 0;
        int count = 0;
        while (off < total) {
            sn_i32 v;
            size_t c;
            if (sn_scan_i32(list + off, total - off, &v, &c) != SN_OK) break;
            sum += (long)v;
            ++count;
            off += c;
            if (off < total && list[off] == ',') ++off;
        }
        CHECK(count == 3 && sum == 20L && off == total);
    }
}

#ifdef SN_HAVE_64
static void test_64(void)
{
    sn_i64 i = 7;
    sn_u64 u = 7;
    size_t used = 0, pos = 0;
    const sn_i64 i64_min = -(sn_i64)(((sn_u64)1 << 63) - 1u) - 1;
    const sn_u64 u64_max = (sn_u64)~(sn_u64)0;
    CHECK(sn_parse_i64_range("-9223372036854775808", 20u, i64_min, 0, &i) == SN_OK && i == i64_min);
    CHECK(sn_parse_u64_range("18446744073709551615", 20u, 1u, u64_max, &u) == SN_OK && u == u64_max);
    CHECK(sn_scan_u64("18446744073709551615 ", 21u, &u, &used) == SN_OK && used == 20u);
    CHECK(sn_scan_u64("18446744073709551616 ", 21u, &u, &used) == SN_ERR_RANGE);
    CHECK(sn_parse_i64_ex(" -9223372036854775808 ", 22u, 10u, SN_F_TRIM_SPACE, &i, &pos) == SN_OK);
}
#endif

#if defined(__cplusplus) && !defined(STRICTNUM_NO_OVERLOADS)
static void test_overloads(void)
{
    sn_u16 a = 0;
    sn_i8 b = 0;
    sn_u32 c = 0;
    CHECK(sn_parse("8080", 4u, &a) == SN_OK && a == 8080u);
    CHECK(sn_parse("-12", 3u, &b) == SN_OK && b == -12);
    CHECK(sn_parse("ff", 2u, 16u, &c) == SN_OK && c == 255u);
    CHECK(sn_parse_z("77", &a) == SN_OK && a == 77u);
    CHECK(sn_parse_z("zz", 36u, &c) == SN_OK && c == 1295u);
    CHECK(sn_parse("999", 3u, &b) == SN_ERR_RANGE);
}
#endif

#if !defined(__cplusplus) && defined(SN_PARSE)
static void test_generic(void)
{
    sn_u16 a = 0;
    sn_i32 b = 0;
    sn_u8 c = 0;
    CHECK(SN_PARSE("8080", 4u, &a) == SN_OK && a == 8080u);
    CHECK(SN_PARSE("-12", 3u, &b) == SN_OK && b == -12);
    CHECK(SN_PARSE_Z("200", &c) == SN_OK && c == 200u);
    CHECK(SN_PARSE_Z("256", &c) == SN_ERR_RANGE && c == 200u);
}
#endif

int main(void)
{
    diff_i8(); diff_i16(); diff_i32();
    diff_u8(); diff_u16(); diff_u32();
#ifdef SN_HAVE_64
    diff_i64(); diff_u64();
#endif
    args_i8(); args_i16(); args_i32(); args_u8(); args_u16(); args_u32();
#ifdef SN_HAVE_64
    args_i64(); args_u64();
#endif
    nargs_size(); nargs_uint(); nargs_ulong(); nargs_int(); nargs_long();
    test_range();
    test_native();
    test_ex();
    test_whitespace();
    test_scan();
#ifdef SN_HAVE_64
    test_64();
#endif
#if defined(__cplusplus) && !defined(STRICTNUM_NO_OVERLOADS)
    test_overloads();
#endif
#if !defined(__cplusplus) && defined(SN_PARSE)
    test_generic();
#endif
    printf("extended: %lu checks, %lu failures (64-bit %s)\n", g_checks, g_fails,
#ifdef SN_HAVE_64
           "yes"
#else
           "no"
#endif
    );
    return g_fails == 0 ? 0 : 1;
}
