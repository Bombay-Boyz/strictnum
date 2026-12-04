#!/bin/sh
# Print a reproducible environment record for release evidence: commit, ref,
# toolchain identities and versions, target triples, and the skip ledger.
#
#   sh tests/collect_evidence.sh <job-name> [ledger-file] > evidence-<job>.txt
#
# This records WHAT ran; it does not decide pass/fail (the CI job does).
set -eu
ROOT=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
JOB=${1:-unnamed}
LEDGER=${2:-}

tool() { # tool <label> <command> [args...]
    t_label=$1; shift
    if command -v "$1" >/dev/null 2>&1; then
        printf '%-14s %s\n' "$t_label" "$("$@" 2>&1 | head -n 1)"
    else
        printf '%-14s %s\n' "$t_label" '(not installed)'
    fi
}

major=$(sed -n 's/^#define STRICTNUM_VERSION_MAJOR[[:space:]]*//p' "$ROOT/strictnum.h")
minor=$(sed -n 's/^#define STRICTNUM_VERSION_MINOR[[:space:]]*//p' "$ROOT/strictnum.h")
patch=$(sed -n 's/^#define STRICTNUM_VERSION_PATCH[[:space:]]*//p' "$ROOT/strictnum.h")

echo "strictnum release evidence"
echo "job            $JOB"
echo "version        $major.$minor.$patch (from strictnum.h)"
echo "commit         ${GITHUB_SHA:-$(git -C "$ROOT" rev-parse HEAD 2>/dev/null || echo unknown)}"
echo "ref            ${GITHUB_REF:-$(git -C "$ROOT" describe --tags --always 2>/dev/null || echo unknown)}"
if [ -n "${GITHUB_RUN_ID:-}" ]; then
    echo "run            ${GITHUB_SERVER_URL:-}/${GITHUB_REPOSITORY:-}/actions/runs/$GITHUB_RUN_ID"
else
    echo "run            local"
fi
echo "date (UTC)     $(date -u '+%Y-%m-%dT%H:%M:%SZ')"
echo "host           $(uname -srm 2>/dev/null || echo unknown)"
echo "header sha256  $( (sha256sum "$ROOT/strictnum.h" 2>/dev/null || shasum -a 256 "$ROOT/strictnum.h") | cut -d' ' -f1)"
echo "--- toolchains"
tool cc "${CC:-cc}" --version
tool c++ "${CXX:-c++}" --version
tool gcc gcc --version
tool clang clang --version
tool cmake cmake --version
tool pkg-config pkg-config --version
tool python3 python3 --version
tool qemu qemu-ppc --version
echo "--- target triples"
for c in "${CC:-cc}" gcc clang; do
    if command -v "$c" >/dev/null 2>&1; then
        printf '%-14s %s\n' "$c" "$("$c" -dumpmachine 2>/dev/null || echo unknown)"
    fi
done
echo "--- environment knobs"
for v in REQUIRE_SANITIZERS REQUIRE_32BIT REQUIRE_FUZZER REQUIRE_CROSS RUN_FUZZER FUZZ_RUNS FUZZ_SEED STRICT_SKIPS ALLOW_SKIPS STRICT_ANALYSIS; do
    val=$(printenv "$v" 2>/dev/null) || val='<unset>'
    printf '%-18s %s\n' "$v" "$val"
done
if [ -n "$LEDGER" ] && [ -f "$LEDGER" ]; then
    echo "--- stages executed"
    grep '^STAGE ' "$LEDGER" | sed 's/^STAGE /  /'
    echo "--- skipped checks (a skip is not a pass)"
    if grep '^SKIP ' "$LEDGER"; then :; else echo '  (none)'; fi
fi
