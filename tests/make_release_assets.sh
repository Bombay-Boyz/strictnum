#!/bin/sh
# Build the release asset set in a directory (default: dist/):
#   strictnum-<version>.tar.gz   source snapshot of the tagged commit (git archive)
#   strictnum.h                  the single header
#   LICENSE
#   SHA256SUMS                   checksums of the files above
# The tarball is deterministic for a given commit. Fails if the version in the
# header does not match the requested tag.
#
#   sh tests/make_release_assets.sh [tag] [outdir]
set -eu
ROOT=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
TAG=${1:-}
OUT=${2:-$ROOT/dist}

major=$(sed -n 's/^#define STRICTNUM_VERSION_MAJOR[[:space:]]*//p' "$ROOT/strictnum.h")
minor=$(sed -n 's/^#define STRICTNUM_VERSION_MINOR[[:space:]]*//p' "$ROOT/strictnum.h")
patch=$(sed -n 's/^#define STRICTNUM_VERSION_PATCH[[:space:]]*//p' "$ROOT/strictnum.h")
VERSION="$major.$minor.$patch"
if [ -n "$TAG" ] && [ "$TAG" != "v$VERSION" ]; then
    echo "tag $TAG does not match strictnum.h version $VERSION" >&2
    exit 1
fi

mkdir -p "$OUT"
rm -f "$OUT/strictnum-$VERSION.tar.gz" "$OUT/strictnum.h" "$OUT/LICENSE" "$OUT/SHA256SUMS"
git -C "$ROOT" archive --format=tar --prefix="strictnum-$VERSION/" HEAD | gzip -n -9 >"$OUT/strictnum-$VERSION.tar.gz"
cp "$ROOT/strictnum.h" "$OUT/strictnum.h"
cp "$ROOT/LICENSE" "$OUT/LICENSE"

# The released header must be byte-identical to the one in the commit.
if ! git -C "$ROOT" diff --quiet HEAD -- strictnum.h; then
    echo 'strictnum.h differs from the committed version; refusing to build assets' >&2
    exit 1
fi
(
    cd "$OUT"
    if command -v sha256sum >/dev/null 2>&1; then
        sha256sum "strictnum-$VERSION.tar.gz" strictnum.h LICENSE >SHA256SUMS
    else
        shasum -a 256 "strictnum-$VERSION.tar.gz" strictnum.h LICENSE >SHA256SUMS
    fi
)
echo "release assets for $VERSION in $OUT:"
cat "$OUT/SHA256SUMS"
