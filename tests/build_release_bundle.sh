#!/bin/sh
# Assemble the release bundle from already-built assets and downloaded CI
# evidence. This is the exact logic the release job runs; CI also runs it on
# every pull request (job "release-assets"), so only the final publish call is
# first exercised by a real tag.
#
#   sh tests/build_release_bundle.sh <dist-dir> <evidence-dir> <commit-sha> [owner/repo]
#
# <dist-dir> must already hold strictnum-<version>.tar.gz, strictnum.h, LICENSE
# and SHA256SUMS (from tests/make_release_assets.sh). <evidence-dir> holds the
# per-job artifacts, each containing evidence.txt. Produces in <dist-dir>:
#   release-evidence-<version>.txt   concatenated per-job evidence
#   SHA256SUMS                       now also covering the evidence file
#   notes.md                         version, commit, evidence, platform matrix
#                                    and the curated changelog section
# Fails if there is no evidence, no changelog section, or a checksum mismatch.
set -eu
ROOT=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
DIST=${1:?usage: build_release_bundle.sh <dist-dir> <evidence-dir> <commit-sha> [owner/repo]}
EVID=${2:?missing evidence directory}
SHA=${3:?missing commit sha}
REPO=${4:-Bombay-Boyz/strictnum}

major=$(sed -n 's/^#define STRICTNUM_VERSION_MAJOR[[:space:]]*//p' "$ROOT/strictnum.h")
minor=$(sed -n 's/^#define STRICTNUM_VERSION_MINOR[[:space:]]*//p' "$ROOT/strictnum.h")
patch=$(sed -n 's/^#define STRICTNUM_VERSION_PATCH[[:space:]]*//p' "$ROOT/strictnum.h")
VERSION="$major.$minor.$patch"

for f in "strictnum-$VERSION.tar.gz" strictnum.h LICENSE "strictnum-$VERSION.spdx.json" SHA256SUMS; do
    [ -f "$DIST/$f" ] || { echo "missing asset: $DIST/$f" >&2; exit 1; }
done

sumcheck() {
    if command -v sha256sum >/dev/null 2>&1; then sha256sum "$@"; else shasum -a 256 "$@"; fi
}

# --- evidence ----------------------------------------------------------------
files=$(find "$EVID" -type f -name 'evidence.txt' | sort)
if [ -z "$files" ]; then
    echo "no evidence.txt files found under $EVID; refusing to build a release bundle" >&2
    exit 1
fi
EVFILE="release-evidence-$VERSION.txt"
{
    echo "strictnum $VERSION release evidence (v$VERSION, $SHA)"
    echo "This file records what ran on this commit. A skipped check is listed, never counted as a pass."
    printf '%s\n' "$files" | while IFS= read -r f; do
        echo
        echo "################ ${f#"$EVID"/}"
        cat "$f"
    done
} >"$DIST/$EVFILE"
jobs=$(printf '%s\n' "$files" | wc -l | tr -d ' ')

# --- release notes --------------------------------------------------------------
changes=$(awk -v v="$VERSION" '$0 ~ "^## \\[" v "\\]" {f=1; next} /^## \[/ {f=0} f' "$ROOT/CHANGELOG.md")
if [ -z "$(printf '%s' "$changes" | tr -d '[:space:]')" ]; then
    echo "CHANGELOG.md has no notes for $VERSION" >&2
    exit 1
fi
{
    echo "## strictnum $VERSION"
    echo
    echo "- **Version:** $VERSION (\`STRICTNUM_VERSION_MAJOR/MINOR/PATCH\` in \`strictnum.h\`)"
    echo "- **Commit:** \`$SHA\`"
    echo "- **Verification evidence:** \`$EVFILE\` (compilers, targets, stages run and skipped checks for $jobs CI jobs)"
    echo "- **Supported platforms and what is verified:** [docs/portability.md](https://github.com/$REPO/blob/v$VERSION/docs/portability.md)"
    echo "- **Checksums:** \`SHA256SUMS\` (SHA-256 of every asset)"
    echo "- **SBOM:** \`strictnum-$VERSION.spdx.json\` (SPDX 2.3; the library has no dependencies)"
    echo "- **Provenance:** every asset has a signed build-provenance attestation. Verify a download with"
    echo "  \`gh attestation verify strictnum.h --repo $REPO\` (or any other asset file)."
    echo
    echo "### Changes"
    # Demote the changelog's own headings one level under "Changes".
    printf '%s\n' "$changes" | sed 's/^### /#### /'
} >"$DIST/notes.md"

# --- checksums, then verify them ------------------------------------------------
(cd "$DIST" && sumcheck "$EVFILE" >>SHA256SUMS)
if command -v sha256sum >/dev/null 2>&1; then
    (cd "$DIST" && sha256sum -c SHA256SUMS)
else
    (cd "$DIST" && shasum -a 256 -c SHA256SUMS)
fi
echo "release bundle for $VERSION ready in $DIST ($jobs evidence files)"
