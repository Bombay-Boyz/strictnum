/* Translation unit that uses every public entry point once, so analyzers and
 * strict-warning profiles see all of strictnum.h. Not a behavioural test. */
#include "strictnum.h"

/* One call to every additive entry point of a fixed-width type. */
#define SN_TU_USE_EXTRAS(TN, T)                                                  \
    do {                                                                         \
        T ex_v = 0;                                                              \
        size_t ex_pos = 0, ex_used = 0;                                          \
        bad += sn_parse_##TN##_range("1", 1u, 0, 9, &ex_v) != SN_OK;             \
        bad += sn_parse_##TN##_base_range("1", 1u, 16u, 0, 9, &ex_v) != SN_OK;   \
        bad += sn_parse_##TN##_range_z("1", 0, 9, &ex_v) != SN_OK;               \
        bad += sn_parse_##TN##_base_range_z("1", 16u, 0, 9, &ex_v) != SN_OK;     \
        bad += sn_parse_##TN##_ex("1", 1u, 16u, SN_F_ALLOW_PLUS, &ex_v, &ex_pos) != SN_OK; \
        bad += sn_parse_##TN##_ex_z("1", 16u, SN_F_TRIM_SPACE, &ex_v, &ex_pos) != SN_OK;   \
        bad += sn_scan_##TN("1", 1u, &ex_v, &ex_used) != SN_OK;                  \
        bad += sn_scan_##TN##_base("1", 1u, 16u, &ex_v, &ex_used) != SN_OK;      \
    } while (0)

/* One call to every platform-type entry point. */
#define SN_TU_USE_NATIVE(TN, T)                                                  \
    do {                                                                         \
        T nv = 0;                                                                \
        bad += sn_parse_##TN("1", 1u, &nv) != SN_OK;                             \
        bad += sn_parse_##TN##_base("1", 1u, 16u, &nv) != SN_OK;                 \
        bad += sn_parse_##TN##_z("1", &nv) != SN_OK;                             \
        bad += sn_parse_##TN##_base_z("1", 16u, &nv) != SN_OK;                   \
    } while (0)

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
    SN_TU_USE_EXTRAS(i8, sn_i8);
    SN_TU_USE_EXTRAS(i16, sn_i16);
    SN_TU_USE_EXTRAS(i32, sn_i32);
    SN_TU_USE_EXTRAS(u8, sn_u8);
    SN_TU_USE_EXTRAS(u16, sn_u16);
    SN_TU_USE_EXTRAS(u32, sn_u32);
#ifdef SN_HAVE_64
    SN_TU_USE_EXTRAS(i64, sn_i64);
    SN_TU_USE_EXTRAS(u64, sn_u64);
#endif
    SN_TU_USE_NATIVE(size, size_t);
    SN_TU_USE_NATIVE(uint, unsigned int);
    SN_TU_USE_NATIVE(ulong, unsigned long);
    SN_TU_USE_NATIVE(int, int);
    SN_TU_USE_NATIVE(long, long);
#if defined(__cplusplus) && !defined(STRICTNUM_NO_OVERLOADS)
    {
        sn_u16 ov = 0;
        bad += sn_parse("1", 1u, &ov) != SN_OK;
        bad += sn_parse("1", 1u, 16u, &ov) != SN_OK;
        bad += sn_parse_z("1", &ov) != SN_OK;
        bad += sn_parse_z("1", 16u, &ov) != SN_OK;
    }
#endif
#if !defined(__cplusplus) && defined(SN_PARSE)
    {
        sn_u16 gv = 0;
        bad += SN_PARSE("1", 1u, &gv) != SN_OK;
        bad += SN_PARSE_Z("1", &gv) != SN_OK;
    }
#endif
    {
        volatile char first = sn_status_string(SN_ERR_ARG)[0];
        bad += first != 'i';
    }
    return bad;
}
