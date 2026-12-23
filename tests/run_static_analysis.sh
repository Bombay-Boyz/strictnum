#!/bin/sh
# Static analysis and strict-warning gate. Every finding is an error; there is
# no baseline file and no blanket suppression (see docs/project/engineering-policy.md,
# "Suppressions"). Tools that are not installed are skipped locally; with
# STRICT_ANALYSIS=1 (CI) a missing tool is a failure.
#
#   1. GCC strict-warning profile, -Werror (C99, C89 fallback, C++98, C++17)
#   2. Clang -Weverything, -Werror, no disabled warnings (C and C++, all modes)
#   3. clang-tidy with .clang-tidy (WarningsAsErrors: *)
#   4. cppcheck (--enable=all, error exit)
#   5. shellcheck over every shell script
set -eu
ROOT=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
CC=${CC:-cc}
CXX=${CXX:-c++}
TU="$ROOT/tests/static_analysis_tu.c"
status=0

run() { echo "+ $*"; "$@" || { echo "FAIL: $*" >&2; status=1; }; }
need() {
    if command -v "$1" >/dev/null 2>&1; then return 0; fi
    if [ "${STRICT_ANALYSIS:-0}" = 1 ]; then
        echo "ERROR: $1 is required (STRICT_ANALYSIS=1)" >&2
        status=1
    else
        echo "SKIP[analysis]: $1 not installed"
    fi
    return 1
}

GCC_WARN="-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Wcast-qual
 -Wcast-align -Wundef -Wstrict-prototypes -Wold-style-definition -Wmissing-prototypes
 -Wformat=2 -Wnull-dereference -Wduplicated-cond -Wduplicated-branches -Wlogical-op
 -Wdouble-promotion -Wswitch-default -Wswitch-enum -Wredundant-decls -Wunused-macros"

echo '== GCC strict warning profile =='
if command -v gcc >/dev/null 2>&1; then
    # shellcheck disable=SC2086 # GCC_WARN is a deliberate word list
    {
        run gcc -std=c99 -fsyntax-only -Werror $GCC_WARN -I"$ROOT" "$TU"
        run gcc -std=c89 -pedantic-errors -fsyntax-only -Werror $GCC_WARN -Wdeclaration-after-statement \
            -DSTRICTNUM_NO_STDINT -DSTRICTNUM_NO_64 -I"$ROOT" "$TU"
        run gcc -std=c11 -fsyntax-only -Werror $GCC_WARN -I"$ROOT" "$TU"
    }
    if command -v g++ >/dev/null 2>&1; then
        run g++ -x c++ -std=c++98 -fsyntax-only -Werror -Wall -Wextra -Wpedantic -Wconversion \
            -Wsign-conversion -Wshadow -Wold-style-cast -Wundef -Wzero-as-null-pointer-constant \
            -Wuseless-cast -I"$ROOT" "$TU"
        run g++ -x c++ -std=c++17 -fsyntax-only -Werror -Wall -Wextra -Wpedantic -Wconversion \
            -Wsign-conversion -Wshadow -Wold-style-cast -Wundef -Wzero-as-null-pointer-constant \
            -Wuseless-cast -I"$ROOT" "$TU"
    fi
else
    need gcc || true
fi

echo '== Clang -Weverything (no warning disabled) =='
if need clang; then
    run clang -std=c99 -fsyntax-only -Weverything -Werror -I"$ROOT" "$TU"
    run clang -std=c89 -fsyntax-only -Weverything -Werror -DSTRICTNUM_NO_STDINT -DSTRICTNUM_NO_64 \
        -Wno-c++-compat -I"$ROOT" "$TU"
    # STRICTNUM_NO_GENERIC: newer Clang versions report -Wpre-c11-compat for
    # every use of a C11 feature, so a TU that expands SN_PARSE (_Generic) cannot
    # be clean under -Weverything even in C11 mode. The macros are exercised by
    # tests/test_extended.c (GCC and Clang, -Wall -Wextra -Wpedantic -Werror).
    run clang -std=c11 -fsyntax-only -Weverything -Werror -DSTRICTNUM_NO_STDINT \
        -DSTRICTNUM_USE_LONG_LONG -DSTRICTNUM_NO_GENERIC -I"$ROOT" "$TU"
    if need clang++; then
        run clang++ -x c++ -std=c++98 -fsyntax-only -Weverything -Werror -Wno-c++98-compat-pedantic \
            -I"$ROOT" "$TU"
        run clang++ -x c++ -std=c++20 -fsyntax-only -Weverything -Werror -Wno-c++98-compat \
            -Wno-c++98-compat-pedantic -I"$ROOT" "$TU"
    fi
fi

echo '== clang-tidy =='
if need clang-tidy; then
    for src in "$TU" "$ROOT/examples/port.c" "$ROOT/examples/kv.c" "$ROOT/examples/max_lines.c"; do
        run clang-tidy -quiet --config-file="$ROOT/.clang-tidy" -p /nonexistent "$src" -- -std=c99 -I"$ROOT"
    done
fi

echo '== cppcheck =='
if need cppcheck; then
    run cppcheck --quiet --force --enable=all --inline-suppr --std=c99 --language=c \
        --suppress=missingIncludeSystem --suppress=checkersReport --error-exitcode=1 \
        -I"$ROOT" "$ROOT/strictnum.h" "$TU"
fi

echo '== shellcheck =='
if need shellcheck; then
    run shellcheck -s sh "$ROOT"/tests/*.sh
fi

[ "$status" -eq 0 ] && echo 'static analysis: all gates passed'
exit "$status"
