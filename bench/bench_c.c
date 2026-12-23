/* SPDX-License-Identifier: MIT */
/* C benchmark for strictnum.h, built by a C compiler (see tests/run_benchmark.sh
 * --c). Compares the header with a fully checked strtoul/strtoull wrapper that
 * has the same semantics, on decimal and runtime-base inputs.
 *
 * Like bench.cpp it verifies, before timing, that the implementations accept
 * and reject exactly the same inputs and produce the same values, and it never
 * uses timings to pass or fail anything.
 *
 *   --n N       strings per dataset (default 200000)
 *   --runs N    timed repetitions; the minimum and median are reported (15)
 */
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "strictnum.h"

#ifndef SN_HAVE_64
#  error "bench_c.c needs the 64-bit API"
#endif

static unsigned long long rng_state = 88172645463325252ULL;
static unsigned long long rnd64(void)
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 7;
    rng_state ^= rng_state << 17;
    return rng_state;
}

static double now_ns(void)
{
    struct timespec ts;
    timespec_get(&ts, TIME_UTC);
    return (double)ts.tv_sec * 1e9 + (double)ts.tv_nsec;
}

/* Checked strtoul with the same semantics as sn_parse_u32_base_z. */
static int checked_u32(const char *s, unsigned base, sn_u32 *out)
{
    char *end;
    unsigned long v;
    if (s[0] == '\0' || s[0] == '-' || s[0] == '+' || s[0] == ' ' ||
        s[0] == '\t' || s[0] == '\n' || s[0] == '\v' || s[0] == '\f' || s[0] == '\r')
        return 0;
    errno = 0;
    v = strtoul(s, &end, (int)base);
    if (errno != 0 || *end != '\0' || end == s || v > 0xFFFFFFFFul)
        return 0;
    *out = (sn_u32)v;
    return 1;
}

static int checked_u64(const char *s, unsigned base, sn_u64 *out)
{
    char *end;
    unsigned long long v;
    if (s[0] == '\0' || s[0] == '-' || s[0] == '+' || s[0] == ' ' ||
        s[0] == '\t' || s[0] == '\n' || s[0] == '\v' || s[0] == '\f' || s[0] == '\r')
        return 0;
    errno = 0;
    v = strtoull(s, &end, (int)base);
    if (errno != 0 || *end != '\0' || end == s)
        return 0;
    *out = (sn_u64)v;
    return 1;
}

static int cmp_double(const void *a, const void *b)
{
    const double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

struct dataset {
    const char *name;
    unsigned base;
    int wide;            /* 0: u32, 1: u64 */
    char *buf;
    size_t *off;
    size_t n;
};

static volatile unsigned long long g_sink;

static void make(struct dataset *d, size_t n, const char *name, unsigned base, int wide)
{
    size_t i;
    char *p;
    d->name = name; d->base = base; d->wide = wide; d->n = n;
    d->buf = (char *)malloc(n * 24u);
    d->off = (size_t *)malloc(n * sizeof(size_t));
    if (d->buf == NULL || d->off == NULL) { fprintf(stderr, "out of memory\n"); exit(1); }
    p = d->buf;
    for (i = 0; i < n; ++i) {
        unsigned long long v = rnd64();
        d->off[i] = (size_t)(p - d->buf);
        if (wide)
            p += sprintf(p, base == 16 ? "%llx" : "%llu", v);
        else
            p += sprintf(p, base == 16 ? "%lx" : "%lu", (unsigned long)(v & 0xFFFFFFFFul));
        ++p;
    }
}

/* One timed pass: returns a checksum so the work cannot be discarded. */
static unsigned long long pass_strictnum(const struct dataset *d, unsigned base)
{
    unsigned long long sum = 0;
    size_t i;
    for (i = 0; i < d->n; ++i) {
        const char *s = d->buf + d->off[i];
        if (d->wide) { sn_u64 v; if (sn_parse_u64_base_z(s, base, &v) == SN_OK) sum += v; }
        else { sn_u32 v; if (sn_parse_u32_base_z(s, base, &v) == SN_OK) sum += v; }
    }
    return sum;
}

/* Same work, but the base is a literal in the loop, as it is for a caller of
 * sn_parse_u32_z or of sn_parse_u32_base_z(s, 16u, ...). */
static unsigned long long pass_strictnum_literal(const struct dataset *d, unsigned base)
{
    unsigned long long sum = 0;
    size_t i;
    (void)base;
    for (i = 0; i < d->n; ++i) {
        const char *s = d->buf + d->off[i];
        if (d->wide) {
            sn_u64 v;
            if ((d->base == 16u ? sn_parse_u64_base_z(s, 16u, &v) : sn_parse_u64_z(s, &v)) == SN_OK) sum += v;
        } else {
            sn_u32 v;
            if ((d->base == 16u ? sn_parse_u32_base_z(s, 16u, &v) : sn_parse_u32_z(s, &v)) == SN_OK) sum += v;
        }
    }
    return sum;
}

static unsigned long long pass_checked(const struct dataset *d, unsigned base)
{
    unsigned long long sum = 0;
    size_t i;
    for (i = 0; i < d->n; ++i) {
        const char *s = d->buf + d->off[i];
        if (d->wide) { sn_u64 v; if (checked_u64(s, base, &v)) sum += v; }
        else { sn_u32 v; if (checked_u32(s, base, &v)) sum += v; }
    }
    return sum;
}

static int verify(const struct dataset *d, unsigned base)
{
    size_t i;
    for (i = 0; i < d->n; ++i) {
        const char *s = d->buf + d->off[i];
        if (d->wide) {
            sn_u64 a = 0, b = 0;
            int ok1 = sn_parse_u64_base_z(s, base, &a) == SN_OK, ok2 = checked_u64(s, base, &b);
            if (ok1 != ok2 || (ok1 && a != b)) return 0;
        } else {
            sn_u32 a = 0, b = 0;
            int ok1 = sn_parse_u32_base_z(s, base, &a) == SN_OK, ok2 = checked_u32(s, base, &b);
            if (ok1 != ok2 || (ok1 && a != b)) return 0;
        }
    }
    return 1;
}

static void report(const char *label, unsigned long long (*fn)(const struct dataset *, unsigned),
                   const struct dataset *d, unsigned base, int runs)
{
    double *t = (double *)malloc((size_t)runs * sizeof *t);
    int r;
    if (t == NULL) { fprintf(stderr, "out of memory\n"); exit(1); }
    g_sink += fn(d, base);                       /* warm-up */
    for (r = 0; r < runs; ++r) {
        double t0 = now_ns();
        g_sink += fn(d, base);
        t[r] = (now_ns() - t0) / (double)d->n;
    }
    qsort(t, (size_t)runs, sizeof *t, cmp_double);
    printf("  %-28s min %6.1f ns   median %6.1f ns\n", label, t[0], t[runs / 2]);
    free(t);
}

int main(int argc, char **argv)
{
    size_t n = 200000u;
    int runs = 15, i, quick = 0;
    struct dataset sets[4];
    /* The base is read through a volatile so the compiler cannot treat it as a
     * constant: this is the cost a caller with a runtime base really pays. */
    volatile unsigned runtime_base = 10u, runtime_hex = 16u;
    size_t k;

    for (i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--n") == 0 && i + 1 < argc) n = (size_t)strtoul(argv[++i], NULL, 10);
        else if (strcmp(argv[i], "--runs") == 0 && i + 1 < argc) runs = atoi(argv[++i]);
        else if (strcmp(argv[i], "--quick") == 0) { quick = 1; n = 3000u; runs = 1; }
        else { fprintf(stderr, "usage: %s [--n N] [--runs N] [--quick]\n", argv[0]); return 2; }
    }
    make(&sets[0], n, "u32 decimal", 10u, 0);
    make(&sets[1], n, "u32 hexadecimal", 16u, 0);
    make(&sets[2], n, "u64 decimal", 10u, 1);
    make(&sets[3], n, "u64 hexadecimal", 16u, 1);

    for (k = 0; k < 4; ++k) {
        if (!verify(&sets[k], sets[k].base)) {
            fprintf(stderr, "implementations disagree on dataset '%s'\n", sets[k].name);
            return 1;
        }
        printf("verified %s (%lu strings)\n", sets[k].name, (unsigned long)sets[k].n);
    }
    if (quick) { printf("quick mode: no timings\n"); return 0; }

    for (k = 0; k < 4; ++k) {
        unsigned rb = sets[k].base == 16u ? runtime_hex : runtime_base;
        printf("\n%s\n", sets[k].name);
        report("strictnum (literal base)", pass_strictnum_literal, &sets[k], sets[k].base, runs);
        report("strictnum (runtime base)", pass_strictnum, &sets[k], rb, runs);
        report("checked strtoul/strtoull", pass_checked, &sets[k], rb, runs);
    }
    return 0;
}
