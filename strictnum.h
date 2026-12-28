/* SPDX-License-Identifier: MIT */
/* strictnum.h -- strict, portable integer parsing for C and C++.
 *
 * Version 1.0.2
 * Project: strictnum; public single-header API: strictnum.h.
 *
 * Drop this one file into your project and #include it. No build system,
 * no library to link, no configuration needed.
 *
 *     #include "strictnum.h"
 *
 *     sn_u16 port;
 *     if (sn_parse_u16_z("8080", &port) == SN_OK) { ... }
 *
 * WHAT "STRICT" MEANS
 *   - The WHOLE input must be a number. "12abc", " 12", "12 " are errors.
 *   - Only an optional leading '-' (signed types only) followed by digits.
 *     No '+', no whitespace, no "0x"/"0b"/"0" prefixes, no digit separators.
 *   - Leading zeros are digits: "007" is 7 and "08" is 8 (never octal).
 *   - Signed parsers accept "-0" (the value is 0).
 *   - Unsigned parsers reject '-' entirely (even "-0"); they never wrap.
 *   - Out-of-range values are errors, never clamped.
 *   - Locale independent: <ctype.h>, <errno.h> and <locale.h> are not used.
 *   - On any error the output variable is left untouched.
 *   - If an input has BOTH a syntax problem and an out-of-range magnitude,
 *     the syntax error is reported ("99999999999999999999x" -> SN_ERR_SYNTAX).
 *
 * PORTABILITY
 *   The source is written in the common subset of C89 and C++98 and is
 *   also valid C99/C11/C17/C23 and C++11..C++23. "Subset" describes the
 *   language features used; it is NOT a claim that every historical compiler
 *   or toolchain is supported. The supported and tested configurations are
 *   listed in docs/portability.md; anything not listed there is unverified.
 *   Uses <stddef.h> and <limits.h>, plus <stdint.h> when available. Does not
 *   depend on signed bitwise representation, the size of `long`, byte order,
 *   or ASCII letter ordering. Signed result construction does not perform
 *   signed overflow.
 *
 *   Requirements (violations are compile-time errors, never silent):
 *     - CHAR_BIT == 8;
 *     - exact-width 8-, 16- and 32-bit integer types (from <stdint.h> or
 *       derived from <limits.h>); fallback signed types must provide the
 *       exact numeric ranges required by the fixed-width API.
 *   The 64-bit API is optional; see SN_HAVE_64 below.
 *
 * CONFIGURATION (define before including)
 *   STRICTNUM_NO_STDINT       Do not use <stdint.h>; derive the fixed-width
 *                             types from <limits.h> instead (C89 compilers).
 *   STRICTNUM_USE_LONG_LONG   With STRICTNUM_NO_STDINT: use `long long` for
 *                             the 64-bit types (a common C89 extension).
 *   STRICTNUM_NO_64           Omit the 64-bit functions entirely.
 *   STRICTNUM_NO_NODISCARD    Do not mark the parsers as must-use (SN_NODISCARD).
 *   STRICTNUM_NO_OVERLOADS    C++: do not define the sn_parse() overload set.
 *   STRICTNUM_NO_GENERIC      C11: do not define the SN_PARSE()/SN_PARSE_Z()
 *                             _Generic macros.
 *   STRICTNUM_INLINE          Keyword/attribute to use after `static` on
 *                             compilers that are not recognised (default: the
 *                             detected spelling, or plain `static`).
 *
 * EXTRAS (all additive; the plain parsers above keep their strict contract)
 *   sn_parse_<T>[_base][_z]        whole-input parsers (the core API)
 *   sn_parse_<T>[_base]_range[_z]  as above, plus an inclusive [lo, hi] bound
 *   sn_parse_<N>[_base][_z]        platform types: size, uint, ulong, int, long
 *   sn_parse_<T>_ex[_z]            flags (SN_F_*) and error position
 *   sn_scan_<T>[_base]             parse a number at the START of a buffer and
 *                                  report how many bytes it used
 *   sn_parse(), sn_parse_z()       C++ overloads;  SN_PARSE(), SN_PARSE_Z()  C11
 *
 * FEATURE MACROS (defined by this header)
 *   SN_HAS_STDINT             1 if <stdint.h> is used, otherwise 0.
 *   SN_HAS_STDINT_32          1 if exact 8/16/32-bit stdint types are used.
 *   SN_HAS_STDINT_64          1 if <stdint.h> provides exact 64-bit types;
 *                             independent of STRICTNUM_NO_64.
 *   SN_HAVE_64                Defined if the 64-bit parser API is available.
 *
 * LICENSE: MIT. See the end of this file.
 */
/* The version macros are defined BEFORE the include guard on purpose: if two
 * different copies of this header end up in one translation unit (for example
 * a vendored copy and an installed one), the compiler reports a macro
 * redefinition instead of silently using whichever copy came first. Identical
 * copies redefine the macros identically, which is allowed. */
#define STRICTNUM_VERSION_MAJOR 1
#define STRICTNUM_VERSION_MINOR 0
#define STRICTNUM_VERSION_PATCH 2

#ifndef STRICTNUM_H
#define STRICTNUM_H

#include <stddef.h>
#include <limits.h>

/* Supported-platform contract: the parser reads `char` bytes and requires
 * exact 8-bit types. Fail with a precise message rather than a confusing
 * downstream error on a platform where that cannot hold. */
#if CHAR_BIT != 8
#  error "strictnum: requires CHAR_BIT == 8 (see docs/portability.md)"
#endif

/* The public status names are plain enumerators. If other code has already
 * defined any of them as a macro, the enumerator list below would be
 * rewritten silently; stop with a clear message instead. */
#if defined(SN_OK) || defined(SN_ERR_EMPTY) || defined(SN_ERR_SYNTAX) || \
    defined(SN_ERR_RANGE) || defined(SN_ERR_ARG)
#  error "strictnum: SN_OK / SN_ERR_* are already defined as macros (see docs/stability.md, 'Names')"
#endif

/* ------------------------------------------------------------------------
 * Compiler glue
 * --------------------------------------------------------------------- */

#ifdef __cplusplus
#  define SN_DETAIL_CAST(T, x) static_cast<T>(x)
#else
#  define SN_DETAIL_CAST(T, x) ((T)(x))
#endif

/* Private linkage policy: every definition has internal linkage.  Avoid an
 * unused attribute here: Clang diagnoses calling functions marked unused
 * under -Wused-but-marked-unused.  The GNU inline spelling is used for the
 * C89 extension path where available. STRICTNUM_INLINE lets a user on an
 * unrecognised compiler supply the right keyword (for example `__inline`). */
#if defined(STRICTNUM_INLINE)
#  define SN_DETAIL_FN static STRICTNUM_INLINE
#elif defined(__cplusplus) || (defined(__STDC_VERSION__) && __STDC_VERSION__ >= 199901L)
#  define SN_DETAIL_FN static inline
#elif defined(__GNUC__) || defined(__clang__)
#  define SN_DETAIL_FN static __inline__
#elif defined(_MSC_VER)
#  define SN_DETAIL_FN static __inline
#else
#  define SN_DETAIL_FN static
#endif

/* SN_NODISCARD marks a parser's status as must-use, so that ignoring it (and
 * silently keeping a default value) draws a compiler warning. Define
 * STRICTNUM_NO_NODISCARD to turn it off. It is written first in each
 * declaration. */
#if defined(STRICTNUM_NO_NODISCARD)
#  define SN_NODISCARD
#elif defined(__cplusplus) && __cplusplus >= 201703L
#  define SN_NODISCARD [[nodiscard]]
#elif !defined(__cplusplus) && defined(__STDC_VERSION__) && __STDC_VERSION__ >= 202311L
#  define SN_NODISCARD [[nodiscard]]
#elif defined(__GNUC__) || defined(__clang__)
#  define SN_NODISCARD __attribute__((warn_unused_result))
#elif defined(_MSC_VER) && _MSC_VER >= 1700
#  include <sal.h>
#  define SN_NODISCARD _Check_return_
#else
#  define SN_NODISCARD
#endif

/* ------------------------------------------------------------------------
 * Fixed-width types
 * --------------------------------------------------------------------- */

#if defined(STRICTNUM_NO_STDINT)
#  define SN_HAS_STDINT 0
#elif defined(__has_include)
#  if __has_include(<stdint.h>)
#    define SN_HAS_STDINT 1
#  else
#    define SN_HAS_STDINT 0
#  endif
#elif defined(_MSC_VER) && _MSC_VER >= 1600
#  define SN_HAS_STDINT 1
#elif defined(__GNUC__) && \
      ((__GNUC__ > 4) || (__GNUC__ == 4 && __GNUC_MINOR__ >= 5))
#  define SN_HAS_STDINT 1
#elif defined(__STDC_VERSION__) && __STDC_VERSION__ >= 199901L
#  define SN_HAS_STDINT 1
#elif defined(__cplusplus) && __cplusplus >= 201103L
#  define SN_HAS_STDINT 1
#else
#  define SN_HAS_STDINT 0
#endif

#if SN_HAS_STDINT
#  include <stdint.h>
#  if defined(INT8_MAX) && defined(UINT8_MAX) && \
      defined(INT16_MAX) && defined(UINT16_MAX) && \
      defined(INT32_MAX) && defined(UINT32_MAX)
#    define SN_DETAIL_STDINT_8_32 1
#    define SN_HAS_STDINT_32 1
#  else
#    define SN_DETAIL_STDINT_8_32 0
#    define SN_HAS_STDINT_32 0
#  endif
#  if defined(INT64_MAX) && defined(UINT64_MAX)
#    define SN_DETAIL_STDINT_64 1
#    define SN_HAS_STDINT_64 1
#  else
#    define SN_DETAIL_STDINT_64 0
#    define SN_HAS_STDINT_64 0
#  endif
#else
#  define SN_DETAIL_STDINT_8_32 0
#  define SN_DETAIL_STDINT_64 0
#  define SN_HAS_STDINT_32 0
#  define SN_HAS_STDINT_64 0
#endif

#if SN_DETAIL_STDINT_8_32
typedef int8_t   sn_i8;
typedef uint8_t  sn_u8;
typedef int16_t  sn_i16;
typedef uint16_t sn_u16;
typedef int32_t  sn_i32;
typedef uint32_t sn_u32;
#else /* derive 8/16/32-bit types from <limits.h> */
#  if SCHAR_MIN == (-127 - 1) && SCHAR_MAX == 127 && UCHAR_MAX == 255
typedef signed char    sn_i8;
typedef unsigned char  sn_u8;
#  else
#    error "strictnum: cannot find exact 8-bit types"
#  endif

#  if SHRT_MIN == (-32767 - 1) && SHRT_MAX == 32767 && USHRT_MAX == 65535
typedef short          sn_i16;
typedef unsigned short sn_u16;
#  else
#    error "strictnum: cannot find exact 16-bit types"
#  endif

#  if INT_MIN == (-2147483647 - 1) && INT_MAX == 2147483647 && UINT_MAX == 4294967295U
typedef int            sn_i32;
typedef unsigned int   sn_u32;
#  elif LONG_MIN == (-2147483647L - 1L) && LONG_MAX == 2147483647L && ULONG_MAX == 4294967295UL
typedef long           sn_i32;
typedef unsigned long  sn_u32;
#  else
#    error "strictnum: cannot find exact 32-bit types"
#  endif
#endif

#ifndef STRICTNUM_NO_64
#  if SN_DETAIL_STDINT_64
typedef int64_t  sn_i64;
typedef uint64_t sn_u64;
#    define SN_HAVE_64 1
#  elif defined(STRICTNUM_USE_LONG_LONG)
/* `long long` is a C89 extension here: tell GCC and Clang that its use is
 * deliberate so that -Wpedantic/-Wlong-long do not fire inside this header. */
#    if defined(__GNUC__) || defined(__clang__)
#      pragma GCC diagnostic push
#      pragma GCC diagnostic ignored "-Wlong-long"
#    endif
     /* Nested conditionals, and no `LL` literal in any expression that is
      * evaluated: older GCC versions diagnose an `LL` constant in the
      * preprocessor (including the one inside the builtin __LONG_LONG_MAX__)
      * in C++98 mode even under the diagnostic pragma above, and tokens in a
      * skipped group are not expanded. 2^63-1 shifted right by 62 is 1. */
#    if defined(LLONG_MAX)
#      if ((LLONG_MAX >> 31) >> 31) == 1
#        define SN_DETAIL_LL_64 1
#      endif
#    elif !defined(__cplusplus) && defined(__LONG_LONG_MAX__)
#      if ((__LONG_LONG_MAX__ >> 31) >> 31) == 1
#        define SN_DETAIL_LL_64 1
#      endif
#    endif
#    ifdef SN_DETAIL_LL_64
#      if defined(__GNUC__) || defined(__clang__)
__extension__ typedef long long          sn_i64;
__extension__ typedef unsigned long long sn_u64;
#      else
typedef long long          sn_i64;
typedef unsigned long long sn_u64;
#      endif
#      define SN_HAVE_64 1
#      undef SN_DETAIL_LL_64
#    else
#      error "strictnum: long long is not a verified 64-bit type"
#    endif
#    if defined(__GNUC__) || defined(__clang__)
#      pragma GCC diagnostic pop
#    endif
#  elif LONG_MIN == (-LONG_MAX - 1L) && ((LONG_MAX >> 31) >> 31) == 1 && ((ULONG_MAX >> 31) >> 31) == 3
typedef long           sn_i64;
typedef unsigned long  sn_u64;
#    define SN_HAVE_64 1
#  endif
#endif /* !STRICTNUM_NO_64 */

/* Widest unsigned type used internally for accumulation. */
/* The accumulator must be at least as wide as the largest public type.
 * sn_u32 is sufficient when 64-bit APIs are disabled: the pre-multiply
 * limit check guarantees every performed intermediate fits in that type. */
#ifdef SN_HAVE_64
typedef sn_u64 strictnum_detail_umax;
#else
typedef sn_u32 strictnum_detail_umax;
#endif

/* Maximum values, built without relying on <stdint.h> limit macros or on
 * integer literals wider than 32 bits (both are unavailable in some modes). */
#define SN_DETAIL_U8_MAX   SN_DETAIL_CAST(strictnum_detail_umax, SN_DETAIL_CAST(sn_u8, ~SN_DETAIL_CAST(sn_u8, 0)))
#define SN_DETAIL_U16_MAX  SN_DETAIL_CAST(strictnum_detail_umax, SN_DETAIL_CAST(sn_u16, ~SN_DETAIL_CAST(sn_u16, 0)))
#define SN_DETAIL_U32_MAX  SN_DETAIL_CAST(strictnum_detail_umax, SN_DETAIL_CAST(sn_u32, ~SN_DETAIL_CAST(sn_u32, 0)))
#define SN_DETAIL_I8_MAX   (SN_DETAIL_U8_MAX >> 1)
#define SN_DETAIL_I16_MAX  (SN_DETAIL_U16_MAX >> 1)
#define SN_DETAIL_I32_MAX  (SN_DETAIL_U32_MAX >> 1)
#ifdef SN_HAVE_64
#  define SN_DETAIL_U64_MAX SN_DETAIL_CAST(strictnum_detail_umax, SN_DETAIL_CAST(sn_u64, ~SN_DETAIL_CAST(sn_u64, 0)))
#  define SN_DETAIL_I64_MAX (SN_DETAIL_U64_MAX >> 1)
#endif

/* Largest value of a native unsigned type T: see strictnum_detail_bytes_max()
 * in the implementation below. */
#define SN_DETAIL_NATIVE_U_MAX(T) strictnum_detail_bytes_max(sizeof(T))
#define SN_DETAIL_NATIVE_S_MAX(UT) (SN_DETAIL_NATIVE_U_MAX(UT) >> 1)

/* ------------------------------------------------------------------------
 * Public API
 * --------------------------------------------------------------------- */

typedef enum sn_status {
    SN_OK         = 0, /* parsed; *out was written                              */
    SN_ERR_EMPTY  = 1, /* the input had length 0                                */
    SN_ERR_SYNTAX = 2, /* not a number: stray character, lone "-", sign on an
                          unsigned type, ...                                    */
    SN_ERR_RANGE  = 3, /* well-formed, but does not fit the target type (or the
                          caller's [lo, hi] bound)                              */
    SN_ERR_ARG    = 4  /* invalid pointer/length combination, base outside 2..36,
                          lo > hi, or unknown flag bits                         */
} sn_status;

/* Flags for the sn_parse_<T>_ex family. Each one RELAXES the strict grammar
 * (or tightens it, for NO_LEADING_ZERO) explicitly, so a deviation is visible
 * at the call site. Any other bit makes the call return SN_ERR_ARG. */
#define SN_F_ALLOW_PLUS      0x1u /* accept one leading '+' (signed and unsigned) */
#define SN_F_TRIM_SPACE      0x2u /* ignore ASCII whitespace around the number    */
#define SN_F_NO_LEADING_ZERO 0x4u /* reject "007"; a single "0" is still fine     */
#define SN_DETAIL_F_ALL      0x7u

/* Explicit-length API:
 *   sn_parse_<type>(s, len, &out)
 *   sn_parse_<type>_base(s, len, base, &out)
 * NUL-terminated API:
 *   sn_parse_<type>_z(s, &out)
 *   sn_parse_<type>_base_z(s, base, &out)
 *
 * Explicit-length functions read exactly len bytes; embedded NUL is syntax.
 * The _z functions scan to the first NUL. They are separate entry points so
 * a length converted from a failed signed I/O result cannot select scanning.
 * Bases are 2..36; letters are case-insensitive; no prefixes are accepted.
 * Types: i8 i16 i32 i64 (signed), u8 u16 u32 u64 (unsigned).
 * SN_HAVE_64 is defined when the i64/u64 API is available.
 *
 * Bounded API (the range is inclusive; SN_ERR_ARG if lo > hi; a value outside
 * [lo, hi] is SN_ERR_RANGE; syntax errors take precedence over range errors):
 *   sn_parse_<type>_range(s, len, lo, hi, &out)
 *   sn_parse_<type>_base_range(s, len, base, lo, hi, &out)
 *   sn_parse_<type>_range_z(s, lo, hi, &out)
 *   sn_parse_<type>_base_range_z(s, base, lo, hi, &out)
 *
 * Platform types: sn_parse_<N>, _base, _z, _base_z for N = size (size_t),
 * uint (unsigned), ulong (unsigned long), int, long. With STRICTNUM_NO_64
 * the accepted range is clamped to what the 32-bit accumulator can hold.
 *
 * Extended API (flags are SN_F_*; err_pos may be NULL; *err_pos is written
 * only for SN_ERR_SYNTAX and receives the offset of the first byte that could
 * not be accepted, or the input length if the input ended where a digit was
 * required):
 *   sn_parse_<type>_ex(s, len, base, flags, &out, err_pos)
 *   sn_parse_<type>_ex_z(s, base, flags, &out, err_pos)
 *
 * Prefix API: parse a number at the START of s and report the bytes used
 * (optional '-' for signed types, then the longest run of valid digits).
 * Nothing after the digits is examined. *consumed is written only on SN_OK;
 * `consumed` must not be NULL.
 *   sn_scan_<type>(s, len, &out, &consumed)
 *   sn_scan_<type>_base(s, len, base, &out, &consumed)
 *
 * NAME INDEX (many of these are generated by macros, so they cannot be found
 * by searching for their full names below; T is one of i8 i16 i32 i64 u8 u16
 * u32 u64, and the i64/u64 members exist only when SN_HAVE_64 is defined):
 *   sn_parse_T  sn_parse_T_base  sn_parse_T_z  sn_parse_T_base_z
 *   sn_parse_T_range  sn_parse_T_base_range  sn_parse_T_range_z
 *   sn_parse_T_base_range_z  sn_parse_T_ex  sn_parse_T_ex_z
 *   sn_scan_T  sn_scan_T_base
 *   sn_parse_size  sn_parse_uint  sn_parse_ulong  sn_parse_int  sn_parse_long
 *     (each also with _base, _z and _base_z)
 *   sn_status_string
 */

/* Human-readable, static, never-NULL description of a status code. */
/* An if-chain rather than a switch: no strict-warning profile objects to it
 * (-Wswitch-default and clang's -Wcovered-switch-default contradict each
 * other for a switch), and any out-of-range value maps to the last line. */
SN_DETAIL_FN const char *sn_status_string(sn_status st)
{
    if (st == SN_OK)         return "ok";
    if (st == SN_ERR_EMPTY)  return "empty input";
    if (st == SN_ERR_SYNTAX) return "not a valid number";
    if (st == SN_ERR_RANGE)  return "number out of range";
    if (st == SN_ERR_ARG)    return "invalid argument";
    return "unknown status";
}

/* ------------------------------------------------------------------------
 * Implementation (internal; names starting with strictnum_detail_ are not API)
 * --------------------------------------------------------------------- */

/* Clang's opt-in -Wunsafe-buffer-usage flags every raw pointer index. A
 * pointer+length API necessarily indexes its input, and every access below is
 * bounded by the caller-supplied length. The suppression is scoped to this
 * header's implementation and restored at the end of the file. */
#if defined(__clang__) && defined(__has_warning)
#  if __has_warning("-Wunsafe-buffer-usage")
#    define SN_DETAIL_CLANG_UBU 1
#    pragma clang diagnostic push
#    pragma clang diagnostic ignored "-Wunsafe-buffer-usage"
#  endif
#endif

/* GCC's -Wuseless-cast (C++ only) flags the generic casts below where the source and
 * target types happen to coincide in a given integer model (for example,
 * strictnum_detail_umax and sn_u32 without the 64-bit API). The casts keep the
 * code correct in every configuration, so the warning is silenced here only. */
#if defined(__cplusplus) && defined(__GNUC__) && !defined(__clang__) && \
    (__GNUC__ > 4 || (__GNUC__ == 4 && __GNUC_MINOR__ >= 8))
#  define SN_DETAIL_GCC_UC 1
#  pragma GCC diagnostic push
#  pragma GCC diagnostic ignored "-Wuseless-cast"
#endif

/* Value of digit character c (0..35), or -1. Digits '0'..'9' are guaranteed
 * contiguous by the C standard. Letters are only contiguous in ASCII-like
 * character sets, so other sets (e.g. EBCDIC) take the table path. */
SN_DETAIL_FN int strictnum_detail_digit(unsigned c)
{
#if !defined(STRICTNUM_TEST_FORCE_NONASCII_DIGITS) && ('A' == 65) && ('a' == 97) && ('0' == 48)
    static const signed char t[256] = {
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
         0,  1,  2,  3,  4,  5,  6,  7,  8,  9, -1, -1, -1, -1, -1, -1,
        -1, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24,
        25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, -1, -1, -1, -1, -1,
        -1, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24,
        25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1
    };
    return t[c & 0xFFu];
#else
    if (c >= SN_DETAIL_CAST(unsigned, '0') && c <= SN_DETAIL_CAST(unsigned, '9'))
        return SN_DETAIL_CAST(int, c - SN_DETAIL_CAST(unsigned, '0'));
#if !defined(STRICTNUM_TEST_FORCE_NONASCII_DIGITS) && ('z' - 'a' == 25) && ('Z' - 'A' == 25)
    if (c >= SN_DETAIL_CAST(unsigned, 'a') && c <= SN_DETAIL_CAST(unsigned, 'z'))
        return SN_DETAIL_CAST(int, c - SN_DETAIL_CAST(unsigned, 'a')) + 10;
    if (c >= SN_DETAIL_CAST(unsigned, 'A') && c <= SN_DETAIL_CAST(unsigned, 'Z'))
        return SN_DETAIL_CAST(int, c - SN_DETAIL_CAST(unsigned, 'A')) + 10;
    return -1;
#else
    {
        static const char lo[] = "abcdefghijklmnopqrstuvwxyz";
        static const char up[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
        int i;
        for (i = 0; i < 26; ++i) {
            if (c == SN_DETAIL_CAST(unsigned char, lo[i]) || c == SN_DETAIL_CAST(unsigned char, up[i]))
                return 10 + i;
        }
        return -1;
    }
#endif
#endif
}

/* Validate public arguments once. A null data pointer is permitted only for
 * an empty explicit-length slice. */
SN_DETAIL_FN sn_status strictnum_detail_prep(const char *s, size_t n, unsigned base, const void *out)
{
    if (out == NULL || base < 2u || base > 36u ||
        (s == NULL && n != 0u))
        return SN_ERR_ARG;
    return SN_OK;
}

/* Length of a valid NUL-terminated string. Public _z wrappers reject NULL
 * before calling this helper. */
SN_DETAIL_FN size_t strictnum_detail_zlen(const char *s)
{
    size_t n = 0;
    while (s[n] != '\0')
        ++n;
    return n;
}

/* Largest value of an unsigned type that is `bytes` bytes wide, clamped to what
 * the accumulator can hold (so with STRICTNUM_NO_64 a 64-bit size_t accepts at
 * most 2^32-1). Computed with a loop rather than with constant casts: some
 * compilers (MSVC C4310) diagnose truncating casts of constants, and this form
 * is correct for any width up to the accumulator's. CHAR_BIT == 8 is enforced
 * above. */
SN_DETAIL_FN strictnum_detail_umax strictnum_detail_bytes_max(size_t bytes)
{
    strictnum_detail_umax v = 0;
    size_t i;
    for (i = 0; i < bytes && i < sizeof(strictnum_detail_umax); ++i)
        v = (v << 8) | 0xFFu;
    return v;
}
/* Scans the digits of s as `base`. With z == 0 the input is s[0..n); with
 * z != 0 it is the NUL-terminated string s and n is ignored (one pass: the
 * terminator is found while scanning). Succeeds only if every byte is a valid
 * digit and the value is <= limit. The WHOLE input is always scanned, so a
 * syntax error anywhere wins over an earlier out-of-range prefix.
 *
 * The overflow bound is computed once per call (cutoff = limit / base and
 * cutlim = limit % base), so the per-digit work is a compare, a multiply and
 * an add: acc*base + d <= limit  <=>  acc < cutoff || (acc == cutoff && d <= cutlim). */
SN_DETAIL_FN sn_status strictnum_detail_scan(const char *s, size_t n, int z, unsigned base, strictnum_detail_umax limit, strictnum_detail_umax *v)
{
    strictnum_detail_umax acc = 0;
    const strictnum_detail_umax b = SN_DETAIL_CAST(strictnum_detail_umax, base);
    const strictnum_detail_umax cutoff = limit / b;
    const unsigned cutlim = SN_DETAIL_CAST(unsigned, limit % b);
    int overflow = 0;
    size_t i = 0;

    if (z ? (s[0] == '\0') : (n == 0))
        return SN_ERR_EMPTY;
    for (;;) {
        int d;
        if (z) {
            if (s[i] == '\0')
                break;
        } else if (i >= n) {
            break;
        }
        d = strictnum_detail_digit(SN_DETAIL_CAST(unsigned char, s[i]));
        if (d < 0 || SN_DETAIL_CAST(unsigned, d) >= base)
            return SN_ERR_SYNTAX;
        /* The first test is almost always true, so it predicts well; the
         * digit-dependent test is reached only at the overflow boundary. */
        if (acc < cutoff)
            acc = acc * b + SN_DETAIL_CAST(strictnum_detail_umax, d);
        else if (!overflow && acc == cutoff && SN_DETAIL_CAST(unsigned, d) <= cutlim)
            acc = acc * b + SN_DETAIL_CAST(strictnum_detail_umax, d);
        else
            overflow = 1;
        ++i;
    }
    if (overflow)
        return SN_ERR_RANGE;
    *v = acc;
    return SN_OK;
}

/* Optional '-', then digits. On success *mag is the magnitude (<= posmax,
 * or <= posmax + 1 when negative) and *neg says whether '-' was present.
 * z has the meaning it has for strictnum_detail_scan. */
SN_DETAIL_FN sn_status strictnum_detail_scan_signed(const char *s, size_t n, int z, unsigned base,
                                 strictnum_detail_umax posmax, strictnum_detail_umax *mag, int *neg)
{
    int is_neg = 0;
    if (z ? (s[0] == '\0') : (n == 0))
        return SN_ERR_EMPTY;
    if (s[0] == '-') {
        is_neg = 1;
        ++s;
        if (!z) {
            --n;
            if (n == 0)
                return SN_ERR_SYNTAX;
        } else if (s[0] == '\0') {
            return SN_ERR_SYNTAX;
        }
    }
    {
        const sn_status st = strictnum_detail_scan(s, n, z, base, is_neg ? posmax + 1u : posmax, mag);
        if (st == SN_OK)
            *neg = is_neg;
        return st;
    }
}

/* Builds the signed result from a magnitude without signed overflow and
 * without assuming two's complement: -m == -(m-1) - 1, and m-1 <= TYPE_MAX.
 *
 * Why it cannot overflow: for a negative value the scan guarantees
 * 1 <= m <= TYPE_MAX + 1, so m - 1 is in [0, TYPE_MAX] and converting it to T
 * is exact. Negating a value in [0, TYPE_MAX] stays in [-TYPE_MAX, 0], and
 * subtracting 1 gives at worst -TYPE_MAX - 1 == TYPE_MIN, which every
 * supported representation can hold. m == 0 is "-0" and yields 0. The
 * non-negative branch only runs for m <= TYPE_MAX. */
#define SN_DETAIL_MAKE_SIGNED(T, m, neg) \
    ((neg) ? ((m) == 0 ? SN_DETAIL_CAST(T, 0) : SN_DETAIL_CAST(T, -SN_DETAIL_CAST(T, (m) - 1u) - 1)) : SN_DETAIL_CAST(T, (m)))

/* --- signed ----------------------------------------------------------- */

SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_i8_base(const char *s, size_t n, unsigned base, sn_i8 *out)
{
    strictnum_detail_umax m = 0; int neg = 0;
    sn_status st;
    st = strictnum_detail_prep(s, n, base, out);
    if (st != SN_OK) return st;
    st = strictnum_detail_scan_signed(s, n, 0, base, SN_DETAIL_I8_MAX, &m, &neg);
    if (st != SN_OK) return st;
    *out = SN_DETAIL_MAKE_SIGNED(sn_i8, m, neg);
    return SN_OK;
}

SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_i16_base(const char *s, size_t n, unsigned base, sn_i16 *out)
{
    strictnum_detail_umax m = 0; int neg = 0;
    sn_status st;
    st = strictnum_detail_prep(s, n, base, out);
    if (st != SN_OK) return st;
    st = strictnum_detail_scan_signed(s, n, 0, base, SN_DETAIL_I16_MAX, &m, &neg);
    if (st != SN_OK) return st;
    *out = SN_DETAIL_MAKE_SIGNED(sn_i16, m, neg);
    return SN_OK;
}

SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_i32_base(const char *s, size_t n, unsigned base, sn_i32 *out)
{
    strictnum_detail_umax m = 0; int neg = 0;
    sn_status st;
    st = strictnum_detail_prep(s, n, base, out);
    if (st != SN_OK) return st;
    st = strictnum_detail_scan_signed(s, n, 0, base, SN_DETAIL_I32_MAX, &m, &neg);
    if (st != SN_OK) return st;
    *out = SN_DETAIL_MAKE_SIGNED(sn_i32, m, neg);
    return SN_OK;
}

#ifdef SN_HAVE_64
SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_i64_base(const char *s, size_t n, unsigned base, sn_i64 *out)
{
    strictnum_detail_umax m = 0; int neg = 0;
    sn_status st;
    st = strictnum_detail_prep(s, n, base, out);
    if (st != SN_OK) return st;
    st = strictnum_detail_scan_signed(s, n, 0, base, SN_DETAIL_I64_MAX, &m, &neg);
    if (st != SN_OK) return st;
    *out = SN_DETAIL_MAKE_SIGNED(sn_i64, m, neg);
    return SN_OK;
}
#endif

/* --- unsigned --------------------------------------------------------- */

SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_u8_base(const char *s, size_t n, unsigned base, sn_u8 *out)
{
    strictnum_detail_umax m = 0;
    sn_status st;
    st = strictnum_detail_prep(s, n, base, out);
    if (st != SN_OK) return st;
    st = strictnum_detail_scan(s, n, 0, base, SN_DETAIL_U8_MAX, &m);
    if (st != SN_OK) return st;
    *out = SN_DETAIL_CAST(sn_u8, m);
    return SN_OK;
}

SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_u16_base(const char *s, size_t n, unsigned base, sn_u16 *out)
{
    strictnum_detail_umax m = 0;
    sn_status st;
    st = strictnum_detail_prep(s, n, base, out);
    if (st != SN_OK) return st;
    st = strictnum_detail_scan(s, n, 0, base, SN_DETAIL_U16_MAX, &m);
    if (st != SN_OK) return st;
    *out = SN_DETAIL_CAST(sn_u16, m);
    return SN_OK;
}

SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_u32_base(const char *s, size_t n, unsigned base, sn_u32 *out)
{
    strictnum_detail_umax m = 0;
    sn_status st;
    st = strictnum_detail_prep(s, n, base, out);
    if (st != SN_OK) return st;
    st = strictnum_detail_scan(s, n, 0, base, SN_DETAIL_U32_MAX, &m);
    if (st != SN_OK) return st;
    *out = SN_DETAIL_CAST(sn_u32, m);
    return SN_OK;
}

#ifdef SN_HAVE_64
SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_u64_base(const char *s, size_t n, unsigned base, sn_u64 *out)
{
    strictnum_detail_umax m = 0;
    sn_status st;
    st = strictnum_detail_prep(s, n, base, out);
    if (st != SN_OK) return st;
    st = strictnum_detail_scan(s, n, 0, base, SN_DETAIL_U64_MAX, &m);
    if (st != SN_OK) return st;
    *out = SN_DETAIL_CAST(sn_u64, m);
    return SN_OK;
}
#endif

/* --- decimal shorthands ---------------------------------------------- */

SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_i8 (const char *s, size_t n, sn_i8  *out) { return sn_parse_i8_base (s, n, 10u, out); }
SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_i16(const char *s, size_t n, sn_i16 *out) { return sn_parse_i16_base(s, n, 10u, out); }
SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_i32(const char *s, size_t n, sn_i32 *out) { return sn_parse_i32_base(s, n, 10u, out); }
SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_u8 (const char *s, size_t n, sn_u8  *out) { return sn_parse_u8_base (s, n, 10u, out); }
SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_u16(const char *s, size_t n, sn_u16 *out) { return sn_parse_u16_base(s, n, 10u, out); }
SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_u32(const char *s, size_t n, sn_u32 *out) { return sn_parse_u32_base(s, n, 10u, out); }
#ifdef SN_HAVE_64
SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_i64(const char *s, size_t n, sn_i64 *out) { return sn_parse_i64_base(s, n, 10u, out); }
SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_u64(const char *s, size_t n, sn_u64 *out) { return sn_parse_u64_base(s, n, 10u, out); }
#endif

/* NUL-terminated wrappers. Keep these separate from the explicit-length
 * entry points: no sentinel value is overloaded into size_t. They scan the
 * string once (the terminator is found while parsing). */
#define SN_DETAIL_DEFINE_Z_U(TN, T, MAXV) \
    SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_##TN##_base_z(const char *s, unsigned base, T *out) \
    { \
        strictnum_detail_umax m = 0; \
        sn_status st; \
        if (s == NULL || out == NULL || base < 2u || base > 36u) return SN_ERR_ARG; \
        st = strictnum_detail_scan(s, 0u, 1, base, MAXV, &m); \
        if (st != SN_OK) return st; \
        *out = SN_DETAIL_CAST(T, m); \
        return SN_OK; \
    } \
    SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_##TN##_z(const char *s, T *out) \
    { return sn_parse_##TN##_base_z(s, 10u, out); }

#define SN_DETAIL_DEFINE_Z_S(TN, T, MAXV) \
    SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_##TN##_base_z(const char *s, unsigned base, T *out) \
    { \
        strictnum_detail_umax m = 0; \
        int neg = 0; \
        sn_status st; \
        if (s == NULL || out == NULL || base < 2u || base > 36u) return SN_ERR_ARG; \
        st = strictnum_detail_scan_signed(s, 0u, 1, base, MAXV, &m, &neg); \
        if (st != SN_OK) return st; \
        *out = SN_DETAIL_MAKE_SIGNED(T, m, neg); \
        return SN_OK; \
    } \
    SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_##TN##_z(const char *s, T *out) \
    { return sn_parse_##TN##_base_z(s, 10u, out); }

SN_DETAIL_DEFINE_Z_S(i8, sn_i8, SN_DETAIL_I8_MAX)
SN_DETAIL_DEFINE_Z_S(i16, sn_i16, SN_DETAIL_I16_MAX)
SN_DETAIL_DEFINE_Z_S(i32, sn_i32, SN_DETAIL_I32_MAX)
SN_DETAIL_DEFINE_Z_U(u8, sn_u8, SN_DETAIL_U8_MAX)
SN_DETAIL_DEFINE_Z_U(u16, sn_u16, SN_DETAIL_U16_MAX)
SN_DETAIL_DEFINE_Z_U(u32, sn_u32, SN_DETAIL_U32_MAX)
#ifdef SN_HAVE_64
SN_DETAIL_DEFINE_Z_S(i64, sn_i64, SN_DETAIL_I64_MAX)
SN_DETAIL_DEFINE_Z_U(u64, sn_u64, SN_DETAIL_U64_MAX)
#endif
#undef SN_DETAIL_DEFINE_Z_U
#undef SN_DETAIL_DEFINE_Z_S

/* --- platform types: size_t, unsigned, unsigned long, int, long -------- */

#define SN_DETAIL_DEFINE_NATIVE_U(TN, T) \
    SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_##TN##_base(const char *s, size_t n, unsigned base, T *out) \
    { \
        strictnum_detail_umax m = 0; \
        sn_status st = strictnum_detail_prep(s, n, base, out); \
        if (st != SN_OK) return st; \
        st = strictnum_detail_scan(s, n, 0, base, SN_DETAIL_NATIVE_U_MAX(T), &m); \
        if (st != SN_OK) return st; \
        *out = SN_DETAIL_CAST(T, m); \
        return SN_OK; \
    } \
    SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_##TN(const char *s, size_t n, T *out) \
    { return sn_parse_##TN##_base(s, n, 10u, out); } \
    SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_##TN##_base_z(const char *s, unsigned base, T *out) \
    { \
        strictnum_detail_umax m = 0; \
        sn_status st; \
        if (s == NULL || out == NULL || base < 2u || base > 36u) return SN_ERR_ARG; \
        st = strictnum_detail_scan(s, 0u, 1, base, SN_DETAIL_NATIVE_U_MAX(T), &m); \
        if (st != SN_OK) return st; \
        *out = SN_DETAIL_CAST(T, m); \
        return SN_OK; \
    } \
    SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_##TN##_z(const char *s, T *out) \
    { return sn_parse_##TN##_base_z(s, 10u, out); }

#define SN_DETAIL_DEFINE_NATIVE_S(TN, T, UT) \
    SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_##TN##_base(const char *s, size_t n, unsigned base, T *out) \
    { \
        strictnum_detail_umax m = 0; \
        int neg = 0; \
        sn_status st = strictnum_detail_prep(s, n, base, out); \
        if (st != SN_OK) return st; \
        st = strictnum_detail_scan_signed(s, n, 0, base, SN_DETAIL_NATIVE_S_MAX(UT), &m, &neg); \
        if (st != SN_OK) return st; \
        *out = SN_DETAIL_MAKE_SIGNED(T, m, neg); \
        return SN_OK; \
    } \
    SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_##TN(const char *s, size_t n, T *out) \
    { return sn_parse_##TN##_base(s, n, 10u, out); } \
    SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_##TN##_base_z(const char *s, unsigned base, T *out) \
    { \
        strictnum_detail_umax m = 0; \
        int neg = 0; \
        sn_status st; \
        if (s == NULL || out == NULL || base < 2u || base > 36u) return SN_ERR_ARG; \
        st = strictnum_detail_scan_signed(s, 0u, 1, base, SN_DETAIL_NATIVE_S_MAX(UT), &m, &neg); \
        if (st != SN_OK) return st; \
        *out = SN_DETAIL_MAKE_SIGNED(T, m, neg); \
        return SN_OK; \
    } \
    SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_##TN##_z(const char *s, T *out) \
    { return sn_parse_##TN##_base_z(s, 10u, out); }

SN_DETAIL_DEFINE_NATIVE_U(size, size_t)
SN_DETAIL_DEFINE_NATIVE_U(uint, unsigned int)
SN_DETAIL_DEFINE_NATIVE_U(ulong, unsigned long)
SN_DETAIL_DEFINE_NATIVE_S(int, int, unsigned int)
SN_DETAIL_DEFINE_NATIVE_S(long, long, unsigned long)
#undef SN_DETAIL_DEFINE_NATIVE_U
#undef SN_DETAIL_DEFINE_NATIVE_S

/* --- bounded parsing: [lo, hi] -------------------------------------------
 * Parses with the type's own range first (so syntax errors win), then checks
 * the caller's inclusive bound. Parameter names avoid `min` and `max`, which
 * <windows.h> defines as macros. */
#define SN_DETAIL_DEFINE_RANGE(TN, T) \
    SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_##TN##_base_range(const char *s, size_t n, unsigned base, T lo, T hi, T *out) \
    { \
        T v = 0; \
        sn_status st; \
        if (out == NULL || lo > hi) return SN_ERR_ARG; \
        st = sn_parse_##TN##_base(s, n, base, &v); \
        if (st != SN_OK) return st; \
        if (v < lo || v > hi) return SN_ERR_RANGE; \
        *out = v; \
        return SN_OK; \
    } \
    SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_##TN##_range(const char *s, size_t n, T lo, T hi, T *out) \
    { return sn_parse_##TN##_base_range(s, n, 10u, lo, hi, out); } \
    SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_##TN##_base_range_z(const char *s, unsigned base, T lo, T hi, T *out) \
    { \
        T v = 0; \
        sn_status st; \
        if (out == NULL || lo > hi) return SN_ERR_ARG; \
        st = sn_parse_##TN##_base_z(s, base, &v); \
        if (st != SN_OK) return st; \
        if (v < lo || v > hi) return SN_ERR_RANGE; \
        *out = v; \
        return SN_OK; \
    } \
    SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_##TN##_range_z(const char *s, T lo, T hi, T *out) \
    { return sn_parse_##TN##_base_range_z(s, 10u, lo, hi, out); }

SN_DETAIL_DEFINE_RANGE(i8, sn_i8)
SN_DETAIL_DEFINE_RANGE(i16, sn_i16)
SN_DETAIL_DEFINE_RANGE(i32, sn_i32)
SN_DETAIL_DEFINE_RANGE(u8, sn_u8)
SN_DETAIL_DEFINE_RANGE(u16, sn_u16)
SN_DETAIL_DEFINE_RANGE(u32, sn_u32)
#ifdef SN_HAVE_64
SN_DETAIL_DEFINE_RANGE(i64, sn_i64)
SN_DETAIL_DEFINE_RANGE(u64, sn_u64)
#endif
#undef SN_DETAIL_DEFINE_RANGE

/* --- flags, error position and prefix scan ---------------------------------
 * One scanner serves both the extended whole-input functions (prefix == 0)
 * and the prefix functions (prefix != 0). It is kept separate from the strict
 * core above, which stays as small as it can be. With flags == 0 and
 * prefix == 0 it accepts exactly what the core accepts. */

SN_DETAIL_FN int strictnum_detail_isspace(char c)
{
    return c == ' ' || c == '\t' || c == '\n' || c == '\v' || c == '\f' || c == '\r';
}

SN_DETAIL_FN sn_status strictnum_detail_scan_ex(const char *s, size_t n, unsigned base, unsigned flags,
                                 int prefix, int is_signed, strictnum_detail_umax posmax,
                                 strictnum_detail_umax *mag, int *neg, size_t *used, size_t *errpos)
{
    const strictnum_detail_umax b = SN_DETAIL_CAST(strictnum_detail_umax, base);
    strictnum_detail_umax acc = 0, limit, cutoff;
    unsigned cutlim;
    int is_neg = 0, overflow = 0;
    size_t i = 0, ds;

    if (n == 0)
        return SN_ERR_EMPTY;
    if ((flags & SN_F_TRIM_SPACE) != 0u) {
        while (i < n && strictnum_detail_isspace(s[i]))
            ++i;
        if (i == n)
            return SN_ERR_EMPTY;
    }
    if (is_signed && s[i] == '-') {
        is_neg = 1;
        ++i;
    } else if ((flags & SN_F_ALLOW_PLUS) != 0u && s[i] == '+') {
        ++i;
    }
    ds = i;
    limit = is_neg ? posmax + 1u : posmax;
    cutoff = limit / b;
    cutlim = SN_DETAIL_CAST(unsigned, limit % b);
    for (; i < n; ++i) {
        const int d = strictnum_detail_digit(SN_DETAIL_CAST(unsigned char, s[i]));
        if (d < 0 || SN_DETAIL_CAST(unsigned, d) >= base)
            break;
        if (acc < cutoff)
            acc = acc * b + SN_DETAIL_CAST(strictnum_detail_umax, d);
        else if (!overflow && acc == cutoff && SN_DETAIL_CAST(unsigned, d) <= cutlim)
            acc = acc * b + SN_DETAIL_CAST(strictnum_detail_umax, d);
        else
            overflow = 1;
    }
    if (i == ds) {
        *errpos = i;
        return SN_ERR_SYNTAX;
    }
    if ((flags & SN_F_NO_LEADING_ZERO) != 0u && i - ds > 1u && s[ds] == '0') {
        *errpos = ds;
        return SN_ERR_SYNTAX;
    }
    if (!prefix) {
        size_t j = i;
        if ((flags & SN_F_TRIM_SPACE) != 0u) {
            while (j < n && strictnum_detail_isspace(s[j]))
                ++j;
        }
        if (j != n) {
            *errpos = j;
            return SN_ERR_SYNTAX;
        }
    }
    if (overflow)
        return SN_ERR_RANGE;
    *mag = acc;
    *neg = is_neg;
    *used = i;
    return SN_OK;
}

#define SN_DETAIL_DEFINE_EXT_S(TN, T, MAXV) \
    SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_##TN##_ex(const char *s, size_t n, unsigned base, unsigned flags, T *out, size_t *err_pos) \
    { \
        strictnum_detail_umax m = 0; \
        int neg = 0; \
        size_t used = 0, pos = 0; \
        sn_status st = strictnum_detail_prep(s, n, base, out); \
        if (st != SN_OK) return st; \
        if ((flags & ~SN_DETAIL_F_ALL) != 0u) return SN_ERR_ARG; \
        st = strictnum_detail_scan_ex(s, n, base, flags, 0, 1, MAXV, &m, &neg, &used, &pos); \
        if (st == SN_ERR_SYNTAX && err_pos != NULL) *err_pos = pos; \
        if (st != SN_OK) return st; \
        *out = SN_DETAIL_MAKE_SIGNED(T, m, neg); \
        return SN_OK; \
    } \
    SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_##TN##_ex_z(const char *s, unsigned base, unsigned flags, T *out, size_t *err_pos) \
    { \
        if (s == NULL) return SN_ERR_ARG; \
        return sn_parse_##TN##_ex(s, strictnum_detail_zlen(s), base, flags, out, err_pos); \
    } \
    SN_NODISCARD SN_DETAIL_FN sn_status sn_scan_##TN##_base(const char *s, size_t n, unsigned base, T *out, size_t *consumed) \
    { \
        strictnum_detail_umax m = 0; \
        int neg = 0; \
        size_t used = 0, pos = 0; \
        sn_status st = strictnum_detail_prep(s, n, base, out); \
        if (st != SN_OK) return st; \
        if (consumed == NULL) return SN_ERR_ARG; \
        st = strictnum_detail_scan_ex(s, n, base, 0u, 1, 1, MAXV, &m, &neg, &used, &pos); \
        if (st != SN_OK) return st; \
        *out = SN_DETAIL_MAKE_SIGNED(T, m, neg); \
        *consumed = used; \
        return SN_OK; \
    } \
    SN_NODISCARD SN_DETAIL_FN sn_status sn_scan_##TN(const char *s, size_t n, T *out, size_t *consumed) \
    { return sn_scan_##TN##_base(s, n, 10u, out, consumed); }

#define SN_DETAIL_DEFINE_EXT_U(TN, T, MAXV) \
    SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_##TN##_ex(const char *s, size_t n, unsigned base, unsigned flags, T *out, size_t *err_pos) \
    { \
        strictnum_detail_umax m = 0; \
        int neg = 0; \
        size_t used = 0, pos = 0; \
        sn_status st = strictnum_detail_prep(s, n, base, out); \
        if (st != SN_OK) return st; \
        if ((flags & ~SN_DETAIL_F_ALL) != 0u) return SN_ERR_ARG; \
        st = strictnum_detail_scan_ex(s, n, base, flags, 0, 0, MAXV, &m, &neg, &used, &pos); \
        if (st == SN_ERR_SYNTAX && err_pos != NULL) *err_pos = pos; \
        if (st != SN_OK) return st; \
        *out = SN_DETAIL_CAST(T, m); \
        return SN_OK; \
    } \
    SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_##TN##_ex_z(const char *s, unsigned base, unsigned flags, T *out, size_t *err_pos) \
    { \
        if (s == NULL) return SN_ERR_ARG; \
        return sn_parse_##TN##_ex(s, strictnum_detail_zlen(s), base, flags, out, err_pos); \
    } \
    SN_NODISCARD SN_DETAIL_FN sn_status sn_scan_##TN##_base(const char *s, size_t n, unsigned base, T *out, size_t *consumed) \
    { \
        strictnum_detail_umax m = 0; \
        int neg = 0; \
        size_t used = 0, pos = 0; \
        sn_status st = strictnum_detail_prep(s, n, base, out); \
        if (st != SN_OK) return st; \
        if (consumed == NULL) return SN_ERR_ARG; \
        st = strictnum_detail_scan_ex(s, n, base, 0u, 1, 0, MAXV, &m, &neg, &used, &pos); \
        if (st != SN_OK) return st; \
        *out = SN_DETAIL_CAST(T, m); \
        *consumed = used; \
        return SN_OK; \
    } \
    SN_NODISCARD SN_DETAIL_FN sn_status sn_scan_##TN(const char *s, size_t n, T *out, size_t *consumed) \
    { return sn_scan_##TN##_base(s, n, 10u, out, consumed); }

SN_DETAIL_DEFINE_EXT_S(i8, sn_i8, SN_DETAIL_I8_MAX)
SN_DETAIL_DEFINE_EXT_S(i16, sn_i16, SN_DETAIL_I16_MAX)
SN_DETAIL_DEFINE_EXT_S(i32, sn_i32, SN_DETAIL_I32_MAX)
SN_DETAIL_DEFINE_EXT_U(u8, sn_u8, SN_DETAIL_U8_MAX)
SN_DETAIL_DEFINE_EXT_U(u16, sn_u16, SN_DETAIL_U16_MAX)
SN_DETAIL_DEFINE_EXT_U(u32, sn_u32, SN_DETAIL_U32_MAX)
#ifdef SN_HAVE_64
SN_DETAIL_DEFINE_EXT_S(i64, sn_i64, SN_DETAIL_I64_MAX)
SN_DETAIL_DEFINE_EXT_U(u64, sn_u64, SN_DETAIL_U64_MAX)
#endif
#undef SN_DETAIL_DEFINE_EXT_S
#undef SN_DETAIL_DEFINE_EXT_U

/* --- C++ overloads ----------------------------------------------------- */
#if defined(__cplusplus) && !defined(STRICTNUM_NO_OVERLOADS)
#  define SN_DETAIL_DEFINE_OVERLOADS(TN, T) \
    SN_NODISCARD SN_DETAIL_FN sn_status sn_parse(const char *s, size_t n, T *out) \
    { return sn_parse_##TN(s, n, out); } \
    SN_NODISCARD SN_DETAIL_FN sn_status sn_parse(const char *s, size_t n, unsigned base, T *out) \
    { return sn_parse_##TN##_base(s, n, base, out); } \
    SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_z(const char *s, T *out) \
    { return sn_parse_##TN##_z(s, out); } \
    SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_z(const char *s, unsigned base, T *out) \
    { return sn_parse_##TN##_base_z(s, base, out); }
SN_DETAIL_DEFINE_OVERLOADS(i8, sn_i8)
SN_DETAIL_DEFINE_OVERLOADS(i16, sn_i16)
SN_DETAIL_DEFINE_OVERLOADS(i32, sn_i32)
SN_DETAIL_DEFINE_OVERLOADS(u8, sn_u8)
SN_DETAIL_DEFINE_OVERLOADS(u16, sn_u16)
SN_DETAIL_DEFINE_OVERLOADS(u32, sn_u32)
#  ifdef SN_HAVE_64
SN_DETAIL_DEFINE_OVERLOADS(i64, sn_i64)
SN_DETAIL_DEFINE_OVERLOADS(u64, sn_u64)
#  endif
#  undef SN_DETAIL_DEFINE_OVERLOADS
#endif

/* --- C11 type-generic macros ------------------------------------------- */
#if !defined(__cplusplus) && defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L && \
    !defined(STRICTNUM_NO_GENERIC)
#  ifdef SN_HAVE_64
#    define SN_PARSE(s, n, out) _Generic((out), \
        sn_i8 *: sn_parse_i8, sn_i16 *: sn_parse_i16, sn_i32 *: sn_parse_i32, sn_i64 *: sn_parse_i64, \
        sn_u8 *: sn_parse_u8, sn_u16 *: sn_parse_u16, sn_u32 *: sn_parse_u32, sn_u64 *: sn_parse_u64)((s), (n), (out))
#    define SN_PARSE_Z(s, out) _Generic((out), \
        sn_i8 *: sn_parse_i8_z, sn_i16 *: sn_parse_i16_z, sn_i32 *: sn_parse_i32_z, sn_i64 *: sn_parse_i64_z, \
        sn_u8 *: sn_parse_u8_z, sn_u16 *: sn_parse_u16_z, sn_u32 *: sn_parse_u32_z, sn_u64 *: sn_parse_u64_z)((s), (out))
#  else
#    define SN_PARSE(s, n, out) _Generic((out), \
        sn_i8 *: sn_parse_i8, sn_i16 *: sn_parse_i16, sn_i32 *: sn_parse_i32, \
        sn_u8 *: sn_parse_u8, sn_u16 *: sn_parse_u16, sn_u32 *: sn_parse_u32)((s), (n), (out))
#    define SN_PARSE_Z(s, out) _Generic((out), \
        sn_i8 *: sn_parse_i8_z, sn_i16 *: sn_parse_i16_z, sn_i32 *: sn_parse_i32_z, \
        sn_u8 *: sn_parse_u8_z, sn_u16 *: sn_parse_u16_z, sn_u32 *: sn_parse_u32_z)((s), (out))
#  endif
#endif

#ifdef SN_DETAIL_CLANG_UBU
#  pragma clang diagnostic pop
#  undef SN_DETAIL_CLANG_UBU
#endif
#ifdef SN_DETAIL_GCC_UC
#  pragma GCC diagnostic pop
#  undef SN_DETAIL_GCC_UC
#endif

/* Do not leak implementation-only macros into the including translation
 * unit. Public configuration and feature macros intentionally remain. */
#undef SN_DETAIL_CAST
#undef SN_DETAIL_FN
#undef SN_DETAIL_STDINT_8_32
#undef SN_DETAIL_STDINT_64
#undef SN_DETAIL_U8_MAX
#undef SN_DETAIL_U16_MAX
#undef SN_DETAIL_U32_MAX
#undef SN_DETAIL_I8_MAX
#undef SN_DETAIL_I16_MAX
#undef SN_DETAIL_I32_MAX
#ifdef SN_HAVE_64
#  undef SN_DETAIL_U64_MAX
#  undef SN_DETAIL_I64_MAX
#endif
#undef SN_DETAIL_NATIVE_U_MAX
#undef SN_DETAIL_NATIVE_S_MAX
#undef SN_DETAIL_F_ALL
#undef SN_DETAIL_MAKE_SIGNED

#endif /* STRICTNUM_H */

/* ----------------------------------------------------------------------
 * MIT License
 *
 * Copyright (c) 2026 sabrinathan nair
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the
 * "Software"), to deal in the Software without restriction, including
 * without limitation the rights to use, copy, modify, merge, publish,
 * distribute, sublicense, and/or sell copies of the Software, and to
 * permit persons to whom the Software is furnished to do so, subject to
 * the following conditions:
 *
 * The above copyright notice and this permission notice shall be included
 * in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
 * OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
 * IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
 * CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
 * TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
 * SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 * ---------------------------------------------------------------------- */
