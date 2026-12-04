#!/bin/sh
# Source-embedding integration: FetchContent (local source and a real git
# fetch) and add_subdirectory, from a clean external project, in C and C++.
# Uses the same tests/cmake_consumer sources as the installed-package test, so
# the exported target name and include behaviour are checked to be identical.
#
# Exit status: 0 pass, 1 fail, 77 skipped (cmake unavailable).
set -eu
ROOT=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)

if ! command -v cmake >/dev/null 2>&1; then
    echo 'SKIP: cmake not installed'
    exit 77
fi
WORK=$(mktemp -d "${TMPDIR:-/tmp}/strictnum-embed.XXXXXX")
# Canonical path: macOS TMPDIR ends in '/' and sits behind a symlink, which
# would otherwise give paths containing '//' that CMake normalises away.
WORK=$(CDPATH='' cd -- "$WORK" && pwd -P)
# shellcheck disable=SC2317 # invoked indirectly through trap
cleanup() { rm -rf "$WORK"; }
trap cleanup EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM
fail() { echo "FAIL: $*" >&2; exit 1; }

# run_mode <label> <cmake args...>
run_mode() {
    rm_label=$1; shift
    rm_dir="$WORK/$rm_label"
    cp -R "$ROOT/tests/cmake_consumer" "$WORK/src-$rm_label"
    cmake -S "$WORK/src-$rm_label" -B "$rm_dir" "$@" >"$rm_dir.log" 2>&1 ||
        { cat "$rm_dir.log" >&2; fail "[$rm_label] configure failed"; }
    cmake --build "$rm_dir" >>"$rm_dir.log" 2>&1 ||
        { cat "$rm_dir.log" >&2; fail "[$rm_label] build failed"; }
    (cd "$rm_dir" && ctest --output-on-failure >"$rm_dir.ctest" 2>&1) ||
        { cat "$rm_dir.ctest" >&2; fail "[$rm_label] consumer tests failed"; }
    # Embedded builds must not enable install rules or strictnum's own tests.
    grep -E '^STRICTNUM_INSTALL:BOOL=OFF$' "$rm_dir/CMakeCache.txt" >/dev/null ||
        fail "[$rm_label] STRICTNUM_INSTALL is not OFF by default when embedded"
    grep -E '^STRICTNUM_BUILD_TESTS:BOOL=OFF$' "$rm_dir/CMakeCache.txt" >/dev/null ||
        fail "[$rm_label] STRICTNUM_BUILD_TESTS is not OFF by default when embedded"
    echo "  ok: $rm_label"
}

echo '== add_subdirectory =='
run_mode subdirectory -DSTRICTNUM_CONSUMER_MODE=subdirectory -DSTRICTNUM_SOURCE_DIR="$ROOT"

echo '== FetchContent_MakeAvailable (local source directory) =='
run_mode fetchcontent-local -DSTRICTNUM_CONSUMER_MODE=fetchcontent -DSTRICTNUM_SOURCE_DIR="$ROOT"

echo '== FetchContent_MakeAvailable (git fetch of an immutable commit) =='
if command -v git >/dev/null 2>&1 && head=$(git -C "$ROOT" rev-parse --verify HEAD 2>/dev/null); then
    # Fetch from a clone so the test sees exactly the committed tree.
    git clone -q "$ROOT" "$WORK/clone" || fail 'git clone failed'
    run_mode fetchcontent-git -DSTRICTNUM_CONSUMER_MODE=fetchcontent \
        -DSTRICTNUM_GIT_REPOSITORY="file://$WORK/clone" -DSTRICTNUM_GIT_TAG="$head"
else
    echo 'SKIP[git]: git or a committed HEAD is unavailable'
    [ -z "${STRICTNUM_LEDGER:-}" ] || echo 'SKIP git FetchContent git-fetch check' >>"$STRICTNUM_LEDGER"
fi

# Opting in explicitly must still work when embedded.
echo '== explicit opt-in: STRICTNUM_INSTALL=ON when embedded =='
cp -R "$ROOT/tests/cmake_consumer" "$WORK/src-optin"
cmake -S "$WORK/src-optin" -B "$WORK/optin" -DSTRICTNUM_CONSUMER_MODE=subdirectory \
    -DSTRICTNUM_SOURCE_DIR="$ROOT" -DSTRICTNUM_INSTALL=ON >"$WORK/optin.log" 2>&1 ||
    { cat "$WORK/optin.log" >&2; fail 'opt-in configure failed'; }
echo '  ok: opt-in'
echo 'cmake integration: all modes passed'
