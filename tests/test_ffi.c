/* SPDX-License-Identifier: MIT */
/* The FFI wrappers must agree with the header on every status and value, and
 * must be callable as ordinary external functions (this file does NOT include
 * strictnum.h: it sees only the FFI header, as a binding would). */
#include <stdio.h>
#include <string.h>

#include "strictnum_ffi.h"
#include "support.h"

int main(void)
{
    int8_t i8 = 0;
    uint16_t u16 = 0;
    int64_t i64 = 0;
    uint64_t u64 = 0;
    uint32_t u32 = 7;

    CHECK(sn_ffi_version() >= 10000u);
    CHECK(strcmp(sn_ffi_status_string(0), "ok") == 0);
    CHECK(strcmp(sn_ffi_status_string(3), "number out of range") == 0);
    CHECK(strcmp(sn_ffi_status_string(-1), "unknown status") == 0);
    CHECK(strcmp(sn_ffi_status_string(99), "unknown status") == 0);

    CHECK(sn_ffi_parse_i8("-128", 4u, 10u, &i8) == 0 && i8 == -128);
    CHECK(sn_ffi_parse_i8("-129", 4u, 10u, &i8) == 3 && i8 == -128);
    CHECK(sn_ffi_parse_u16("ffff", 4u, 16u, &u16) == 0 && u16 == 65535u);
    CHECK(sn_ffi_parse_u16("10000", 5u, 16u, &u16) == 3);
    CHECK(sn_ffi_parse_u16_z("65535", 10u, &u16) == 0 && u16 == 65535u);
    CHECK(sn_ffi_parse_i64_z("-9223372036854775808", 10u, &i64) == 0);
    CHECK(i64 < 0 && (uint64_t)i64 == (uint64_t)1 << 63);
    CHECK(sn_ffi_parse_i64_z("-9223372036854775809", 10u, &i64) == 3);
    CHECK(sn_ffi_parse_u64_z("18446744073709551615", 10u, &u64) == 0 && u64 == (uint64_t)~(uint64_t)0);
    CHECK(sn_ffi_parse_u64_z("18446744073709551616", 10u, &u64) == 3);
    CHECK(sn_ffi_parse_u32("", 0u, 10u, &u32) == 1 && u32 == 7u);
    CHECK(sn_ffi_parse_u32(NULL, 0u, 10u, &u32) == 1);
    CHECK(sn_ffi_parse_u32(NULL, 1u, 10u, &u32) == 4);
    CHECK(sn_ffi_parse_u32_z(NULL, 10u, &u32) == 4);
    CHECK(sn_ffi_parse_u32("12x", 3u, 10u, &u32) == 2 && u32 == 7u);
    CHECK(sn_ffi_parse_u32("1", 1u, 1u, &u32) == 4);
    CHECK(sn_ffi_parse_u32("1", 1u, 37u, &u32) == 4);
    CHECK(sn_ffi_parse_u32("1", 1u, 10u, NULL) == 4);
    CHECK(sn_ffi_parse_u32("1\0" "2", 3u, 10u, &u32) == 2);   /* embedded NUL */
    CHECK(sn_ffi_parse_u32("zz", 2u, 36u, &u32) == 0 && u32 == 1295u);

    printf("ffi: %lu checks, %lu failures\n", g_checks, g_fails);
    return g_fails == 0 ? 0 : 1;
}
