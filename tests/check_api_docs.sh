#!/bin/sh
# D3 acceptance: every public symbol in the header inventory is documented in
# docs/API.md, and docs/API.md names no symbol that does not exist.
#
#   sh tests/check_api_docs.sh
set -eu
LC_ALL=C
export LC_ALL
ROOT=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
INV="$ROOT/docs/api-inventory.txt"
DOC="$ROOT/docs/API.md"
WORK=$(mktemp -d "${TMPDIR:-/tmp}/strictnum-apidocs.XXXXXX")
WORK=$(CDPATH='' cd -- "$WORK" && pwd -P)
# shellcheck disable=SC2317 # invoked indirectly through trap
cleanup() { rm -rf "$WORK"; }
trap cleanup EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM
status=0

# --- Symbols the inventory says are public ----------------------------------
{
    sed -n '/^\[functions\]/,/^\[types\]/p' "$INV" | sed -n 's/^\(sn_[a-z0-9_]*\)(.*$/\1/p'
    sed -n '/^\[types\]/,/^\[enum/p' "$INV" | grep '^sn_'
    sed -n '/^\[enum sn_status\]/,/^\[macros/p' "$INV" | sed -n 's/^\(SN_[A-Z0-9_]*\) = .*$/\1/p'
    sed -n '/^\[macros defined/,$p' "$INV" | grep -E '^(SN_|STRICTNUM_)'
} | sort -u >"$WORK/public.txt"

# --- Symbols named in the reference ------------------------------------------
# The reference documents the parsers as families (sn_parse_T..., sn_scan_T) and also
# lists every concrete name in a table, so concrete names appear literally.
grep -oE '(sn_[a-z0-9_]*[a-z0-9]|SN_[A-Z0-9_]*[A-Z0-9]|STRICTNUM_[A-Z0-9_]*[A-Z0-9])' "$DOC" |
    sort -u >"$WORK/documented.txt"

missing=$(comm -23 "$WORK/public.txt" "$WORK/documented.txt")
if [ -n "$missing" ]; then
    echo 'FAIL: public symbols missing from docs/API.md:' >&2
    echo "$missing" >&2
    status=1
fi

# Names in the page that are not public. The family placeholders (sn_parse_T,
# which the token regex reads as 'sn_parse') and the internal-prefix warning
# text are allowed.
unknown=$(comm -13 "$WORK/public.txt" "$WORK/documented.txt" |
    grep -v -e '^sn_parse$' -e '^sn_parse_z$' -e '^sn_scan$' -e '^SN_DETAIL$' -e '^SN_DETAIL_' -e '^STRICTNUM_H$' -e '^strictnum_detail' || true)
if [ -n "$unknown" ]; then
    echo 'FAIL: docs/API.md names symbols that are not in the header inventory:' >&2
    echo "$unknown" >&2
    status=1
fi

if [ "$status" -eq 0 ]; then
    echo "api docs: $(wc -l <"$WORK/public.txt" | tr -d ' ') public symbols, all documented; no unknown symbols"
fi
exit "$status"
