#!/bin/sh
# SPDX-License-Identifier: MIT
# Stress suite for strictnum.h. Complements tests/run_all.sh; run both.
#
#   sh tests/stress/run_stress.sh quick   every change (pre-push, pull requests)
#   sh tests/stress/run_stress.sh full    before a release, and nightly
#
# STRESS_PART selects a part: cc cxx tools proof extra (default: all).
# STRESS_CCS selects the C compilers for the cc part (default: "gcc clang").
#
# A missing tool is reported as SKIP, never as a pass. With STRICT_SKIPS=1
# (CI) any skip fails the run. Every stage runs even after a failure.
# Word splitting of compiler flag lists and the single-quoted sh -c bodies are
# intentional; SC2100 misreads flag=c++2a as arithmetic.
# shellcheck disable=SC2086,SC2016,SC2100
set -u
MODE=${1:-quick}
case $MODE in quick) LEVEL=1 ;; full) LEVEL=2 ;; *) echo "usage: $0 [quick|full]" >&2; exit 2 ;; esac
S=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH='' cd -- "$S/../.." && pwd)
B=$(mktemp -d "${TMPDIR:-/tmp}/strictnum-stress.XXXXXX") || exit 2
trap 'rm -rf "$B"' EXIT
trap 'exit 130' INT TERM
: >"$B/fail"; : >"$B/skip"
W="-Wall -Wextra -Werror"

have() { command -v "$1" >/dev/null 2>&1; }
skip() { echo "SKIP  $*"; echo "$*" >>"$B/skip"; }
# t <name> <command...>: run a step, show output only if it fails.
t() {
    name=$1; shift
    if "$@" >"$B/log" 2>&1; then echo "ok    $name"
    else echo "FAIL  $name"; sed 's/^/      /' "$B/log" | tail -30; echo "$name" >>"$B/fail"; fi
}
# cr <name> <source> <args> <compiler> <flags...>: compile then run.
cr() {
    name=$1; src=$2; args=$3; shift 3
    # shellcheck disable=SC2086 # args is a deliberate word list
    t "$name" sh -c 'out=$1; src=$2; a=$3; shift 3; "$@" "$src" -o "$out" && "$out" $a' \
        sh "$B/t" "$S/$src" "$args" "$@" -I"$ROOT"
}
works() { echo 'int main(void){return 0;}' >"$B/p.c"; "$@" "$B/p.c" -o "$B/p" >/dev/null 2>&1 && "$B/p" >/dev/null 2>&1; }

PART=${STRESS_PART:-all}
part() { [ "$PART" = all ] || [ "$PART" = "$1" ]; }
case $PART in all|cc|cxx|tools|proof|extra) ;; *) echo "unknown STRESS_PART: $PART" >&2; exit 2 ;; esac

echo "== strictnum stress suite ($MODE, part: $PART) =="
if part cc; then
for cc in ${STRESS_CCS:-gcc clang}; do
    if ! have $cc; then skip "$cc not installed"; continue; fi
    echo "== $cc: differential test against the reference model =="
    cr "$cc c99 -O2 level $LEVEL" stress_diff.c "$LEVEL" $cc -std=c99 -Wpedantic $W -O2
    for std in c89 gnu89 c11 c17 c23; do
        flag=$std
        if [ $std = c23 ] && ! works $cc -std=c23; then flag=c2x; fi
        cfg=""; [ $std = c89 ] && cfg="-DSTRICTNUM_NO_STDINT -DSTRICTNUM_NO_64"
        # shellcheck disable=SC2086
        cr "$cc $flag $cfg" stress_diff.c 0 $cc -std=$flag $W -O1 $cfg
        # shellcheck disable=SC2086
        cr "$cc $flag interface" interface.c "" $cc -std=$flag $W $cfg
    done
    echo "== $cc: optimiser and code-generation variations =="
    for opt in -O0 -O3 -Os "-O2 -flto" "-O2 -funsigned-char" "-O2 -fsigned-char" "-O2 -fshort-enums" "-O2 -ftrapv"; do
        # shellcheck disable=SC2086
        cr "$cc $opt" stress_diff.c 0 $cc -std=c99 $W $opt
    done
    for cfg in STRICTNUM_NO_64 STRICTNUM_NO_STDINT STRICTNUM_TEST_FORCE_NONASCII_DIGITS STRICTNUM_NO_NODISCARD; do
        cr "$cc $cfg" stress_diff.c 0 $cc -std=c99 $W -O2 -D$cfg
    done
    if works $cc -m32; then cr "$cc 32-bit" stress_diff.c "$LEVEL" $cc -std=c99 $W -O2 -m32
    else skip "$cc -m32 not available"; fi

    echo "== $cc: memory, undefined behaviour, concurrency =="
    cr "$cc guard pages and huge inputs" stress_memory.c "" $cc -std=c99 $W -O2
    san="-fsanitize=address,undefined"
    [ $cc = clang ] && san="-fsanitize=address,undefined,integer"
    if works $cc $san; then
        cr "$cc ASan+UBSan differential" stress_diff.c 1 $cc -std=c99 $W -O1 -g $san -fno-sanitize-recover=all
        cr "$cc ASan+UBSan memory" stress_memory.c "" $cc -std=c99 $W -O1 -g $san -fno-sanitize-recover=all
    else skip "$cc ASan/UBSan runtime not available"; fi
    cr "$cc threads" stress_threads.c "" $cc -std=c99 $W -O2 -pthread
    if works $cc -fsanitize=thread; then cr "$cc ThreadSanitizer" stress_threads.c 500 $cc -std=c99 $W -O1 -g -fsanitize=thread -pthread
    else skip "$cc ThreadSanitizer not available"; fi
    if [ $cc = clang ]; then
        if works clang -fsanitize=memory; then cr "clang MemorySanitizer" stress_diff.c 0 clang -std=c99 $W -O1 -g -fsanitize=memory -fno-sanitize-recover=all
        else skip "MemorySanitizer not available"; fi
    fi

    echo "== $cc: compile-time rejection =="
    t "$cc compile_fail control" $cc -std=c11 $W -I"$ROOT" -c "$S/compile_fail.c" -o "$B/cf.o"
    for c in "1:requires CHAR_BIT" "2:already defined as macros" "3:already defined as macros" \
             "4:ncompatible" "5:_Generic|generic association" "6:unused-result|warn_unused_result|nodiscard" "7:const|qualifier"; do
        n=${c%%:*}; re=${c#*:}
        # shellcheck disable=SC2016
        t "$cc rejects case $n" sh -c 're=$1; log=$2; shift 2
            if LC_ALL=C "$@" >"$log" 2>&1; then echo "was accepted"; exit 1; fi
            grep -Eq "$re" "$log" || { cat "$log"; exit 1; }' \
            sh "$re" "$B/cf.log" $cc -std=c11 $W -I"$ROOT" -DCASE_$n -c "$S/compile_fail.c" -o "$B/cf.o"
    done
done
fi

if part cxx; then
echo "== C++ =="
for cxx in g++ clang++; do
    if ! have $cxx; then skip "$cxx not installed"; continue; fi
    for std in c++98 c++11 c++14 c++17 c++20 c++23; do
        flag=$std
        echo 'int main(){return 0;}' >"$B/p.cpp"
        if ! $cxx -std=$std "$B/p.cpp" -o "$B/p" >/dev/null 2>&1; then
            case $std in c++20) flag=c++2a ;; c++23) flag=c++2b ;; esac
        fi
        cr "$cxx $flag differential" stress_diff.c 0 $cxx -std=$flag $W -O1 -x c++
        cr "$cxx $flag interface" interface.c "" $cxx -std=$flag $W -x c++
    done
done
fi

if part tools; then
echo "== linking and object file =="
if have gcc && have g++; then
    t "mixed C/C++ and mixed-configuration link" sh -c '
        set -e; r=$1; b=$2; l=$1/tests/stress/link
        gcc -std=c99 -Wall -Wextra -Werror -I"$r" -c "$l/a.c" -o "$b/a.o"
        gcc -std=c89 -Wall -Wextra -Werror -I"$r" -c "$l/b.c" -o "$b/b.o"
        g++ -Wall -Wextra -Werror -I"$r" -c "$l/c.cpp" -o "$b/c.o"
        g++ "$b/a.o" "$b/b.o" "$b/c.o" -o "$b/mixed"; "$b/mixed"' sh "$ROOT" "$B"
else skip "mixed link needs gcc and g++"; fi
if have gcc && have nm; then
    printf '#include "strictnum.h"\n' >"$B/u.c"
    # No libc calls (so no allocation) and no writable static data (so no
    # shared state that threads could race on).
    t "no external symbols, no writable data" sh -c '
        set -e
        keep="-fno-pic -fkeep-inline-functions"
        if gcc --version | grep -qi clang; then keep=-femit-all-decls; fi
        gcc -std=c99 -O0 -ffreestanding -fno-stack-protector $keep -I"$1" -c "$2/u.c" -o "$2/u.o"
        nm "$2/u.o" >"$2/sym"
        grep -q sn_parse_u8_base "$2/sym"
        ! grep -E " [UbBdDC] " "$2/sym"' sh "$ROOT" "$B"
    echo "== every public function is exercised =="
    t "API inventory is current" sh "$ROOT/tests/api_inventory.sh" --check
    t "no public function is untested" sh -c '
        set -e
        for f in stress_diff interface; do
            gcc -std=c11 -O0 -I"$1" -c "$1/tests/stress/$f.c" -o "$2/$f.o"
        done
        nm "$2/stress_diff.o" "$2/interface.o" | awk "{print \$NF}" | sed "s/^_sn_/sn_/" | sort -u >"$2/have"
        sed -n "/^\[functions\]/,/^\[types\]/s/^\(sn_[a-z0-9_]*\)(.*/\1/p" "$1/docs/api-inventory.txt" | sort -u >"$2/want"
        test -s "$2/want"
        comm -23 "$2/want" "$2/have" >"$2/missing"
        if [ -s "$2/missing" ]; then echo "untested:"; cat "$2/missing"; exit 1; fi' sh "$ROOT" "$B"
else skip "symbol checks need gcc and nm"; fi

echo "== other tools =="
if have tcc; then cr "tcc" stress_diff.c 0 tcc -Werror -Wall; else skip "tcc not installed"; fi
if have valgrind; then
    t "valgrind memcheck" sh -c 'gcc -std=c99 -O1 -g -I"$1" "$1/tests/stress/stress_diff.c" -o "$2/v" &&
        valgrind -q --error-exitcode=1 --leak-check=full "$2/v" 0' sh "$ROOT" "$B"
    t "valgrind helgrind" sh -c 'gcc -std=c99 -O1 -g -pthread -I"$1" "$1/tests/stress/stress_threads.c" -o "$2/h" &&
        valgrind -q --tool=helgrind --error-exitcode=1 "$2/h" 50' sh "$ROOT" "$B"
else skip "valgrind not installed"; fi
fi

if part proof; then
echo "== bounded proofs =="
if have cbmc; then
    # base:LEN. Bounded proof over all inputs of up to LEN bytes.
    proofs="16:6"; [ "$MODE" = full ] && proofs="2:10 10:6 16:6 36:6"
    for p in $proofs; do
        t "proof: base ${p%:*}, all inputs up to ${p#*:} bytes" cbmc "$S/proof.c" -I "$ROOT" \
            -DLEN="${p#*:}" -DBASE="${p%:*}u" --unwind 40 --unwinding-assertions \
            --bounds-check --pointer-check --signed-overflow-check --div-by-zero-check
    done
else skip "cbmc not installed"; fi
fi

if [ "$MODE" = full ] && part extra; then
    echo "== fuzzing and test-strength check =="
    fz=${FUZZ_CC:-clang}
    echo 'int LLVMFuzzerTestOneInput(const char *d, unsigned long n){(void)d;(void)n;return 0;}' >"$B/fz.c"
    if "$fz" -fsanitize=fuzzer,address "$B/fz.c" -o "$B/fzp" >/dev/null 2>&1; then
        t "libFuzzer differential, 120 s" sh -c 'mkdir -p "$2/corpus" &&
            "$3" -std=c99 -O1 -g -DSTRESS_LIBFUZZER -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=all -I"$1" "$1/tests/stress/stress_diff.c" -o "$2/fz" &&
            "$2/fz" -max_total_time=120 -max_len=200 -artifact_prefix="$2/" "$2/corpus"' sh "$ROOT" "$B" "$fz"
    else skip "libFuzzer not available in $fz (Apple clang has none: set FUZZ_CC to an LLVM clang)"; fi
    if have python3; then t "every planted bug is caught" python3 "$S/mutants.py"
    else skip "python3 not installed"; fi
fi

nf=$(wc -l <"$B/fail"); ns=$(wc -l <"$B/skip")
echo "== $((nf)) failed, $((ns)) skipped =="
[ "$ns" -gt 0 ] && { echo "Skipped (NOT passed):"; sed 's/^/  /' "$B/skip"; }
[ "$nf" -gt 0 ] && exit 1
[ "$ns" -gt 0 ] && [ "${STRICT_SKIPS:-0}" = 1 ] && exit 1
exit 0
