/* SPDX-License-Identifier: MIT */
/* Extern-linkage wrappers around strictnum.h for language bindings; see
 * strictnum_ffi.h. This file is the only place the header's functions are
 * given external linkage. */
#define STRICTNUM_FFI_BUILD 1
#include "strictnum.h"
#include "strictnum_ffi.h"

#ifndef SN_HAVE_64
#  error "strictnum_ffi requires the 64-bit API (do not define STRICTNUM_NO_64)"
#endif

unsigned sn_ffi_version(void)
{
    return (unsigned)STRICTNUM_VERSION_MAJOR * 10000u +
           (unsigned)STRICTNUM_VERSION_MINOR * 100u +
           (unsigned)STRICTNUM_VERSION_PATCH;
}

const char *sn_ffi_status_string(int status)
{
    /* Not a cast of an arbitrary int to the enum type: map known values. */
    if (status == (int)SN_OK)         return sn_status_string(SN_OK);
    if (status == (int)SN_ERR_EMPTY)  return sn_status_string(SN_ERR_EMPTY);
    if (status == (int)SN_ERR_SYNTAX) return sn_status_string(SN_ERR_SYNTAX);
    if (status == (int)SN_ERR_RANGE)  return sn_status_string(SN_ERR_RANGE);
    if (status == (int)SN_ERR_ARG)    return sn_status_string(SN_ERR_ARG);
    return "unknown status";
}

#define SN_FFI_DEFINE(TN, T)                                                        \
    int sn_ffi_parse_##TN(const char *s, size_t n, unsigned base, T *out)           \
    { return (int)sn_parse_##TN##_base(s, n, base, out); }                          \
    int sn_ffi_parse_##TN##_z(const char *s, unsigned base, T *out)                 \
    { return (int)sn_parse_##TN##_base_z(s, base, out); }

SN_FFI_DEFINE(i8, int8_t)
SN_FFI_DEFINE(i16, int16_t)
SN_FFI_DEFINE(i32, int32_t)
SN_FFI_DEFINE(i64, int64_t)
SN_FFI_DEFINE(u8, uint8_t)
SN_FFI_DEFINE(u16, uint16_t)
SN_FFI_DEFINE(u32, uint32_t)
SN_FFI_DEFINE(u64, uint64_t)
