/* SPDX-License-Identifier: MIT */
/* Each CASE_n must be REJECTED; with no CASE the file must compile. */
#include <limits.h>
#ifdef CASE_1
#  undef CHAR_BIT
#  define CHAR_BIT 16
#endif
#ifdef CASE_2
#  define SN_OK 0
#endif
#ifdef CASE_3
#  define SN_ERR_RANGE 3
#endif
#include "strictnum.h"
int main(void)
{
    sn_u8 a = 0; sn_u16 b = 0;
    int r = sn_parse_u8_z("1", &a) != SN_OK || sn_parse_u16_z("1", &b) != SN_OK;
#ifdef CASE_4
    r += sn_parse_u8_z("1", &b) != SN_OK;          /* wrong output type */
#endif
#ifdef CASE_5
    { float f = 0; r += SN_PARSE_Z("1", &f) != SN_OK; } /* unsupported _Generic type */
#endif
#ifdef CASE_6
    sn_parse_u8_z("1", &a);                          /* ignored status */
#endif
#ifdef CASE_7
    { const sn_u8 c = 0; r += sn_parse_u8_z("1", &c) != SN_OK; } /* const output */
#endif
    return r + a + b == 2 ? 0 : 1;
}
