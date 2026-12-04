#!/bin/sh
# Install / relocation / layout matrix for the CMake package and pkg-config
# file. Every scenario installs into a prefix whose path contains a space,
# then consumes the result from a clean directory outside the repository.
#
# Scenarios:
#   1. non-default prefix containing a space
#   2. the same install after the prefix is MOVED (the old path is gone)
#   3. DESTDIR staging, then consuming the staged tree as a relocated prefix
#   4. install-time prefix override (cmake --install --prefix)
#   5. non-default include directory (CMAKE_INSTALL_INCLUDEDIR)
#   6. architecture-independence: a -m32 consumer finds a package that was
#      installed with a Debian-multiarch-style prefix (skipped without -m32)
#
# Checked in every scenario: exact installed file set, no build-machine path
# in any installed file, pkg-config and CMake consumers, both documented
# include spellings, and the include directory the exported target resolves.
#
# Exit status: 0 pass, 1 fail, 77 skipped (CMake or pkg-config unavailable).
set -eu
ROOT=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
CC=${CC:-cc}
SRC_CONSUMER="$ROOT/tests/cmake_consumer"

if ! command -v cmake >/dev/null 2>&1; then
    echo 'SKIP: cmake not installed'
    exit 77
fi
if ! command -v pkg-config >/dev/null 2>&1; then
    echo 'SKIP: pkg-config not installed'
    exit 77
fi

WORK=$(mktemp -d "${TMPDIR:-/tmp}/strictnum-install.XXXXXX")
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
step() { echo "== $* =="; }

header_version=$(sed -n 's/^#define STRICTNUM_VERSION_MAJOR[[:space:]]*//p' "$ROOT/strictnum.h").$(sed -n 's/^#define STRICTNUM_VERSION_MINOR[[:space:]]*//p' "$ROOT/strictnum.h").$(sed -n 's/^#define STRICTNUM_VERSION_PATCH[[:space:]]*//p' "$ROOT/strictnum.h")

# Canonical physical path (resolves symlinks such as macOS /var -> /private/var).
physical() { (CDPATH='' cd -- "$1" && pwd -P); }

# configure_install <build-dir> <prefix> [extra cmake args...]
configure_build() {
    cb_dir=$1; cb_prefix=$2; shift 2
    cmake -S "$ROOT" -B "$cb_dir" -DCMAKE_INSTALL_PREFIX="$cb_prefix" \
        -DSTRICTNUM_BUILD_TESTS=OFF "$@" >"$cb_dir.log" 2>&1 ||
        { cat "$cb_dir.log" >&2; fail "configure failed ($cb_dir)"; }
    cmake --build "$cb_dir" >>"$cb_dir.log" 2>&1 ||
        { cat "$cb_dir.log" >&2; fail "build failed ($cb_dir)"; }
}

# assert_layout <prefix> <include-subdir>
assert_layout() {
    al_prefix=$1; al_inc=$2
    (cd "$al_prefix" && find . -type f | sed 's|^\./||' | sort) >"$WORK/files.actual"
    {
        echo "$al_inc/strictnum/strictnum.h"
        echo "share/cmake/strictnum/strictnumConfig.cmake"
        echo "share/cmake/strictnum/strictnumConfigVersion.cmake"
        echo "share/cmake/strictnum/strictnumTargets.cmake"
        echo "share/pkgconfig/strictnum.pc"
    } | sort >"$WORK/files.expected"
    if ! cmp -s "$WORK/files.expected" "$WORK/files.actual"; then
        diff "$WORK/files.expected" "$WORK/files.actual" >&2 || true
        fail "unexpected installed file set under $al_prefix"
    fi
}

# assert_no_leaks <prefix> <forbidden-string>...
# No installed file may mention a build-machine path.
assert_no_leaks() {
    nl_prefix=$1; shift
    for nl_bad in "$@"; do
        [ -n "$nl_bad" ] || continue
        if grep -rIF -- "$nl_bad" "$nl_prefix" >/dev/null 2>&1; then
            grep -rIF -- "$nl_bad" "$nl_prefix" >&2 || true
            fail "installed files leak the path: $nl_bad"
        fi
    done
}

# consume <label> <prefix> <include-subdir> [extra consumer cmake args...]
consume() {
    c_label=$1; c_prefix=$2; c_inc=$3; shift 3
    c_phys=$(physical "$c_prefix")
    c_dir="$WORK/consumer $c_label"
    mkdir -p "$c_dir"

    # --- CMake package consumer, built from a copy outside the repo ------
    cp -R "$SRC_CONSUMER" "$c_dir/src"
    cmake -S "$c_dir/src" -B "$c_dir/build" -DSTRICTNUM_CONSUMER_MODE=package \
        -DCMAKE_PREFIX_PATH="$c_prefix" "$@" >"$c_dir/configure.log" 2>&1 ||
        { cat "$c_dir/configure.log" >&2; fail "[$c_label] find_package consumer configure failed"; }
    cmake --build "$c_dir/build" >"$c_dir/build.log" 2>&1 ||
        { cat "$c_dir/build.log" >&2; fail "[$c_label] find_package consumer build failed"; }
    (cd "$c_dir/build" && ctest --output-on-failure >"$c_dir/ctest.log" 2>&1) ||
        { cat "$c_dir/ctest.log" >&2; fail "[$c_label] find_package consumer tests failed"; }
    # The exported target must point inside THIS prefix and nowhere else.
    c_iface=$(sed -n 's/^-- STRICTNUM_INTERFACE_INCLUDES=//p' "$c_dir/configure.log")
    case $c_iface in
        *"$c_prefix/$c_inc"*) ;;
        *) fail "[$c_label] exported include dirs '$c_iface' do not point into '$c_prefix/$c_inc'" ;;
    esac
    # --- pkg-config: query and compile using ONLY the returned flags -------
    c_pcdir="$c_prefix/share/pkgconfig"
    PKG_CONFIG_PATH="$c_pcdir" pkg-config --exists strictnum ||
        fail "[$c_label] pkg-config cannot find strictnum"
    c_ver=$(PKG_CONFIG_PATH="$c_pcdir" pkg-config --modversion strictnum)
    [ "$c_ver" = "$header_version" ] ||
        fail "[$c_label] pkg-config version '$c_ver' != header version '$header_version'"
    c_flags=$(PKG_CONFIG_PATH="$c_pcdir" pkg-config --cflags strictnum)
    # pkg-config shell-escapes spaces; evaluate the way a build system does.
    eval "set -- $c_flags"
    [ "$#" -eq 1 ] || fail "[$c_label] expected one -I flag, got: $c_flags"
    c_incdir=${1#-I}
    [ -f "$c_incdir/strictnum.h" ] ||
        fail "[$c_label] pkg-config include dir has no strictnum.h: $c_incdir"
    c_incphys=$(physical "$c_incdir")
    [ "$c_incphys" = "$c_phys/$c_inc/strictnum" ] ||
        fail "[$c_label] pkg-config resolves '$c_incphys', expected '$c_phys/$c_inc/strictnum'"
    # shellcheck disable=SC2086 # CONSUME_CCFLAGS is a deliberate word list
    "$CC" -std=c99 -Wall -Wextra -Werror ${CONSUME_CCFLAGS:-} "$@" \
        "$SRC_CONSUMER/main.c" -o "$c_dir/pc_consumer" ||
        fail "[$c_label] consumer using only pkg-config flags failed to build"
    "$c_dir/pc_consumer" || fail "[$c_label] pkg-config consumer failed at runtime"

    # --- second include spelling: <strictnum/strictnum.h> via prefix -I ---
    printf '#include <strictnum/strictnum.h>\nint main(void){sn_u8 v=0;return sn_parse_u8_z("7",&v)==SN_OK&&v==7u?0:1;}\n' >"$c_dir/spelling.c"
    # shellcheck disable=SC2086 # CONSUME_CCFLAGS is a deliberate word list
    "$CC" -std=c99 -Wall -Wextra -Werror ${CONSUME_CCFLAGS:-} -I"$c_prefix/$c_inc" \
        "$c_dir/spelling.c" -o "$c_dir/spelling" ||
        fail "[$c_label] <strictnum/strictnum.h> spelling failed"
    "$c_dir/spelling" || fail "[$c_label] spelling consumer failed at runtime"

    echo "  ok: $c_label"
}

# ---- Scenario 1 & 2: space in prefix, then move it ------------------------
step 'Scenario 1: install into a prefix containing a space'
P1="$WORK/prefix one/inst"
configure_build "$WORK/b1" "$P1"
cmake --install "$WORK/b1" >"$WORK/i1.log" 2>&1 || { cat "$WORK/i1.log" >&2; fail 'install failed'; }
assert_layout "$P1" include
assert_no_leaks "$P1" "$ROOT" "$WORK/b1" "$P1"
consume spaces "$P1" include

step 'Scenario 2: move the installed prefix; old location is removed'
P2="$WORK/moved prefix/relocated"
mkdir -p "$WORK/moved prefix"
mv "$P1" "$P2"
[ ! -e "$P1" ] || fail 'old prefix still exists after move'
consume moved "$P2" include

# ---- Scenario 3: DESTDIR staging ------------------------------------------
step 'Scenario 3: DESTDIR staging, then consume the staged tree'
FAKE_PREFIX=/opt/strictnum-destdir-test
configure_build "$WORK/b3" "$FAKE_PREFIX"
DESTDIR="$WORK/stage dir" cmake --install "$WORK/b3" >"$WORK/i3.log" 2>&1 ||
    { cat "$WORK/i3.log" >&2; fail 'DESTDIR install failed'; }
STAGED="$WORK/stage dir$FAKE_PREFIX"
assert_layout "$STAGED" include
assert_no_leaks "$STAGED" "$ROOT" "$WORK/b3" "$WORK/stage dir" "$FAKE_PREFIX"
consume destdir "$STAGED" include

# ---- Scenario 4: install-time prefix override -----------------------------
step 'Scenario 4: cmake --install --prefix override'
P4="$WORK/override prefix"
cmake --install "$WORK/b3" --prefix "$P4" >"$WORK/i4.log" 2>&1 ||
    { cat "$WORK/i4.log" >&2; fail 'install --prefix failed'; }
assert_layout "$P4" include
assert_no_leaks "$P4" "$ROOT" "$WORK/b3" "$FAKE_PREFIX"
consume override "$P4" include

# ---- Scenario 5: non-default include directory ----------------------------
step 'Scenario 5: non-default include directory'
P5="$WORK/prefix five"
configure_build "$WORK/b5" "$P5" -DCMAKE_INSTALL_INCLUDEDIR=include/vendored
cmake --install "$WORK/b5" >"$WORK/i5.log" 2>&1 || { cat "$WORK/i5.log" >&2; fail 'install failed'; }
assert_layout "$P5" include/vendored
assert_no_leaks "$P5" "$ROOT" "$WORK/b5" "$P5"
consume incdir "$P5" include/vendored

# ---- Scenario 6: architecture independence --------------------------------
step 'Scenario 6: -m32 consumer finds a package installed under /usr (multiarch)'
printf 'int main(void){return 0;}\n' >"$WORK/probe.c"
if "$CC" -m32 "$WORK/probe.c" -o "$WORK/probe32" >/dev/null 2>&1 && "$WORK/probe32" >/dev/null 2>&1; then
    configure_build "$WORK/b6" /usr
    DESTDIR="$WORK/stage6" cmake --install "$WORK/b6" >"$WORK/i6.log" 2>&1 ||
        { cat "$WORK/i6.log" >&2; fail 'DESTDIR /usr install failed'; }
    assert_layout "$WORK/stage6/usr" include
    CONSUME_CCFLAGS=-m32 consume multiarch-m32 "$WORK/stage6/usr" include \
        -DCMAKE_C_FLAGS=-m32 -DSTRICTNUM_CONSUMER_C_ONLY=ON
else
    echo 'SKIP[32bit]: no working -m32 toolchain; multiarch consumer check not run'
    [ -z "${STRICTNUM_LEDGER:-}" ] || echo 'SKIP 32bit multiarch -m32 consumer check' >>"$STRICTNUM_LEDGER"
    [ "${REQUIRE_32BIT:-0}" != 1 ] || fail 'REQUIRE_32BIT=1 but -m32 is unavailable'
fi

echo 'install matrix: all scenarios passed'
