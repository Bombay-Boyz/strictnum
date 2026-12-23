#!/bin/sh
# SN_NODISCARD: ignoring a parser's status must draw a diagnostic, using the
# result must not, and STRICTNUM_NO_NODISCARD must turn the diagnostic off.
#
# Exit status: 0 pass, 1 fail, 77 skipped (compiler has no must-use support).
set -eu
ROOT=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
CC=${CC:-cc}
CXX=${CXX:-c++}
WORK=$(mktemp -d "${TMPDIR:-/tmp}/strictnum-nodiscard.XXXXXX")
WORK=$(CDPATH='' cd -- "$WORK" && pwd -P)
# shellcheck disable=SC2317 # invoked indirectly through trap
cleanup() { rm -rf "$WORK"; }
trap cleanup EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM
fail() { echo "FAIL: $*" >&2; exit 1; }

cat >"$WORK/ignored.c" <<'C'
#include "strictnum.h"
int main(void)
{
    sn_u16 port = 8080;
    sn_parse_u16_z("not a number", &port);
    return port == 8080 ? 0 : 1;
}
C
cat >"$WORK/used.c" <<'C'
#include "strictnum.h"
int main(void)
{
    sn_u16 port = 8080;
    if (sn_parse_u16_z("9090", &port) != SN_OK)
        return 1;
    return port == 9090 ? 0 : 1;
}
C

# The compiler must support a must-use attribute at all; GCC and Clang do.
printf 'int main(void){return 0;}\n' >"$WORK/probe.c"
if ! "$CC" -std=c99 -Wall -Werror=unused-result -I"$ROOT" "$WORK/probe.c" -o "$WORK/probe" >/dev/null 2>&1; then
    echo 'SKIP: compiler rejects -Werror=unused-result'
    exit 77
fi

if "$CC" -std=c99 -Werror=unused-result -I"$ROOT" "$WORK/ignored.c" -o "$WORK/ignored" >"$WORK/out" 2>&1; then
    fail 'an ignored status compiled without a diagnostic'
fi
grep -i -e 'unused' -e 'nodiscard' -e 'ignoring return' "$WORK/out" >/dev/null ||
    { cat "$WORK/out" >&2; fail 'wrong diagnostic for an ignored status'; }
echo '  ok: ignored status is diagnosed (C99)'

"$CC" -std=c99 -Wall -Wextra -Werror -I"$ROOT" "$WORK/used.c" -o "$WORK/used" ||
    fail 'a used status must compile cleanly'
"$WORK/used" || fail 'used.c misbehaved'
echo '  ok: a used status compiles cleanly'

"$CC" -std=c99 -Werror=unused-result -DSTRICTNUM_NO_NODISCARD -I"$ROOT" "$WORK/ignored.c" -o "$WORK/optout" ||
    fail 'STRICTNUM_NO_NODISCARD did not disable the diagnostic'
echo '  ok: STRICTNUM_NO_NODISCARD opts out'

if "$CXX" -std=c++17 -x c++ -Werror=unused-result -I"$ROOT" "$WORK/ignored.c" -o "$WORK/ignored_cpp" >"$WORK/out" 2>&1; then
    fail 'an ignored status compiled without a diagnostic (C++17)'
fi
echo '  ok: ignored status is diagnosed (C++17)'
echo 'must-use checks passed'
