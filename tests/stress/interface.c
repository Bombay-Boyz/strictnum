/* SPDX-License-Identifier: MIT */
/* Preprocessor and interface guarantees. Compiled as C and C++. */
/* Macros that popular platform headers define must not break the header. */
#define min(a, b) ((a) < (b) ? (a) : (b))
#define max(a, b) ((a) > (b) ? (a) : (b))
#define small char
#define near
#define far
#define IN
#define OUT
#include "strictnum.h"
#include "strictnum.h" /* double inclusion */
#include <stdio.h>
#include <string.h>

#if defined(SN_DETAIL_CAST) || defined(SN_DETAIL_FN) || defined(SN_DETAIL_MAKE_SIGNED) || \
    defined(SN_DETAIL_U8_MAX) || defined(SN_DETAIL_F_ALL) || defined(SN_DETAIL_DEFINE_RANGE)
#  error "private macro leaked out of strictnum.h"
#endif

static int fails;
#define CHECK(c) do { if (!(c)) { ++fails; fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); } } while (0)

int main(void)
{
    sn_u8 a[3];
    const char *p[3];
    int i = 0, j = 0;
    unsigned k;
    a[0] = a[1] = a[2] = 0;
    p[0] = "1"; p[1] = "2"; p[2] = "3";
    CHECK(sn_parse_u8_z(p[j++], &a[i++]) == SN_OK);
    CHECK(i == 1 && j == 1 && a[0] == 1 && a[1] == 0);
#ifdef SN_PARSE
    CHECK(SN_PARSE_Z(p[j++], &a[i++]) == SN_OK); /* evaluated exactly once */
    CHECK(i == 2 && j == 2 && a[1] == 2);
    CHECK(SN_PARSE(p[j++], 1u, &a[i++]) == SN_OK);
    CHECK(i == 3 && j == 3 && a[2] == 3);
#endif
#if defined(__cplusplus) && !defined(STRICTNUM_NO_OVERLOADS)
    CHECK(sn_parse_z("200", &a[0]) == SN_OK && a[0] == 200);
    CHECK(sn_parse("ff", 2u, 16u, &a[0]) == SN_OK && a[0] == 255);
#endif
    CHECK(SN_OK == 0 && SN_ERR_EMPTY == 1 && SN_ERR_SYNTAX == 2 && SN_ERR_RANGE == 3 && SN_ERR_ARG == 4);
    /* 0..7 is the value range of the enum in C++, so these casts are defined */
    for (k = 0; k < 8u; ++k) {
        const char *m = sn_status_string((sn_status)k);
        CHECK(m != NULL && *m != '\0');
        CHECK((k > 4u) == (strcmp(m, "unknown status") == 0));
    }
    CHECK(sizeof(sn_i8) == 1 && sizeof(sn_i16) == 2 && sizeof(sn_i32) == 4);
#ifdef SN_HAVE_64
    CHECK(sizeof(sn_i64) == 8 && sizeof(sn_u64) == 8);
#endif
    printf("interface: %d failures\n", fails);
    return fails != 0;
}
