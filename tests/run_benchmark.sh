#!/bin/sh
# Build and run the optional benchmark (bench/bench.cpp).
#
#   sh tests/run_benchmark.sh            full run, prints environment + results
#   sh tests/run_benchmark.sh --quick    tiny run: proves the harness builds and
#                                        that every implementation agrees (used
#                                        by tests/run_all.sh; no timings kept)
#   sh tests/run_benchmark.sh --c        the C harness (bench/bench_c.c), built
#                                        by a C compiler ($CC); decimal and
#                                        hex, 32 and 64 bit, literal and runtime
#                                        base. Also accepts --quick, --n, --runs.
#
# The default harness needs a C++17 compiler ($CXX); --c needs a C11 compiler
# ($CC). Exit status 77 if the needed compiler is unavailable.
# Timings are NEVER used to pass or fail anything.
set -eu
ROOT=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
CXX=${CXX:-c++}
CC=${CC:-cc}
WORK=$(mktemp -d "${TMPDIR:-/tmp}/strictnum-bench.XXXXXX")
WORK=$(CDPATH='' cd -- "$WORK" && pwd -P)
# shellcheck disable=SC2317 # invoked indirectly through trap
cleanup() { rm -rf "$WORK"; }
trap cleanup EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM

if [ "${1:-}" = "--c" ]; then
    shift
    CFLAGS_BENCH="-std=c11 -O2 -DNDEBUG"
    printf 'int main(void){return 0;}\n' >"$WORK/probe.c"
    # shellcheck disable=SC2086 # CFLAGS_BENCH is a deliberate word list
    if ! "$CC" $CFLAGS_BENCH "$WORK/probe.c" -o "$WORK/probe" >/dev/null 2>&1; then
        echo 'SKIP: no C11 compiler'
        exit 77
    fi
    # shellcheck disable=SC2086
    "$CC" $CFLAGS_BENCH -Wall -Wextra -Werror -I"$ROOT" "$ROOT/bench/bench_c.c" -o "$WORK/bench_c"
    if [ "${1:-}" = "--quick" ]; then
        "$WORK/bench_c" --quick >"$WORK/out_c.txt"
        grep -c '^verified ' "$WORK/out_c.txt" | grep -q '^4$' || { cat "$WORK/out_c.txt" >&2; exit 1; }
        echo 'C benchmark harness: built; implementations agree on 4 datasets'
        exit 0
    fi
    echo "== environment =="
    echo "date (UTC):  $(date -u '+%Y-%m-%dT%H:%M:%SZ')"
    echo "compiler:    $("$CC" --version | head -n 1)"
    echo "flags:       $CFLAGS_BENCH"
    echo "os/arch:     $(uname -srm)"
    if [ -r /proc/cpuinfo ]; then
        echo "cpu:         $(sed -n 's/^model name[[:space:]]*: //p' /proc/cpuinfo | head -n 1)"
    fi
    echo
    "$WORK/bench_c" "$@"
    exit 0
fi

FLAGS="-std=c++17 -O2 -DNDEBUG"
printf 'int main(){return 0;}\n' >"$WORK/probe.cpp"
# shellcheck disable=SC2086 # FLAGS is a deliberate word list
if ! "$CXX" $FLAGS "$WORK/probe.cpp" -o "$WORK/probe" >/dev/null 2>&1; then
    echo 'SKIP: no C++17 compiler'
    exit 77
fi
# shellcheck disable=SC2086
"$CXX" $FLAGS -Wall -Wextra -Werror -DBENCH_FLAGS="\"$FLAGS\"" -I"$ROOT" \
    "$ROOT/bench/bench.cpp" -o "$WORK/bench"

if [ "${1:-}" = "--quick" ]; then
    "$WORK/bench" --n 3000 --runs 1 --passes 1 >"$WORK/out.txt"
    grep -c '^verified ' "$WORK/out.txt" | grep -q '^5$' || { cat "$WORK/out.txt" >&2; exit 1; }
    echo 'benchmark harness: built; all equivalent implementations agree on 5 datasets'
    exit 0
fi

echo "== environment =="
echo "date (UTC):  $(date -u '+%Y-%m-%dT%H:%M:%SZ')"
echo "compiler:    $("$CXX" --version | head -n 1)"
echo "flags:       $FLAGS"
echo "os/arch:     $(uname -srm)"
if [ -r /proc/cpuinfo ]; then
    echo "cpu:         $(sed -n 's/^model name[[:space:]]*: //p' /proc/cpuinfo | head -n 1)"
    echo "cpu threads: $(grep -c '^processor' /proc/cpuinfo)"
elif command -v sysctl >/dev/null 2>&1; then
    echo "cpu:         $(sysctl -n machdep.cpu.brand_string 2>/dev/null || sysctl -n hw.model)"
fi
echo
"$WORK/bench" "$@"
