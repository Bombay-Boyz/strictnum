#!/bin/sh
# Compile and exercise shipped examples, including hostile input boundaries.
set -eu
ROOT=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
CC=${CC:-cc}
CXX=${CXX:-c++}
BUILD=$(mktemp -d "${TMPDIR:-/tmp}/strictnum-examples.XXXXXX")
# shellcheck disable=SC2317 # invoked indirectly through trap
cleanup() { rm -rf "$BUILD"; }
trap cleanup EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM

"$CC" -std=c99 -O2 -Wall -Wextra -Wpedantic -Werror -I"$ROOT" \
    "$ROOT/examples/kv.c" -o "$BUILD/kv"
"$CC" -std=c99 -O2 -Wall -Wextra -Wpedantic -Werror -I"$ROOT" \
    "$ROOT/examples/port.c" -o "$BUILD/port"
"$CC" -std=c99 -O2 -Wall -Wextra -Wpedantic -Werror -I"$ROOT" \
    "$ROOT/examples/max_lines.c" -o "$BUILD/max_lines"
"$CC" -std=c89 -pedantic-errors -O2 -Wall -Wextra -Werror \
    -DSTRICTNUM_NO_STDINT -DSTRICTNUM_NO_64 -I"$ROOT" \
    "$ROOT/examples/max_lines.c" -o "$BUILD/max_lines_c89"
for ex in tokenize hexmask config_ranges; do
    "$CC" -std=c99 -O2 -Wall -Wextra -Wpedantic -Werror -I"$ROOT" \
        "$ROOT/examples/$ex.c" -o "$BUILD/$ex"
    "$CC" -std=c89 -pedantic-errors -O2 -Wall -Wextra -Werror \
        -DSTRICTNUM_NO_STDINT -DSTRICTNUM_NO_64 -I"$ROOT" \
        "$ROOT/examples/$ex.c" -o "$BUILD/${ex}_c89"
done

printf 'workers=8\ntimeout_ms=2500\nmask=ff\noffset=-42\n' | "$BUILD/kv" >"$BUILD/out"
grep -F 'workers    = 8' "$BUILD/out" >/dev/null
grep -F 'timeout_ms = 2500' "$BUILD/out" >/dev/null
grep -F 'mask       = 0xff' "$BUILD/out" >/dev/null
grep -F 'offset     = -42' "$BUILD/out" >/dev/null

# Embedded NUL must reject the whole record; the following line must survive.
if printf 'workers=8\000junk\nworkers=9\n' | "$BUILD/kv" >"$BUILD/nul.out" 2>"$BUILD/nul.err"; then
    echo 'FAIL: kv accepted an embedded NUL record' >&2
    exit 1
fi
grep -F 'embedded NUL byte' "$BUILD/nul.err" >/dev/null
grep -F 'workers    = 9' "$BUILD/nul.out" >/dev/null

# CRLF is accepted, but a bare CR is part of the value and must be rejected.
printf 'workers=8\r\n' | "$BUILD/kv" >"$BUILD/crlf.out"
grep -F 'workers    = 8' "$BUILD/crlf.out" >/dev/null
if printf 'workers=8\r' | "$BUILD/kv" >"$BUILD/bare-cr-eof.out" 2>"$BUILD/bare-cr-eof.err"; then
    echo 'FAIL: kv accepted a bare CR at EOF' >&2
    exit 1
fi
grep -F 'not a valid number' "$BUILD/bare-cr-eof.err" >/dev/null
if printf 'workers=8\r\nworkers=9\rX\n' | "$BUILD/kv" >"$BUILD/bare-cr-line.out" 2>"$BUILD/bare-cr-line.err"; then
    echo 'FAIL: kv accepted a bare CR in a line' >&2
    exit 1
fi
grep -F 'workers    = 8' "$BUILD/bare-cr-line.out" >/dev/null
grep -F 'not a valid number' "$BUILD/bare-cr-line.err" >/dev/null

# An overlong physical line must be drained, not split into fake records.
if {
    i=0
    while [ "$i" -lt 300 ]; do printf x; i=$((i + 1)); done
    printf '\nworkers=7\n'
} | "$BUILD/kv" >"$BUILD/long.out" 2>"$BUILD/long.err"; then
    echo 'FAIL: kv accepted an overlong record' >&2
    exit 1
fi
grep -F 'record exceeds' "$BUILD/long.err" >/dev/null
grep -F 'workers    = 7' "$BUILD/long.out" >/dev/null
"$BUILD/port" 8080 >"$BUILD/port.out"
grep -F 'port = 8080' "$BUILD/port.out" >/dev/null
if "$BUILD/port" 70000 >/dev/null 2>&1; then
    echo 'FAIL: port example accepted an out-of-range port' >&2
    exit 1
fi
if "$BUILD/port" 0 >/dev/null 2>"$BUILD/port0.err"; then
    echo 'FAIL: port example accepted port zero' >&2
    exit 1
fi
grep -F 'number out of range' "$BUILD/port0.err" >/dev/null

TUTORIAL="$ROOT/docs/TUTORIAL.md"
# Every "$ ./port ARG" transcript in the tutorial must match real output.
awk '/^\$ \.\/port /{arg=$3; next} arg!="" {print arg "\t" $0; arg=""}' \
    "$TUTORIAL" >"$BUILD/port.expected"
[ -s "$BUILD/port.expected" ] || { echo 'FAIL: no port transcript in the tutorial' >&2; exit 1; }
while IFS=$(printf '\t') read -r arg want; do
    got=$("$BUILD/port" "$arg" 2>&1 || true)
    if [ "$got" != "$want" ]; then
        echo "FAIL: tutorial transcript for './port $arg' is stale" >&2
        echo "  doc:    $want" >&2
        echo "  actual: $got" >&2
        exit 1
    fi
done <"$BUILD/port.expected"

# The max-lines example accepts LF/CRLF and a final line without LF.
printf '12\r\n-4\r\n31' | "$BUILD/max_lines" >"$BUILD/max.out"
grep -F 'maximum = 31' "$BUILD/max.out" >/dev/null

# An embedded NUL must not make strlen-like prefix acceptance possible.
if printf '42\000junk\n' | "$BUILD/max_lines" >"$BUILD/max-nul.out" 2>"$BUILD/max-nul.err"; then
    echo 'FAIL: max_lines accepted a record containing an embedded NUL' >&2
    exit 1
fi
[ ! -s "$BUILD/max-nul.out" ]
grep -F 'not a valid number' "$BUILD/max-nul.err" >/dev/null

# An overlong line is rejected as one record, never split into fake lines.
if {
    i=0
    while [ "$i" -lt 160 ]; do printf 7; i=$((i + 1)); done
    printf '\n'
} | "$BUILD/max_lines" >"$BUILD/max-long.out" 2>"$BUILD/max-long.err"; then
    echo 'FAIL: max_lines accepted an overlong line' >&2
    exit 1
fi
[ ! -s "$BUILD/max-long.out" ]
grep -F 'line exceeds' "$BUILD/max-long.err" >/dev/null

if : | "$BUILD/max_lines" >"$BUILD/max-empty.out" 2>"$BUILD/max-empty.err"; then
    echo 'FAIL: max_lines accepted an empty file' >&2
    exit 1
fi

# tokenize: in-place list parsing with the prefix scan.
"$BUILD/tokenize" 10,-20,30 >"$BUILD/tok.out"
grep -F '3 numbers, sum = 20' "$BUILD/tok.out" >/dev/null
"$BUILD/tokenize" 7 | grep -F '1 numbers, sum = 7' >/dev/null
for bad in '10,,30' '10,20,' ',5' '10;20' '' '10,99999999999' ' 1'; do
    if "$BUILD/tokenize" "$bad" >/dev/null 2>&1; then
        echo "FAIL: tokenize accepted '$bad'" >&2
        exit 1
    fi
done
"$BUILD/tokenize" 10,,30 2>&1 | grep -F 'item 2 at offset 3: not a valid number' >/dev/null
"$BUILD/tokenize" 10,99999999999 2>&1 | grep -F 'number out of range' >/dev/null

# hexmask: explicit optional prefix.
[ "$("$BUILD/hexmask" 0xFF)" = 'mask = 0x000000ff' ]
[ "$("$BUILD/hexmask" ff)" = 'mask = 0x000000ff' ]
[ "$("$BUILD/hexmask" 0Xa)" = 'mask = 0x0000000a' ]
for bad in 0x 0xfg g 0x1ffffffff '' ' ff'; do
    if "$BUILD/hexmask" "$bad" >/dev/null 2>&1; then
        echo "FAIL: hexmask accepted '$bad'" >&2
        exit 1
    fi
done
"$BUILD/hexmask" 0xfg 2>&1 | grep -F 'at offset 3' >/dev/null

# config_ranges: per-setting bounds are part of the parse.
"$BUILD/config_ranges" workers=8 timeout_ms=2500 port=8080 >"$BUILD/cfg.out"
grep -F 'workers = 8' "$BUILD/cfg.out" >/dev/null
grep -F 'port = 8080' "$BUILD/cfg.out" >/dev/null
for bad in workers=0 workers=257 port=0 port=65536 port=http timeout_ms=9 colour=3 workers; do
    if "$BUILD/config_ranges" "$bad" >/dev/null 2>&1; then
        echo "FAIL: config_ranges accepted '$bad'" >&2
        exit 1
    fi
done
"$BUILD/config_ranges" workers=0 2>&1 | grep -F 'number out of range (valid: 1..256)' >/dev/null

# C++ example (skipped, with a note, when there is no C++ compiler).
if command -v "$CXX" >/dev/null 2>&1; then
    "$CXX" -std=c++98 -O2 -Wall -Wextra -Werror -I"$ROOT" \
        "$ROOT/examples/cpp_string.cpp" -o "$BUILD/cpp_string"
    "$BUILD/cpp_string" '  42 ' 8080 x >"$BUILD/cpp.out"
    grep -F '"  42 ": strict: not a valid number; trimmed: 42; port: not a valid number' "$BUILD/cpp.out" >/dev/null
    grep -F '"8080": strict: 8080; trimmed: 8080; port: 8080' "$BUILD/cpp.out" >/dev/null
    grep -F '"x": strict: not a valid number; trimmed: not a valid number at 0' "$BUILD/cpp.out" >/dev/null
else
    echo 'SKIP: no C++ compiler; cpp_string example not run'
fi

echo 'examples: compile and runtime boundary tests passed'
