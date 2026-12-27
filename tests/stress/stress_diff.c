/* SPDX-License-Identifier: MIT */
/* Differential stress test: every public parsing entry point against oracle.h.
 * Usage: stress_diff [level 0..2] [seed]
 * With -DSTRESS_LIBFUZZER it is a libFuzzer target instead. */
#include "strictnum.h"
#include "oracle.h"
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>

static unsigned long g_checks, g_fails;
static const char *g_in; static size_t g_len; static unsigned g_base;

static void fail(const char *fn, const char *what)
{
    size_t i;
    if (++g_fails > 20) return;
    fprintf(stderr, "FAIL %s: %s (base %u, len %lu, bytes:", fn, what, g_base, (unsigned long)g_len);
    for (i = 0; i < g_len && i < 80; ++i) fprintf(stderr, " %02x", (unsigned char)g_in[i]);
    fprintf(stderr, ")\n");
}
#define CHECK(fn, c) do { ++g_checks; if (!(c)) fail(fn, #c); } while (0)

/* A sentinel byte pattern proves "output untouched on error". */
#define POISON(x) memset(&(x), 0x5A, sizeof(x))
static int poisoned(const void *p, size_t n)
{
    const unsigned char *b = (const unsigned char *)p;
    size_t i;
    for (i = 0; i < n; ++i) if (b[i] != 0x5A) return 0;
    return 1;
}

static wide type_umax(size_t bytes)
{
    wide v = 0; size_t i;
    for (i = 0; i < bytes && i < sizeof(wide); ++i) v = (wide)((v << 8) | 0xFFu);
    return v;
}

#define S_MAG(v) ((v) < 0 ? (wide)((wide)(-((v) + 1)) + 1u) : (wide)(v))
#define U_MAG(v) ((wide)(v))
#define S_NEG(v) ((v) < 0)
#define U_NEG(v) 0

#define AGREE(fn, st, v, m, MAG, NEG) do {                              \
    CHECK(fn, (st) == (m).st);                                          \
    if ((st) != SN_OK) CHECK(fn, poisoned(&(v), sizeof(v)));            \
    else if ((m).st == SN_OK) {                                         \
        CHECK(fn, MAG(v) == (m).mag);                                   \
        CHECK(fn, NEG(v) == ((m).neg && (m).mag != 0)); } } while (0)

/* Core entry points, shared by fixed-width and platform types. */
#define CORE(TN, T, SGN, UMAX, MAG, NEG)                                \
    T v; sn_status st; model m, mz;                                     \
    m = m_parse(s, n, base, 0u, SGN, UMAX, 0);                          \
    mz = m_parse(z, zn, base, 0u, SGN, UMAX, 0);                        \
    POISON(v); st = sn_parse_##TN##_base(s, n, base, &v);               \
    AGREE(#TN "_base", st, v, m, MAG, NEG);                             \
    POISON(v); st = sn_parse_##TN##_base_z(z, base, &v);                \
    AGREE(#TN "_base_z", st, v, mz, MAG, NEG);                          \
    if (base == 10u) {                                                  \
        POISON(v); st = sn_parse_##TN(s, n, &v);                        \
        AGREE(#TN, st, v, m, MAG, NEG);                                 \
        POISON(v); st = sn_parse_##TN##_z(z, &v);                       \
        AGREE(#TN "_z", st, v, mz, MAG, NEG); }

/* Range, extended and prefix entry points: fixed-width types only. */
#define EXTRA(TN, T, SGN, UMAX, MAG, NEG, TMIN, TMAX)                   \
    {                                                                   \
        T lo = TMIN, hi = TMAX; unsigned flags; model mr;               \
        size_t pos, used;                                               \
        /* bounds drawn around the parsed value, to hit lo/hi edges */  \
        if (m.st == SN_OK) {                                            \
            T x = 0; if (sn_parse_##TN##_base(s, n, base, &x) == SN_OK) { \
                switch (pick % 4u) {                                    \
                case 0: lo = x; hi = x; break;                          \
                case 1: if (x < TMAX) lo = (T)(x + 1); break;           \
                case 2: if (x > TMIN) hi = (T)(x - 1); break;           \
                default: break; } } }                                   \
        mr = m;                                                         \
        if (m.st == SN_OK) { T x = 0;                                   \
            if (sn_parse_##TN##_base(s, n, base, &x) == SN_OK && (x < lo || x > hi)) \
                mr.st = SN_ERR_RANGE; }                                 \
        POISON(v); st = sn_parse_##TN##_base_range(s, n, base, lo, hi, &v); \
        AGREE(#TN "_base_range", st, v, mr, MAG, NEG);                  \
        if (base == 10u) { POISON(v); st = sn_parse_##TN##_range(s, n, lo, hi, &v); \
            AGREE(#TN "_range", st, v, mr, MAG, NEG); }                 \
        POISON(v); st = sn_parse_##TN##_base_range(s, n, base, TMAX, TMIN, &v); \
        CHECK(#TN "_range lo>hi", st == SN_ERR_ARG && poisoned(&v, sizeof v)); \
        for (flags = 0; flags < 8u; ++flags) {                          \
            model me = m_parse(s, n, base, flags, SGN, UMAX, 0);        \
            POISON(v); POISON(pos);                                     \
            st = sn_parse_##TN##_ex(s, n, base, flags, &v, &pos);       \
            AGREE(#TN "_ex", st, v, me, MAG, NEG);                      \
            if (st == SN_ERR_SYNTAX) CHECK(#TN "_ex", pos == me.errpos); \
            else CHECK(#TN "_ex errpos untouched", poisoned(&pos, sizeof pos)); \
            me = m_parse(z, zn, base, flags, SGN, UMAX, 0);             \
            POISON(v);                                                  \
            st = sn_parse_##TN##_ex_z(z, base, flags, &v, NULL);        \
            AGREE(#TN "_ex_z", st, v, me, MAG, NEG);                    \
        }                                                               \
        POISON(v); st = sn_parse_##TN##_ex(s, n, base, 8u << (pick % 29u), &v, NULL); \
        CHECK(#TN "_ex bad flag", st == SN_ERR_ARG && poisoned(&v, sizeof v)); \
        mr = m_parse(s, n, base, 0u, SGN, UMAX, 1);                     \
        POISON(v); POISON(used);                                        \
        st = sn_scan_##TN##_base(s, n, base, &v, &used);                \
        AGREE("scan_" #TN "_base", st, v, mr, MAG, NEG);                \
        if (st == SN_OK) CHECK("scan_" #TN, used == mr.used);           \
        else CHECK("scan_" #TN " consumed untouched", poisoned(&used, sizeof used)); \
        if (base == 10u) { POISON(v); st = sn_scan_##TN(s, n, &v, &used); \
            AGREE("scan_" #TN, st, v, mr, MAG, NEG); }                  \
    }

#define ARGS const char *s, size_t n, const char *z, size_t zn, unsigned base, unsigned pick
#define FIXED_S(TN, T, TMIN, TMAX) static void chk_##TN(ARGS) { \
    CORE(TN, T, 1, (wide)TMAX, S_MAG, S_NEG) EXTRA(TN, T, 1, (wide)TMAX, S_MAG, S_NEG, TMIN, TMAX) }
#define FIXED_U(TN, T, TMAX) static void chk_##TN(ARGS) { \
    CORE(TN, T, 0, (wide)TMAX, U_MAG, U_NEG) EXTRA(TN, T, 0, (wide)TMAX, U_MAG, U_NEG, 0, TMAX) }
#define NATIVE_S(TN, T) static void chk_##TN(ARGS) { \
    CORE(TN, T, 1, (wide)(type_umax(sizeof(T)) >> 1), S_MAG, S_NEG) (void)pick; }
#define NATIVE_U(TN, T) static void chk_##TN(ARGS) { \
    CORE(TN, T, 0, type_umax(sizeof(T)), U_MAG, U_NEG) (void)pick; }

FIXED_S(i8, sn_i8, (sn_i8)(-127 - 1), (sn_i8)127)
FIXED_S(i16, sn_i16, (sn_i16)(-32767 - 1), (sn_i16)32767)
FIXED_S(i32, sn_i32, (sn_i32)(-2147483647 - 1), (sn_i32)2147483647)
FIXED_U(u8, sn_u8, (sn_u8)0xFFu)
FIXED_U(u16, sn_u16, (sn_u16)0xFFFFu)
FIXED_U(u32, sn_u32, (sn_u32)0xFFFFFFFFu)
#ifdef SN_HAVE_64
#define I64_HI ((sn_i64)(((sn_u64)~(sn_u64)0) >> 1))
FIXED_S(i64, sn_i64, (sn_i64)(-I64_HI - 1), I64_HI)
FIXED_U(u64, sn_u64, (sn_u64)~(sn_u64)0)
#endif
NATIVE_S(int, int)
NATIVE_S(long, long)
NATIVE_U(uint, unsigned int)
NATIVE_U(ulong, unsigned long)
NATIVE_U(size, size_t)

/* Runs one input through everything, from exact-size heap blocks so that
 * ASan and valgrind see any one-byte over-read. */
static void one(const char *in, size_t n, unsigned base, unsigned pick)
{
    char *s = (char *)malloc(n ? n : 1u), *z = (char *)malloc(n + 1u);
    size_t zn;
    if (s == NULL || z == NULL) { fprintf(stderr, "out of memory\n"); exit(2); }
    s[0] = '\0'; /* n == 0: the block must not be read as indeterminate */
    if (n) { memcpy(s, in, n); memcpy(z, in, n); }
    z[n] = '\0';
    zn = strlen(z);
    g_in = in; g_len = n; g_base = base;
    errno = 1234;
    chk_i8(s, n, z, zn, base, pick);  chk_u8(s, n, z, zn, base, pick);
    chk_i16(s, n, z, zn, base, pick); chk_u16(s, n, z, zn, base, pick);
    chk_i32(s, n, z, zn, base, pick); chk_u32(s, n, z, zn, base, pick);
#ifdef SN_HAVE_64
    chk_i64(s, n, z, zn, base, pick); chk_u64(s, n, z, zn, base, pick);
#endif
    chk_int(s, n, z, zn, base, pick); chk_long(s, n, z, zn, base, pick);
    chk_uint(s, n, z, zn, base, pick); chk_ulong(s, n, z, zn, base, pick);
    chk_size(s, n, z, zn, base, pick);
    CHECK("errno untouched", errno == 1234);
    free(s); free(z);
}

/* Invalid arguments, for EVERY entry point: SN_ERR_ARG, nothing written. */
#define ARG(call) do { CHECK("bad argument", (call) == SN_ERR_ARG && poisoned(&v, sizeof v)); } while (0)
#define BAD_CORE(TN, T) {                                               \
    T v; unsigned i; static const unsigned bad[] = { 0u, 1u, 37u, ~0u }; \
    POISON(v);                                                          \
    ARG(sn_parse_##TN(NULL, 1u, &v));  ARG(sn_parse_##TN##_z(NULL, &v)); \
    ARG(sn_parse_##TN##_base(NULL, 1u, 10u, &v));                       \
    ARG(sn_parse_##TN##_base_z(NULL, 10u, &v));                         \
    ARG(sn_parse_##TN("1", 1u, NULL)); ARG(sn_parse_##TN##_z("1", NULL)); \
    ARG(sn_parse_##TN##_base("1", 1u, 10u, NULL));                      \
    ARG(sn_parse_##TN##_base_z("1", 10u, NULL));                        \
    for (i = 0; i < 4u; ++i) {                                          \
        ARG(sn_parse_##TN##_base("1", 1u, bad[i], &v));                 \
        ARG(sn_parse_##TN##_base_z("1", bad[i], &v)); } }
#define BAD_EXTRA(TN, T) {                                              \
    T v; size_t u = 0;                                                  \
    POISON(v);                                                          \
    ARG(sn_parse_##TN##_range(NULL, 1u, 0, 1, &v));                     \
    ARG(sn_parse_##TN##_range_z(NULL, 0, 1, &v));                       \
    ARG(sn_parse_##TN##_base_range_z(NULL, 10u, 0, 1, &v));             \
    ARG(sn_parse_##TN##_base_range_z("1", 10u, 1, 0, &v));              \
    ARG(sn_parse_##TN##_range("1", 1u, 0, 1, NULL));                    \
    ARG(sn_parse_##TN##_range_z("1", 0, 1, NULL));                      \
    ARG(sn_parse_##TN##_ex(NULL, 1u, 10u, 0u, &v, NULL));               \
    ARG(sn_parse_##TN##_ex_z(NULL, 10u, 0u, &v, NULL));                 \
    ARG(sn_parse_##TN##_ex("1", 1u, 10u, 0u, NULL, NULL));              \
    ARG(sn_parse_##TN##_ex_z("1", 10u, 0u, NULL, NULL));                \
    ARG(sn_scan_##TN(NULL, 1u, &v, &u)); ARG(sn_scan_##TN("1", 1u, NULL, &u)); \
    ARG(sn_scan_##TN("1", 1u, &v, NULL));                               \
    ARG(sn_scan_##TN##_base("1", 1u, 37u, &v, &u)); }
#define FIXED_BAD(TN, T) BAD_CORE(TN, T) BAD_EXTRA(TN, T)

static void arguments(void)
{
    g_len = 0; g_base = 0;
    FIXED_BAD(i8, sn_i8) FIXED_BAD(u8, sn_u8) FIXED_BAD(i16, sn_i16) FIXED_BAD(u16, sn_u16)
    FIXED_BAD(i32, sn_i32) FIXED_BAD(u32, sn_u32)
#ifdef SN_HAVE_64
    FIXED_BAD(i64, sn_i64) FIXED_BAD(u64, sn_u64)
#endif
    BAD_CORE(int, int) BAD_CORE(long, long) BAD_CORE(uint, unsigned int)
    BAD_CORE(ulong, unsigned long) BAD_CORE(size, size_t)
}

#ifdef STRESS_LIBFUZZER
#include <stdint.h>
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static int checked;
    if (!checked) { arguments(); checked = 1; }
    if (size < 2) return 0;
    one((const char *)data + 2, size - 2, 2u + data[0] % 35u, data[1]);
    if (g_fails) abort();
    return 0;
}
#else

static unsigned long rs;
static unsigned rnd(void)
{
    rs ^= (rs << 13) & 0xFFFFFFFFul; rs ^= rs >> 17; rs ^= (rs << 5) & 0xFFFFFFFFul;
    return (unsigned)(rs & 0xFFFFFFFFul);
}

/* Every limit of every width, +/-2, in every base, with hostile decorations. */
static void boundaries(void)
{
    static const char *const pre[] = { "", "-", "+", "0", "-0", "+0", " ", "\t-", "000000000000000000000000000000000000000000000000000000000000000000000", "--", "0x" };
    static const char *const suf[] = { "", " ", "x", "0", "\n", "-", " 1", "~" };
    static const char dg[] = "0123456789abcdefghijklmnopqrstuvwxyz";
    static const char DG[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    unsigned base, pick = 0;
    int bits, sgn, delta;
    for (base = 2; base <= 36; ++base)
    for (bits = 8; bits <= (int)sizeof(wide) * 8; bits *= 2)
    for (sgn = 0; sgn < 2; ++sgn)
    for (delta = -2; delta <= 2; ++delta) {
        wide lim = type_umax((size_t)bits / 8u);
        int d[90], len, i, k, left = delta < 0 ? -delta : delta;
        size_t p, q;
        if (sgn) lim = (wide)(lim >> 1);
        len = m_digits_of(lim, base, d);
        while (left--) {            /* +/-1 on the digit string: may pass the widest type */
            for (i = len - 1; i >= 0; --i) {
                if (delta > 0) { if (++d[i] < (int)base) break; d[i] = 0; }
                else { if (--d[i] >= 0) break; d[i] = (int)base - 1; }
            }
            if (i < 0 && delta > 0) { memmove(d + 1, d, (size_t)len * sizeof d[0]); d[0] = 1; ++len; }
        }
        for (p = 0; p < sizeof pre / sizeof pre[0]; ++p)
        for (q = 0; q < sizeof suf / sizeof suf[0]; ++q) {
            char buf[256];
            size_t n = strlen(pre[p]);
            memcpy(buf, pre[p], n);
            for (k = 0; k < len; ++k) buf[n++] = (pick & 1u) ? DG[d[k]] : dg[d[k]];
            memcpy(buf + n, suf[q], strlen(suf[q])); n += strlen(suf[q]);
            one(buf, n, base, pick++);
        }
    }
}

int main(int argc, char **argv)
{
    int level = argc > 1 ? atoi(argv[1]) : 1;
    unsigned long seed = argc > 2 ? strtoul(argv[2], NULL, 10) : 1ul;
    static const char alpha[] = { '-', '+', '0', '1', '2', '7', '9', 'a', 'Z', ' ', '\t', '\0', '.', (char)0x80, (char)0xFF, (char)0xB0 };
    static const unsigned bases[] = { 2, 8, 10, 16, 36 };
    unsigned long i, count;
    unsigned b, pick = 0;
    char buf[200];
    size_t len, k;

    rs = seed ? seed : 1ul;
    one("", 0, 10, 0);
    arguments();
    boundaries();

    /* all 256 single bytes; then every byte pair (level 2) */
    for (i = 0; i < 256; ++i) {
        buf[0] = (char)i;
        for (b = 2; b <= 36; ++b) one(buf, 1, b, pick++);
    }
    if (level >= 2)
        for (i = 0; i < 65536ul; ++i) {
            buf[0] = (char)(i >> 8); buf[1] = (char)(i & 0xFF);
            for (b = 0; b < 5; ++b) one(buf, 2, bases[b], pick++);
        }

    /* every string of length 1..maxlen over a hostile alphabet */
    count = 1;
    for (len = 1; len <= (size_t)(level >= 2 ? 5 : level == 1 ? 4 : 3); ++len) {
        count *= sizeof alpha;
        for (i = 0; i < count; ++i) {
            unsigned long x = i;
            for (k = 0; k < len; ++k) { buf[k] = alpha[x % sizeof alpha]; x /= sizeof alpha; }
            one(buf, len, bases[pick % 5u], pick); ++pick;
        }
    }

    /* seeded random: mostly-valid numbers with random damage */
    count = level >= 2 ? 1000000ul : level == 1 ? 100000ul : 3000ul;
    for (i = 0; i < count; ++i) {
        unsigned base = 2u + rnd() % 35u;
        len = rnd() % (rnd() % 8u ? 24u : 190u);
        for (k = 0; k < len; ++k)
            buf[k] = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"[rnd() % base];
        if (len && rnd() % 3u == 0) buf[0] = "-+ 0"[rnd() % 4u];
        if (len && rnd() % 4u == 0) buf[rnd() % len] = (char)(rnd() & 0xFF);
        if (len && rnd() % 6u == 0) buf[len - 1] = " \t\n\v\f\r"[rnd() % 6u];
        one(buf, len, base, rnd());
    }

    printf("stress_diff: level %d seed %lu: %lu checks, %lu failures\n", level, seed, g_checks, g_fails);
    return g_fails != 0;
}
#endif
