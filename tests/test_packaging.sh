#!/bin/sh
# Build and consume the in-tree package-manager recipes against the checked-out
# source: Conan 2 (packaging/conan) and a vcpkg overlay port (packaging/vcpkg).
#
#   VCPKG_ROOT=/path/to/bootstrapped/vcpkg sh tests/test_packaging.sh
#
# Each manager is tested only if available; with REQUIRE_PACKAGING=1 a missing
# manager is a failure. Exit status: 0 pass, 1 fail, 77 nothing available.
# Needs no network access beyond what the managers use to fetch their own tools.
set -eu
ROOT=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
WORK=$(mktemp -d "${TMPDIR:-/tmp}/strictnum-pkg.XXXXXX")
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
ran=0

missing() {
    echo "SKIP[packaging]: $*"
    [ -z "${STRICTNUM_LEDGER:-}" ] || echo "SKIP packaging $*" >>"$STRICTNUM_LEDGER"
    [ "${REQUIRE_PACKAGING:-0}" != 1 ] || fail "REQUIRE_PACKAGING=1 but: $*"
}

echo '== Conan 2 recipe =='
if command -v conan >/dev/null 2>&1; then
    # -nr: hermetic; never contact a remote. The recipe has no dependencies.
    conan create "$ROOT/packaging/conan" --build=missing -nr >"$WORK/conan.log" 2>&1 ||
        { cat "$WORK/conan.log" >&2; fail 'conan create failed'; }
    grep -q 'test package.*Running test' "$WORK/conan.log" ||
        fail 'conan test_package did not run'
    echo '  ok: conan create + test_package'
    ran=1
else
    missing 'conan not installed'
fi

echo '== vcpkg overlay port =='
if [ -n "${VCPKG_ROOT:-}" ] && [ -x "$VCPKG_ROOT/vcpkg" ]; then
    triplet=${VCPKG_TRIPLET:-}
    if [ -z "$triplet" ]; then
        case "$(uname -s)-$(uname -m)" in
            Linux-x86_64) triplet=x64-linux ;;
            Linux-aarch64) triplet=arm64-linux ;;
            Darwin-arm64) triplet=arm64-osx ;;
            Darwin-x86_64) triplet=x64-osx ;;
            *) fail 'set VCPKG_TRIPLET for this platform' ;;
        esac
    fi
    inst="$WORK/vcpkg installed"
    "$VCPKG_ROOT/vcpkg" install strictnum --triplet="$triplet" \
        --overlay-ports="$ROOT/packaging/vcpkg/ports" \
        --x-install-root="$inst" --x-buildtrees-root="$WORK/buildtrees" \
        --x-packages-root="$WORK/packages" --disable-metrics >"$WORK/vcpkg.log" 2>&1 ||
        { cat "$WORK/vcpkg.log" >&2; fail 'vcpkg install failed'; }
    for f in "include/strictnum/strictnum.h" "share/strictnum/copyright" \
             "share/strictnum/strictnumConfig.cmake" "share/pkgconfig/strictnum.pc"; do
        [ -f "$inst/$triplet/$f" ] || fail "vcpkg package is missing $f"
    done
    # Consume exactly as a vcpkg user would: toolchain file + find_package.
    cp -R "$ROOT/tests/cmake_consumer" "$WORK/consumer-src"
    cmake -S "$WORK/consumer-src" -B "$WORK/consumer" -DSTRICTNUM_CONSUMER_MODE=package \
        -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
        -DVCPKG_TARGET_TRIPLET="$triplet" -DVCPKG_INSTALLED_DIR="$inst" \
        -DVCPKG_MANIFEST_MODE=OFF >"$WORK/consumer.log" 2>&1 ||
        { cat "$WORK/consumer.log" >&2; fail 'vcpkg consumer configure failed'; }
    cmake --build "$WORK/consumer" >>"$WORK/consumer.log" 2>&1 ||
        { cat "$WORK/consumer.log" >&2; fail 'vcpkg consumer build failed'; }
    (cd "$WORK/consumer" && ctest --output-on-failure >/dev/null) || fail 'vcpkg consumer tests failed'
    echo '  ok: vcpkg install + consumer'
    ran=1
else
    missing 'VCPKG_ROOT does not point to a bootstrapped vcpkg'
fi

[ "$ran" -eq 1 ] || exit 77
echo 'packaging: all available recipes passed'
