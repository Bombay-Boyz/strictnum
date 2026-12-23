/* SPDX-License-Identifier: MIT */
/* strictnum_ffi.h -- optional extern-linkage entry points for language
 * bindings (Python ctypes/cffi, Rust bindgen, Go cgo, ...).
 *
 * strictnum.h itself has internal linkage by design (there is no ABI), so its
 * functions cannot be called from a shared library or through a foreign
 * function interface. This small companion compiles them once into a library
 * with a stable C ABI. C and C++ programs should keep including strictnum.h
 * directly; they do not need this file.
 *
 * Build it with CMake (-DSTRICTNUM_BUILD_FFI=ON) or compile ffi/strictnum_ffi.c
 * yourself with -I<dir containing strictnum.h>. Requires <stdint.h>.
 *
 * Every function returns an int that is one of the sn_status values
 * (0 ok, 1 empty, 2 syntax, 3 range, 4 argument) and follows the same contract
 * as the header function of the corresponding name: *out is written only on 0.
 *   sn_ffi_parse_<T>(s, n, base, &out)   explicit length, base 2..36
 *   sn_ffi_parse_<T>_z(s, base, &out)    NUL-terminated, base 2..36
 * <T> is i8 i16 i32 i64 u8 u16 u32 u64.
 */
#ifndef STRICTNUM_FFI_H
#define STRICTNUM_FFI_H

#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32) && defined(STRICTNUM_FFI_SHARED)
#  ifdef STRICTNUM_FFI_BUILD
#    define STRICTNUM_FFI_API __declspec(dllexport)
#  else
#    define STRICTNUM_FFI_API __declspec(dllimport)
#  endif
#elif defined(__GNUC__) || defined(__clang__)
#  define STRICTNUM_FFI_API __attribute__((visibility("default")))
#else
#  define STRICTNUM_FFI_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Version of strictnum this library was built from, as major*10000 +
 * minor*100 + patch. */
STRICTNUM_FFI_API unsigned sn_ffi_version(void);

/* Static, never-NULL description of a status value (any int is accepted). */
STRICTNUM_FFI_API const char *sn_ffi_status_string(int status);

STRICTNUM_FFI_API int sn_ffi_parse_i8(const char *s, size_t n, unsigned base, int8_t *out);
STRICTNUM_FFI_API int sn_ffi_parse_i16(const char *s, size_t n, unsigned base, int16_t *out);
STRICTNUM_FFI_API int sn_ffi_parse_i32(const char *s, size_t n, unsigned base, int32_t *out);
STRICTNUM_FFI_API int sn_ffi_parse_i64(const char *s, size_t n, unsigned base, int64_t *out);
STRICTNUM_FFI_API int sn_ffi_parse_u8(const char *s, size_t n, unsigned base, uint8_t *out);
STRICTNUM_FFI_API int sn_ffi_parse_u16(const char *s, size_t n, unsigned base, uint16_t *out);
STRICTNUM_FFI_API int sn_ffi_parse_u32(const char *s, size_t n, unsigned base, uint32_t *out);
STRICTNUM_FFI_API int sn_ffi_parse_u64(const char *s, size_t n, unsigned base, uint64_t *out);

STRICTNUM_FFI_API int sn_ffi_parse_i8_z(const char *s, unsigned base, int8_t *out);
STRICTNUM_FFI_API int sn_ffi_parse_i16_z(const char *s, unsigned base, int16_t *out);
STRICTNUM_FFI_API int sn_ffi_parse_i32_z(const char *s, unsigned base, int32_t *out);
STRICTNUM_FFI_API int sn_ffi_parse_i64_z(const char *s, unsigned base, int64_t *out);
STRICTNUM_FFI_API int sn_ffi_parse_u8_z(const char *s, unsigned base, uint8_t *out);
STRICTNUM_FFI_API int sn_ffi_parse_u16_z(const char *s, unsigned base, uint16_t *out);
STRICTNUM_FFI_API int sn_ffi_parse_u32_z(const char *s, unsigned base, uint32_t *out);
STRICTNUM_FFI_API int sn_ffi_parse_u64_z(const char *s, unsigned base, uint64_t *out);

#ifdef __cplusplus
}
#endif

#endif /* STRICTNUM_FFI_H */
