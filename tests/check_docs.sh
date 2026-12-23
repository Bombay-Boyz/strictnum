#!/bin/sh
# Extracts fenced code blocks from the documentation and verifies them.
#
#   ```c          snippet: compiled as C99 and as C89 (-pedantic-errors)
#   ```cpp        snippet: compiled as C++98 and as C++17
#   ```c run      complete program: compiled as C89 AND RUN; must exit 0
#   ```cpp17 run  complete C++17 program: compiled AND RUN; must exit 0
#
# Programs marked "run" are the examples in docs/migration.md and are
# self-checking (they exit non-zero if an expectation fails), so a documented
# claim that stops being true fails documentation CI. Complete shipped
# examples are linked and run separately by tests/test_examples.sh.
#
#   sh tests/check_docs.sh            (run from the repository root)
set -u
root=$(cd "$(dirname "$0")/.." && pwd)
tmp=$(mktemp -d "${TMPDIR:-/tmp}/strictnum-docs.XXXXXX")
# shellcheck disable=SC2317 # invoked indirectly through trap
cleanup() { rm -rf "$tmp"; }
trap cleanup EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM

CC=${CC:-cc}
CXX=${CXX:-c++}
fail=0
count=0
ran=0

for doc in "$root/README.md" "$root"/docs/*.md "$root"/docs/project/*.md; do
    [ -f "$doc" ] || continue
    base=$(basename "$doc" .md)
    # Split into one file per fenced block: <base>_<n>.c or .cpp
    # Fences may be indented (inside list items); the indentation is stripped
    # from the block's lines so the extracted program is plain source.
    awk -v dir="$tmp" -v base="$base" '
        {
            line = $0
            if (match(line, /^ *```/)) {
                indent = RLENGTH - 3
                tag = substr(line, RLENGTH + 1)
                if (inb) { inb = 0; next }
                if (tag == "c run")     { inb = 1; n++; out = sprintf("%s/%s_%03d.run.c", dir, base, n); next }
                if (tag == "cpp17 run") { inb = 1; n++; out = sprintf("%s/%s_%03d.run.cc17", dir, base, n); next }
                if (tag == "c")         { inb = 1; n++; out = sprintf("%s/%s_%03d.c", dir, base, n); next }
                if (tag == "cpp")       { inb = 1; n++; out = sprintf("%s/%s_%03d.cpp", dir, base, n); next }
                inb = 0; skip = 1; next
            }
            if (inb) {
                sub("^ {0," indent "}", "", line)
                print line > out
            }
        }
    ' "$doc"
done

# Relative Markdown links must resolve to existing files.
for doc in "$root"/*.md "$root"/docs/*.md "$root"/docs/project/*.md "$root"/tests/vectors/README.md "$root"/packaging/README.md; do
    [ -f "$doc" ] || continue
    dir=$(dirname "$doc")
    # Extract (target) from [text](target), drop anchors, skip URLs and mailto.
    sed -n 's/.*\](\([^)]*\)).*/\1/p' "$doc" | sed 's/#.*$//' |
        grep -v -e '^$' -e '^[a-z][a-z0-9+.-]*:' >"$tmp/links" || true
    while IFS= read -r target; do
        if [ ! -e "$dir/$target" ]; then
            echo "FAIL: broken link in ${doc#"$root"/}: $target"
            fail=1
        fi
    done <"$tmp/links"
done

for f in "$tmp"/*.c; do
    [ -f "$f" ] || continue
    count=$((count + 1))
    if ! $CC -std=c99 -pedantic -Wall -Wextra -Wno-unused-function -I"$root" -c "$f" -o "$f.o" 2>"$f.err"; then
        echo "FAIL: $(basename "$f")"; cat "$f.err"; fail=1
    elif [ -s "$f.err" ]; then
        echo "WARN: $(basename "$f")"; cat "$f.err"; fail=1
    fi
    # Also prove the same snippet is valid C89 (the header's stated floor).
    if ! $CC -std=c89 -pedantic-errors -Wall -Wextra -Wno-unused-function -I"$root" -c "$f" -o "$f.o89" 2>"$f.c89.err"; then
        echo "FAIL (C89 compatibility): $(basename "$f")"
        cat "$f.c89.err"
        fail=1
    elif [ -s "$f.c89.err" ]; then
        echo "WARN (C89 compatibility): $(basename "$f")"
        cat "$f.c89.err"
        fail=1
    fi
    case $f in
    *.run.c)
        if ! $CC -std=c89 -pedantic-errors -Wall -Wextra -Wno-unused-function -I"$root" "$f" -o "$f.bin" 2>"$f.link.err"; then
            echo "FAIL (link): $(basename "$f")"; cat "$f.link.err"; fail=1
        elif ! "$f.bin" >"$f.out" 2>&1; then
            echo "FAIL (run): $(basename "$f") exited non-zero"; cat "$f.out"; fail=1
        else
            ran=$((ran + 1))
        fi
        ;;
    esac
done
for f in "$tmp"/*.cpp; do
    [ -f "$f" ] || continue
    count=$((count + 1))
    if ! $CXX -std=c++98 -Wall -Wextra -Wno-unused-function -I"$root" -c "$f" -o "$f.cxx98.o" 2>"$f.cxx98.err"; then
        echo "FAIL (C++98): $(basename "$f")"; cat "$f.cxx98.err"; fail=1
    elif [ -s "$f.cxx98.err" ]; then
        echo "WARN (C++98): $(basename "$f")"; cat "$f.cxx98.err"; fail=1
    fi
    if ! $CXX -std=c++17 -Wall -Wextra -Wno-unused-function -I"$root" -c "$f" -o "$f.cxx17.o" 2>"$f.cxx17.err"; then
        echo "FAIL (C++17): $(basename "$f")"; cat "$f.cxx17.err"; fail=1
    elif [ -s "$f.cxx17.err" ]; then
        echo "WARN (C++17): $(basename "$f")"; cat "$f.cxx17.err"; fail=1
    fi
done

for f in "$tmp"/*.cc17; do
    [ -f "$f" ] || continue
    count=$((count + 1))
    if ! $CXX -std=c++17 -x c++ -Wall -Wextra -Wno-unused-function -I"$root" "$f" -o "$f.bin" 2>"$f.err"; then
        echo "FAIL (C++17 run program): $(basename "$f")"; cat "$f.err"; fail=1
    elif [ -s "$f.err" ]; then
        echo "WARN (C++17 run program): $(basename "$f")"; cat "$f.err"; fail=1
    elif ! "$f.bin" >"$f.out" 2>&1; then
        echo "FAIL (run): $(basename "$f") exited non-zero"; cat "$f.out"; fail=1
    else
        ran=$((ran + 1))
    fi
done

if [ "$fail" -eq 0 ]; then
    echo "docs: $count code blocks compiled cleanly, $ran example programs ran and passed"
else
    echo "docs: problems found"
fi
exit $fail
