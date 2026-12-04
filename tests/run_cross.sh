#!/bin/sh
# Cross-target verification: big-endian RUNTIME tests under qemu-user, and
# embedded COMPILE-ONLY checks (these targets are not executed).
#
#   big-endian runtime : s390x (BE, LP64) and PowerPC32 (BE, ILP32)
#   embedded compile   : AVR ATmega328P (16-bit int), ARM Cortex-M0 (32-bit)
#
# Needs: qemu-user, gcc-s390x-linux-gnu, gcc-powerpc-linux-gnu (with their
# libc6-dev-*-cross packages), gcc-avr + avr-libc, gcc-arm-none-eabi +
# libnewlib-arm-none-eabi. Each missing tool is reported as a skip; set
# REQUIRE_CROSS=1 to turn any skip into a failure (CI does).
set -eu
ROOT=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
WORK=$(mktemp -d "${TMPDIR:-/tmp}/strictnum-cross.XXXXXX")
# Canonical path: macOS TMPDIR ends in '/' and sits behind a symlink, which
# would otherwise give paths containing '//' that CMake normalises away.
WORK=$(CDPATH='' cd -- "$WORK" && pwd -P)
# shellcheck disable=SC2317 # invoked indirectly through trap
cleanup() { rm -rf "$WORK"; }
trap cleanup EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM
VECTORS="$ROOT/tests/vectors/strictnum-vectors-v1.csv"
status=0

skip_or_fail() {
    echo "SKIP[cross]: $*"
    [ -z "${STRICTNUM_LEDGER:-}" ] || echo "SKIP cross $*" >>"$STRICTNUM_LEDGER"
    if [ "${REQUIRE_CROSS:-0}" = 1 ]; then
        echo 'ERROR: REQUIRE_CROSS=1 but a cross target is unavailable' >&2
        status=1
    fi
}

# be_runtime <label> <compiler> <qemu> [extra flags]
be_runtime() {
    br_label=$1; br_cc=$2; br_qemu=$3; shift 3
    if ! command -v "$br_cc" >/dev/null 2>&1 || ! command -v "$br_qemu" >/dev/null 2>&1; then
        skip_or_fail "$br_label: $br_cc or $br_qemu not installed"
        return 0
    fi
    echo "== $br_label (runtime under $br_qemu) =="
    # Prove the target really is big-endian before trusting the result.
    printf '#include <stdio.h>\nint main(void){unsigned x=1; return *(unsigned char*)&x;}\n' >"$WORK/endian.c"
    "$br_cc" -static "$@" "$WORK/endian.c" -o "$WORK/endian" || { status=1; return 0; }
    "$br_qemu" "$WORK/endian" || { echo "FAIL: $br_label is not big-endian" >&2; status=1; return 0; }
    for src in test_strictnum test_portable; do
        "$br_cc" -std=c99 -O2 -Wall -Wextra -Wpedantic -Werror -static "$@" -I"$ROOT" \
            "$ROOT/tests/$src.c" -o "$WORK/$br_label-$src" || { status=1; return 0; }
        "$br_qemu" "$WORK/$br_label-$src" || { echo "FAIL: $br_label $src" >&2; status=1; return 0; }
    done
    "$br_cc" -std=c99 -O2 -Wall -Wextra -Wpedantic -Werror -static "$@" -I"$ROOT" \
        "$ROOT/tests/test_vectors.c" -o "$WORK/$br_label-vectors" || { status=1; return 0; }
    "$br_qemu" "$WORK/$br_label-vectors" "$VECTORS" || { echo "FAIL: $br_label vectors" >&2; status=1; }
}

# embedded_compile <label> <compiler> <size-tool> [flags]
embedded_compile() {
    ec_label=$1; ec_cc=$2; ec_size=$3; shift 3
    if ! command -v "$ec_cc" >/dev/null 2>&1; then
        skip_or_fail "$ec_label: $ec_cc not installed"
        return 0
    fi
    echo "== $ec_label (compile-only; not executed) =="
    for cfg in "" "-DSTRICTNUM_NO_64" "-DSTRICTNUM_NO_STDINT -DSTRICTNUM_NO_64"; do
        # shellcheck disable=SC2086 # cfg is a deliberate word list
        "$ec_cc" -std=c99 -Os -Wall -Wextra -Wpedantic -Werror "$@" $cfg -I"$ROOT" \
            -c "$ROOT/tests/header_hygiene.c" -o "$WORK/$ec_label.o" ||
            { echo "FAIL: $ec_label [$cfg]" >&2; status=1; return 0; }
    done
    "$ec_size" "$WORK/$ec_label.o" | tail -n 1
}

be_runtime s390x s390x-linux-gnu-gcc qemu-s390x
be_runtime powerpc32 powerpc-linux-gnu-gcc qemu-ppc
embedded_compile avr-atmega328p avr-gcc avr-size -mmcu=atmega328p
embedded_compile cortex-m0 arm-none-eabi-gcc arm-none-eabi-size -mcpu=cortex-m0 -mthumb

[ "$status" -eq 0 ] && echo 'cross-target checks passed'
exit "$status"
