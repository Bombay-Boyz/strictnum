#!/bin/sh
# Meson support: configure the repository itself, install it into a staging
# directory, and consume it as a dependency and as a subproject.
#
# Exit status: 0 pass, 1 fail, 77 skipped (meson or ninja unavailable).
set -eu
ROOT=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
for tool in meson ninja; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "SKIP: $tool not installed"
        exit 77
    fi
done
WORK=$(mktemp -d "${TMPDIR:-/tmp}/strictnum-meson.XXXXXX")
WORK=$(CDPATH='' cd -- "$WORK" && pwd -P)
# shellcheck disable=SC2317 # invoked indirectly through trap
cleanup() { rm -rf "$WORK"; }
trap cleanup EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM
fail() { echo "FAIL: $*" >&2; exit 1; }

# 1. The project installs the header and a pkg-config file.
meson setup "$WORK/build" "$ROOT" --prefix=/usr >"$WORK/setup.log" 2>&1 ||
    { cat "$WORK/setup.log" >&2; fail 'meson setup failed'; }
DESTDIR="$WORK/stage" meson install -C "$WORK/build" >"$WORK/install.log" 2>&1 ||
    { cat "$WORK/install.log" >&2; fail 'meson install failed'; }
[ -f "$WORK/stage/usr/include/strictnum/strictnum.h" ] || fail 'header was not installed'
cmp -s "$ROOT/strictnum.h" "$WORK/stage/usr/include/strictnum/strictnum.h" ||
    fail 'installed header differs from the source header'
pc=$(find "$WORK/stage" -name strictnum.pc | head -n 1)
[ -n "$pc" ] || fail 'strictnum.pc was not installed'
grep -F 'Version: 1.' "$pc" >/dev/null || fail 'pkg-config version missing'
echo '  ok: install (header + strictnum.pc)'

# 2. A consumer uses it as a subproject through the declared dependency.
mkdir -p "$WORK/app/subprojects"
ln -s "$ROOT" "$WORK/app/subprojects/strictnum"
cat >"$WORK/app/meson.build" <<'M'
project('app', 'c', default_options: ['c_std=c99', 'warning_level=3', 'werror=true'])
dep = dependency('strictnum', fallback: ['strictnum', 'strictnum_dep'])
test('smoke', executable('smoke', 'main.c', dependencies: dep))
M
cat >"$WORK/app/main.c" <<'C'
#include <strictnum.h>
int main(void)
{
    sn_u16 v = 0;
    return sn_parse_u16_z("8080", &v) == SN_OK && v == 8080u ? 0 : 1;
}
C
meson setup "$WORK/appbuild" "$WORK/app" >"$WORK/app.log" 2>&1 ||
    { cat "$WORK/app.log" >&2; fail 'consumer meson setup failed'; }
meson test -C "$WORK/appbuild" >"$WORK/test.log" 2>&1 ||
    { cat "$WORK/test.log" >&2; fail 'consumer test failed'; }
echo '  ok: subproject consumer'
echo 'meson checks passed'
