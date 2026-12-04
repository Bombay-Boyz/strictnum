/* Translation unit that uses every public entry point once, so analyzers and
 * strict-warning profiles see all of strictnum.h. Not a behavioural test. */
#include "strictnum.h"

int main(void)
{
    sn_i8 a = 0;
    sn_i16 b = 0;
    sn_i32 c = 0;
    sn_u8 d = 0;
    sn_u16 e = 0;
    sn_u32 f = 0;
    int bad = 0;
#ifdef SN_HAVE_64
    sn_i64 g = 0;
    sn_u64 h = 0;
    bad += sn_parse_i64("1", 1u, &g) != SN_OK;
    bad += sn_parse_i64_base("1", 1u, 16u, &g) != SN_OK;
    bad += sn_parse_i64_z("1", &g) != SN_OK;
    bad += sn_parse_i64_base_z("1", 16u, &g) != SN_OK;
    bad += sn_parse_u64("1", 1u, &h) != SN_OK;
    bad += sn_parse_u64_base("1", 1u, 16u, &h) != SN_OK;
    bad += sn_parse_u64_z("1", &h) != SN_OK;
    bad += sn_parse_u64_base_z("1", 16u, &h) != SN_OK;
#endif
    bad += sn_parse_i8("1", 1u, &a) != SN_OK;
    bad += sn_parse_i8_base("1", 1u, 16u, &a) != SN_OK;
    bad += sn_parse_i8_z("-1", &a) != SN_OK;
    bad += sn_parse_i8_base_z("-1", 16u, &a) != SN_OK;
    bad += sn_parse_i16("1", 1u, &b) != SN_OK;
    bad += sn_parse_i16_base("1", 1u, 16u, &b) != SN_OK;
    bad += sn_parse_i16_z("-1", &b) != SN_OK;
    bad += sn_parse_i16_base_z("-1", 16u, &b) != SN_OK;
    bad += sn_parse_i32("1", 1u, &c) != SN_OK;
    bad += sn_parse_i32_base("1", 1u, 16u, &c) != SN_OK;
    bad += sn_parse_i32_z("-1", &c) != SN_OK;
    bad += sn_parse_i32_base_z("-1", 16u, &c) != SN_OK;
    bad += sn_parse_u8("1", 1u, &d) != SN_OK;
    bad += sn_parse_u8_base("1", 1u, 16u, &d) != SN_OK;
    bad += sn_parse_u8_z("1", &d) != SN_OK;
    bad += sn_parse_u8_base_z("1", 16u, &d) != SN_OK;
    bad += sn_parse_u16("1", 1u, &e) != SN_OK;
    bad += sn_parse_u16_base("1", 1u, 16u, &e) != SN_OK;
    bad += sn_parse_u16_z("1", &e) != SN_OK;
    bad += sn_parse_u16_base_z("1", 16u, &e) != SN_OK;
    bad += sn_parse_u32("1", 1u, &f) != SN_OK;
    bad += sn_parse_u32_base("1", 1u, 16u, &f) != SN_OK;
    bad += sn_parse_u32_z("1", &f) != SN_OK;
    bad += sn_parse_u32_base_z("1", 16u, &f) != SN_OK;
    {
        volatile char first = sn_status_string(SN_ERR_ARG)[0];
        bad += first != 'i';
    }
    return bad;
}
