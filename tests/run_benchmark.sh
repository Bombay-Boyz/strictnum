#!/bin/sh
# Build and run the optional benchmark (bench/bench.cpp).
#
#   sh tests/run_benchmark.sh            full run, prints environment + results
#   sh tests/run_benchmark.sh --quick    tiny run: proves the harness builds and
#                                        that every implementation agrees (used
#                                        by tests/run_all.sh; no timings kept)
#
# Needs a C++17 compiler ($CXX). Exit status 77 if none is available.
# Timings are NEVER used to pass or fail anything.
set -eu
ROOT=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
CXX=${CXX:-c++}
WORK=$(mktemp -d "${TMPDIR:-/tmp}/strictnum-bench.XXXXXX")
WORK=$(CDPATH='' cd -- "$WORK" && pwd -P)
# shellcheck disable=SC2317 # invoked indirectly through trap
cleanup() { rm -rf "$WORK"; }
trap cleanup EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM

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
