#!/bin/sh
# Two different copies of strictnum.h in one translation unit must be reported
# by the compiler (the version macros are defined before the include guard, so
# a different version is a macro redefinition), while two identical copies --
# the vendored-plus-installed case with the same version -- must stay quiet.
set -eu
ROOT=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
CC=${CC:-cc}
WORK=$(mktemp -d "${TMPDIR:-/tmp}/strictnum-vtrap.XXXXXX")
WORK=$(CDPATH='' cd -- "$WORK" && pwd -P)
# shellcheck disable=SC2317 # invoked indirectly through trap
cleanup() { rm -rf "$WORK"; }
trap cleanup EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM
fail() { echo "FAIL: $*" >&2; exit 1; }

mkdir "$WORK/a" "$WORK/b" "$WORK/c"
cp "$ROOT/strictnum.h" "$WORK/a/strictnum.h"
cp "$ROOT/strictnum.h" "$WORK/b/strictnum.h"
# A copy that claims a different patch level.
sed 's/^#define STRICTNUM_VERSION_PATCH .*/#define STRICTNUM_VERSION_PATCH 99/' \
    "$ROOT/strictnum.h" >"$WORK/c/strictnum.h"
cmp -s "$WORK/a/strictnum.h" "$WORK/c/strictnum.h" && fail 'test setup: copies are identical'

printf '#include "a/strictnum.h"\n#include "b/strictnum.h"\nint main(void){sn_u8 v=0;return sn_parse_u8_z("7",&v)==SN_OK&&v==7u?0:1;}\n' >"$WORK/same.c"
printf '#include "a/strictnum.h"\n#include "c/strictnum.h"\nint main(void){return 0;}\n' >"$WORK/diff.c"

"$CC" -std=c99 -Wall -Wextra -Werror -I"$WORK" "$WORK/same.c" -o "$WORK/same" ||
    fail 'identical copies of the same version must not diagnose'
"$WORK/same" || fail 'same.c misbehaved'
echo '  ok: identical copies are accepted'

if "$CC" -std=c99 -Werror -I"$WORK" "$WORK/diff.c" -o "$WORK/diff" >"$WORK/out" 2>&1; then
    fail 'two different versions were accepted silently'
fi
grep -i 'redefined' "$WORK/out" >/dev/null ||
    { cat "$WORK/out" >&2; fail 'expected a macro-redefinition diagnostic'; }
echo '  ok: a different version is reported as a macro redefinition'
echo 'version-trap checks passed'
