#!/bin/sh
# Line, function and branch coverage of strictnum.h, merged across the whole
# configuration matrix (a header with many #if branches is only covered when
# every configuration has run: C89 without stdint, the long long extension, the
# non-ASCII letter table, 64-bit on and off, C++).
#
#   sh tests/run_coverage.sh                 print the summary, enforce floors
#   STRICTNUM_COVERAGE_OUT=dir sh ...        also write text, JSON and HTML there
#
# Floors (override with COV_MIN_LINE / COV_MIN_FUNC / COV_MIN_BRANCH): line and
# function coverage must be 100%; the branch floor is a ratchet that only moves
# up (compiler-generated branches in macro-expanded code are never 100%).
#
# Needs GCC (gcov) and gcovr. Exit status 77 if either is missing.
set -eu
ROOT=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
CC=${CC:-gcc}
CXX=${CXX:-g++}
COV_MIN_LINE=${COV_MIN_LINE:-100}
COV_MIN_FUNC=${COV_MIN_FUNC:-100}
COV_MIN_BRANCH=${COV_MIN_BRANCH:-95}

if ! "$CC" --version 2>/dev/null | head -n 1 | grep -i -e gcc -e 'GNU' >/dev/null; then
    echo "SKIP: $CC is not GCC (gcov-format coverage needs GCC)"
    exit 77
fi
if ! command -v gcovr >/dev/null 2>&1; then
    echo 'SKIP: gcovr not installed (pip install gcovr)'
    exit 77
fi
WORK=$(mktemp -d "${TMPDIR:-/tmp}/strictnum-cov.XXXXXX")
WORK=$(CDPATH='' cd -- "$WORK" && pwd -P)
# shellcheck disable=SC2317 # invoked indirectly through trap
cleanup() { rm -rf "$WORK"; }
trap cleanup EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM

# run_cfg <name> <source> <compiler flags...>   (arguments to the program via ARGS)
# shellcheck disable=SC2086 # ARGS is a deliberate word list
run_cfg() {
    rc_name=$1; rc_src=$2; shift 2
    mkdir -p "$WORK/$rc_name"
    ( cd "$WORK/$rc_name" &&
      "$CC" --coverage -O0 -g -I"$ROOT" "$@" "$ROOT/tests/$rc_src" -o t &&
      ./t ${ARGS:-} >/dev/null )
}

run_cfg core            test_strictnum.c  -std=c99
run_cfg core_no64       test_strictnum.c  -std=c99 -DSTRICTNUM_NO_64
run_cfg ext_c99         test_extended.c   -std=c99
run_cfg ext_c11         test_extended.c   -std=c11
run_cfg ext_no64        test_extended.c   -std=c99 -DSTRICTNUM_NO_64
run_cfg ext_c89_nostd   test_extended.c   -std=c89 -DSTRICTNUM_NO_STDINT -DSTRICTNUM_NO_64
run_cfg ext_c89_ll      test_extended.c   -std=c89 -DSTRICTNUM_NO_STDINT -DSTRICTNUM_USE_LONG_LONG
run_cfg ext_c89_long64  test_extended.c   -std=c89 -DSTRICTNUM_NO_STDINT
run_cfg port_nonascii   test_portable.c   -std=c99 -DSTRICTNUM_TEST_FORCE_NONASCII_DIGITS
run_cfg port_nostd      test_portable.c   -std=c99 -DSTRICTNUM_NO_STDINT -DSTRICTNUM_NO_64
run_cfg hygiene         header_hygiene.c  -std=c99
ARGS="$ROOT/tests/vectors/strictnum-vectors-v1.csv" \
run_cfg vectors         test_vectors.c    -std=c99
ARGS="$ROOT/tests/vectors/strictnum-vectors-v1.csv" \
run_cfg vectors_no64    test_vectors.c    -std=c99 -DSTRICTNUM_NO_64
if command -v "$CXX" >/dev/null 2>&1; then
    mkdir -p "$WORK/cpp98" "$WORK/cpp17"
    ( cd "$WORK/cpp98" && "$CXX" --coverage -O0 -g -std=c++98 -I"$ROOT" -x c++ "$ROOT/tests/test_extended.c" -o t && ./t >/dev/null )
    ( cd "$WORK/cpp17" && "$CXX" --coverage -O0 -g -std=c++17 -I"$ROOT" -x c++ "$ROOT/tests/test_extended.c" -o t && ./t >/dev/null )
fi

# gcovr resolves object-file paths from the working directory, so run it from
# the directory that holds them. Resolve any output directory first.
if [ -n "${STRICTNUM_COVERAGE_OUT:-}" ]; then
    mkdir -p "$STRICTNUM_COVERAGE_OUT"
    STRICTNUM_COVERAGE_OUT=$(CDPATH='' cd -- "$STRICTNUM_COVERAGE_OUT" && pwd -P)
fi
cd "$WORK"
set -- -r "$ROOT" --filter '.*/strictnum\.h$' --merge-mode-functions merge-use-line-max \
    --gcov-ignore-parse-errors=all
gcovr "$@" --print-summary "$WORK" | tee "$WORK/summary.txt"
if [ -n "${STRICTNUM_COVERAGE_OUT:-}" ]; then
    mkdir -p "$STRICTNUM_COVERAGE_OUT"
    gcovr "$@" --txt --txt-metric branch -o "$STRICTNUM_COVERAGE_OUT/branches.txt" "$WORK" >/dev/null
    gcovr "$@" --json "$STRICTNUM_COVERAGE_OUT/coverage.json" "$WORK" >/dev/null
    gcovr "$@" --html-details "$STRICTNUM_COVERAGE_OUT/coverage.html" "$WORK" >/dev/null
    cp "$WORK/summary.txt" "$STRICTNUM_COVERAGE_OUT/summary.txt"
fi
gcovr "$@" --fail-under-line "$COV_MIN_LINE" --fail-under-function "$COV_MIN_FUNC" \
    --fail-under-branch "$COV_MIN_BRANCH" "$WORK" >/dev/null ||
    { echo "coverage below the floor (line $COV_MIN_LINE, function $COV_MIN_FUNC, branch $COV_MIN_BRANCH)" >&2; exit 1; }
echo "coverage floors met (line >= $COV_MIN_LINE%, function >= $COV_MIN_FUNC%, branch >= $COV_MIN_BRANCH%)"
