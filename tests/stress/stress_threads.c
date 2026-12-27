/* SPDX-License-Identifier: MIT */
/* Concurrency stress: many threads hammer shared READ-ONLY inputs, each with
 * its own outputs. Run under ThreadSanitizer and Helgrind by run_stress.sh.
 * Usage: stress_threads [rounds] */
#define _POSIX_C_SOURCE 200809L
#include "strictnum.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NTHREADS 16
static const char *const in[] = {
    "", "-", "0", "-0", "007", "127", "-128", "128", "65535", "65536", "2147483647",
    "-2147483649", "4294967295", "18446744073709551615", "18446744073709551616",
    "-9223372036854775808", "12x", " 12", "+5", "zz", "FF", "99999999999999999999x" };
#define NIN (sizeof in / sizeof in[0])

typedef struct { sn_status a, b, c; sn_i32 i; sn_u32 u; sn_u8 s; size_t used; } result;
static result expect[NIN][3];
static int rounds = 3000;
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static int go;

static result run(size_t k, unsigned base)
{
    result r;
    memset(&r, 0, sizeof r);
    r.a = sn_parse_i32_base_z(in[k], base, &r.i);
    r.b = sn_parse_u32_ex(in[k], strlen(in[k]), base, 7u, &r.u, NULL);
    r.c = sn_scan_u8_base(in[k], strlen(in[k]), base, &r.s, &r.used);
    return r;
}

static void *worker(void *arg)
{
    static const unsigned bases[3] = { 10u, 16u, 36u };
    unsigned long bad = 0, id = (unsigned long)(size_t)arg;
    int n;
    size_t k;
    pthread_mutex_lock(&mu);
    while (!go) pthread_cond_wait(&cv, &mu); /* maximise overlap */
    pthread_mutex_unlock(&mu);
    for (n = 0; n < rounds; ++n)
        for (k = 0; k < NIN; ++k) {
            size_t j = (k + id) % NIN;
            int b = (int)((n + id) % 3);
            result r = run(j, bases[b]), *e = &expect[j][b];
            if (r.a != e->a || r.b != e->b || r.c != e->c || r.i != e->i ||
                r.u != e->u || r.s != e->s || r.used != e->used) ++bad;
            if (strcmp(sn_status_string(r.a), sn_status_string(e->a)) != 0) ++bad;
        }
    return (void *)(size_t)bad;
}

int main(int argc, char **argv)
{
    pthread_t t[NTHREADS];
    unsigned long bad = 0;
    size_t k;
    int i;
    if (argc > 1) rounds = atoi(argv[1]);
    for (k = 0; k < NIN; ++k) {
        expect[k][0] = run(k, 10u); expect[k][1] = run(k, 16u); expect[k][2] = run(k, 36u);
    }
    for (i = 0; i < NTHREADS; ++i)
        if (pthread_create(&t[i], NULL, worker, (void *)(size_t)i) != 0) return 2;
    pthread_mutex_lock(&mu); go = 1; pthread_cond_broadcast(&cv); pthread_mutex_unlock(&mu);
    for (i = 0; i < NTHREADS; ++i) {
        void *res = NULL;
        if (pthread_join(t[i], &res) != 0) return 2;
        bad += (unsigned long)(size_t)res;
    }
    printf("stress_threads: %d threads x %d rounds, %lu mismatches\n", NTHREADS, rounds, bad);
    return bad != 0;
}
