#!/bin/sh
# Unsupported platforms must fail at COMPILE time with a precise message,
# never compile into something subtly wrong. A fake <limits.h> placed ahead of
# the real one simulates each unsupported integer model.
#
# Exit status: 0 pass, 1 fail, 77 skipped (needs a compiler with #include_next).
set -eu
ROOT=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
CC=${CC:-cc}
WORK=$(mktemp -d "${TMPDIR:-/tmp}/strictnum-unsupported.XXXXXX")
# Canonical path: macOS TMPDIR ends in '/' and sits behind a symlink, which
# would otherwise give paths containing '//' that CMake normalises away.
WORK=$(CDPATH='' cd -- "$WORK" && pwd -P)
# shellcheck disable=SC2317 # invoked indirectly through trap
cleanup() { rm -rf "$WORK"; }
trap cleanup EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM
fail() { echo "FAIL: $*" >&2; exit 1; }

mkdir "$WORK/fake"
printf '#include_next <limits.h>\n' >"$WORK/fake/limits.h"
printf '#include "strictnum.h"\nint main(void){return 0;}\n' >"$WORK/t.c"
if ! "$CC" -std=gnu99 -fsyntax-only -I"$WORK/fake" -I"$ROOT" "$WORK/t.c" >/dev/null 2>&1; then
    echo 'SKIP: compiler does not support #include_next'
    exit 77
fi

# expect_error <label> <expected-message> <fake-limits-lines> [cc flags...]
expect_error() {
    ee_label=$1; ee_msg=$2; ee_lines=$3; shift 3
    printf '#include_next <limits.h>\n%s\n' "$ee_lines" >"$WORK/fake/limits.h"
    if "$CC" -std=gnu99 -fsyntax-only -I"$WORK/fake" -I"$ROOT" "$@" "$WORK/t.c" >"$WORK/out" 2>&1; then
        fail "[$ee_label] compiled, but this platform is unsupported"
    fi
    grep -F "$ee_msg" "$WORK/out" >/dev/null ||
        { cat "$WORK/out" >&2; fail "[$ee_label] wrong diagnostic (expected: $ee_msg)"; }
    echo "  ok: $ee_label rejected"
}

expect_error 'CHAR_BIT=16' 'requires CHAR_BIT == 8' \
    '#undef CHAR_BIT
#define CHAR_BIT 16'
expect_error 'CHAR_BIT=9' 'requires CHAR_BIT == 8' \
    '#undef CHAR_BIT
#define CHAR_BIT 9'
expect_error '32-bit short (no exact 16-bit type)' 'cannot find exact 16-bit types' \
    '#undef SHRT_MIN
#undef SHRT_MAX
#undef USHRT_MAX
#define SHRT_MIN (-2147483647-1)
#define SHRT_MAX 2147483647
#define USHRT_MAX 4294967295U' -DSTRICTNUM_NO_STDINT
expect_error 'no exact 32-bit type (int and long are 64-bit)' 'cannot find exact 32-bit types' \
    '#undef INT_MIN
#undef INT_MAX
#undef UINT_MAX
#undef LONG_MIN
#undef LONG_MAX
#undef ULONG_MAX
#define INT_MIN (-9223372036854775807L-1)
#define INT_MAX 9223372036854775807L
#define UINT_MAX 18446744073709551615UL
#define LONG_MIN (-9223372036854775807L-1)
#define LONG_MAX 9223372036854775807L
#define ULONG_MAX 18446744073709551615UL' -DSTRICTNUM_NO_STDINT
echo 'unsupported-platform checks passed'
