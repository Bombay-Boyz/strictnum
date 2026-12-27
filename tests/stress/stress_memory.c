/* SPDX-License-Identifier: MIT */
/* Memory-boundary stress test (POSIX). Inputs and outputs sit flush against
 * PROT_NONE pages, so one byte of over-read or over-write is a SIGSEGV even
 * without a sanitizer. Also: huge inputs and signal-handler reentrancy. */
#define _DEFAULT_SOURCE 1
#define _DARWIN_C_SOURCE 1
#include "strictnum.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/time.h>
#ifndef MAP_ANONYMOUS
#  define MAP_ANONYMOUS MAP_ANON
#endif

static unsigned long g_checks, g_fails;
#define CHECK(c) do { ++g_checks; if (!(c)) { if (++g_fails <= 20) \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static char *lo_edge, *hi_edge; /* first usable byte, one past last usable */

static void arena(char **lo, char **hi)
{
    size_t pg = (size_t)sysconf(_SC_PAGESIZE);
    char *p = (char *)mmap(NULL, 3 * pg, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED || mprotect(p + pg, pg, PROT_READ | PROT_WRITE) != 0) { perror("mmap"); exit(2); }
    *lo = p + pg; *hi = p + 2 * pg;
}

static char *o_hi; /* output arena: objects end exactly at the guard page */

#define GUARD(TN, T, TEXT) do {                                             \
    size_t n = strlen(TEXT), used = 0, pos = 0;                             \
    T *o = (T *)(void *)(o_hi - sizeof(T));                                 \
    char *at_end = hi_edge - n, *at_start = lo_edge, *z = hi_edge - n - 1;  \
    memcpy(at_end, TEXT, n); memcpy(at_start, TEXT, n);                     \
    CHECK(sn_parse_##TN(at_end, n, o) == SN_OK);                            \
    CHECK(sn_parse_##TN(at_start, n, o) == SN_OK);                          \
    CHECK(sn_parse_##TN##_base(at_end, n, 10u, o) == SN_OK);                \
    CHECK(sn_parse_##TN##_range(at_end, n, *o, *o, o) == SN_OK);            \
    CHECK(sn_parse_##TN##_ex(at_end, n, 10u, 7u, o, &pos) == SN_OK);        \
    CHECK(sn_scan_##TN(at_end, n, o, &used) == SN_OK && used == n);         \
    memcpy(z, TEXT, n + 1);                                                 \
    CHECK(sn_parse_##TN##_z(z, o) == SN_OK);                                \
    CHECK(sn_parse_##TN##_base_z(z, 10u, o) == SN_OK);                      \
    CHECK(sn_parse_##TN##_range_z(z, *o, *o, o) == SN_OK);                  \
    CHECK(sn_parse_##TN##_ex_z(z, 10u, 7u, o, &pos) == SN_OK);              \
} while (0)

static volatile sig_atomic_t g_signals, g_signal_bad;
static void on_alarm(int sig)
{
    sn_i32 v = 0;
    (void)sig;
    if (sn_parse_i32_z("-2147483648", &v) != SN_OK || v != (sn_i32)(-2147483647 - 1)) g_signal_bad = 1;
    ++g_signals;
}

int main(void)
{
    char *o_lo, *empty, *big;
    size_t k, len, sizes[] = { 1, 1024, 65536, 1u << 22 };
    sn_u32 u = 7; sn_i32 v = 7; size_t used = 7, pos = 7;

    arena(&lo_edge, &hi_edge);
    arena(&o_lo, &o_hi);

    GUARD(i8, sn_i8, "-128");  GUARD(u8, sn_u8, "255");
    GUARD(i16, sn_i16, "-32768"); GUARD(u16, sn_u16, "65535");
    GUARD(i32, sn_i32, "-2147483648"); GUARD(u32, sn_u32, "4294967295");
#ifdef SN_HAVE_64
    GUARD(i64, sn_i64, "-9223372036854775808"); GUARD(u64, sn_u64, "18446744073709551615");
#endif

    /* a zero-length slice that points at unreadable memory is never touched */
    empty = hi_edge;
    CHECK(sn_parse_u32(empty, 0, &u) == SN_ERR_EMPTY && u == 7);
    CHECK(sn_parse_i32(empty, 0, &v) == SN_ERR_EMPTY && v == 7);
    CHECK(sn_parse_u32_ex(empty, 0, 10u, 7u, &u, &pos) == SN_ERR_EMPTY && pos == 7);
    CHECK(sn_scan_u32(empty, 0, &u, &used) == SN_ERR_EMPTY && used == 7);
    CHECK(sn_parse_u32(NULL, 0, &u) == SN_ERR_EMPTY);
    /* argument errors are decided before any byte is read */
    CHECK(sn_parse_u32(empty, 5, NULL) == SN_ERR_ARG);
    CHECK(sn_parse_u32_base(empty, 5, 1u, &u) == SN_ERR_ARG);
    CHECK(sn_parse_u32_base(empty, 5, 37u, &u) == SN_ERR_ARG);
    CHECK(sn_parse_u32_base_z(empty, 0u, &u) == SN_ERR_ARG);
    CHECK(sn_parse_u32_ex(empty, 5, 10u, 8u, &u, NULL) == SN_ERR_ARG);
    CHECK(sn_parse_u32_range(empty, 5, 2, 1, &u) == SN_ERR_ARG);
    CHECK(sn_parse_u32(NULL, 1, &u) == SN_ERR_ARG);
    CHECK(sn_parse_u32_z(NULL, &u) == SN_ERR_ARG);
    CHECK(sn_parse_u32_ex_z(NULL, 10u, 0u, &u, NULL) == SN_ERR_ARG);
    CHECK(sn_scan_u32(empty, 5, &u, NULL) == SN_ERR_ARG);
    CHECK(u == 7);

    /* huge inputs: no recursion, no hidden length limit, no counter wrap */
    for (k = 0; k < sizeof sizes / sizeof sizes[0]; ++k) {
        len = sizes[k];
        big = (char *)malloc(len + 2);
        if (big == NULL) { fprintf(stderr, "out of memory\n"); return 2; }
        memset(big, '0', len); big[len] = '7'; big[len + 1] = '\0';
        CHECK(sn_parse_u32(big, len + 1, &u) == SN_OK && u == 7);
        CHECK(sn_parse_u32_z(big, &u) == SN_OK && u == 7);
        memset(big, '9', len + 1);
        CHECK(sn_parse_u32_z(big, &u) == (len + 1 > 9 ? SN_ERR_RANGE : SN_OK));
        CHECK(sn_parse_i32(big, len + 1, &v) == (len + 1 > 9 ? SN_ERR_RANGE : SN_OK));
        big[len] = 'x';
        CHECK(sn_parse_u32_z(big, &u) == SN_ERR_SYNTAX);
        CHECK(sn_parse_u32_ex(big, len + 1, 10u, 0u, &u, &pos) == SN_ERR_SYNTAX && pos == len);
        free(big);
    }

    /* reentrancy: parse in a signal handler while the main flow parses */
    {
        struct itimerval it, off;
        unsigned long i;
        memset(&it, 0, sizeof it); memset(&off, 0, sizeof off);
        it.it_interval.tv_usec = 200; it.it_value.tv_usec = 200;
        CHECK(signal(SIGALRM, on_alarm) != SIG_ERR);
        CHECK(setitimer(ITIMER_REAL, &it, NULL) == 0);
        for (i = 0; i < 200000000ul && g_signals < 200; ++i)
            if (sn_parse_u32_z("4294967295", &u) != SN_OK || u != 4294967295u) { CHECK(0); break; }
        setitimer(ITIMER_REAL, &off, NULL);
        CHECK(g_signals > 0 && !g_signal_bad);
    }

    printf("stress_memory: %lu checks, %lu failures\n", g_checks, g_fails);
    return g_fails != 0;
}
