#!/bin/sh
# Measure the code-size cost of the header-only model (every translation unit
# that uses an entry point carries its own copy). This is the evidence behind
# the decision NOT to add a compiled-library mode (docs/integration.md).
#
#   sh tests/measure_code_size.sh [N_TUS]
#
# Reports .text bytes per translation unit for a typical use (one decimal
# entry point) and for a 10-TU program. Uses `size`; numbers are for the
# compiler in $CC and are indicative, not a guarantee.
set -eu
ROOT=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
CC=${CC:-cc}
N=${1:-10}
WORK=$(mktemp -d "${TMPDIR:-/tmp}/strictnum-size.XXXXXX")
# Canonical path: macOS TMPDIR ends in '/' and sits behind a symlink, which
# would otherwise give paths containing '//' that CMake normalises away.
WORK=$(CDPATH='' cd -- "$WORK" && pwd -P)
# shellcheck disable=SC2317 # invoked indirectly through trap
cleanup() { rm -rf "$WORK"; }
trap cleanup EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM

if ! command -v size >/dev/null 2>&1; then
    echo 'SKIP: size(1) not installed'
    exit 77
fi
echo "compiler: $("$CC" --version | head -n 1)"
for opt in -Os -O2; do
    total=0
    i=1
    while [ "$i" -le "$N" ]; do
        printf '#include "strictnum.h"\nunsigned long f%d(const char *s){sn_u32 v; return sn_parse_u32_z(s, &v) == SN_OK ? v : 0ul;}\n' "$i" >"$WORK/tu$i.c"
        "$CC" -std=c99 "$opt" -I"$ROOT" -c "$WORK/tu$i.c" -o "$WORK/tu$i.o"
        t=$(size "$WORK/tu$i.o" | awk 'NR==2 {print $1}')
        total=$((total + t))
        i=$((i + 1))
    done
    echo "$opt: $((total / N)) bytes .text per TU using sn_parse_u32_z; $N TUs total $total bytes"
done
