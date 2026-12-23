#!/bin/sh
# Prepare the files for the ConanCenter and vcpkg registry submissions from a
# published release, so the procedure in packaging/README.md is mechanical and
# the checksums are computed rather than copied by hand.
#
#   sh tests/prepare_registry_submission.sh <version> <release-tarball> <github-archive-tarball> [outdir]
#
#   <release-tarball>         strictnum-<version>.tar.gz from the GitHub release
#   <github-archive-tarball>  https://github.com/<owner>/strictnum/archive/v<version>.tar.gz
#                             (vcpkg_from_github hashes THIS file, which differs
#                             from the release tarball)
#
# Writes, under <outdir> (default registry-submission/):
#   conan-center/recipes/strictnum/all/{conandata.yml,config.yml,conanfile.py,test_package/}
#   vcpkg/ports/strictnum/{portfile.cmake,vcpkg.json,usage}
# The files are inputs to a pull request to conan-center-index / microsoft/vcpkg,
# which has its own review and CI; read the registries' current contribution
# guides before submitting. Nothing here contacts a registry.
set -eu
ROOT=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
VERSION=${1:?usage: prepare_registry_submission.sh <version> <release-tarball> <github-archive-tarball> [outdir]}
REL=${2:?missing release tarball}
ARC=${3:?missing GitHub archive tarball}
OUT=${4:-registry-submission}
OWNER_REPO=${STRICTNUM_REPO:-Bombay-Boyz/strictnum}

header_version=$(for p in MAJOR MINOR PATCH; do sed -n "s/^#define STRICTNUM_VERSION_${p}[[:space:]]*//p" "$ROOT/strictnum.h"; done | paste -sd. -)
if [ "$VERSION" != "$header_version" ]; then
    echo "version $VERSION does not match strictnum.h ($header_version); run this from the release commit" >&2
    exit 1
fi
if [ ! -f "$REL" ] || [ ! -f "$ARC" ]; then
    echo 'tarball not found' >&2
    exit 1
fi

sha256() { if command -v sha256sum >/dev/null 2>&1; then sha256sum "$1" | cut -d' ' -f1; else shasum -a 256 "$1" | cut -d' ' -f1; fi; }
sha512() { if command -v sha512sum >/dev/null 2>&1; then sha512sum "$1" | cut -d' ' -f1; else shasum -a 512 "$1" | cut -d' ' -f1; fi; }
REL_SHA256=$(sha256 "$REL")
ARC_SHA512=$(sha512 "$ARC")

# --- ConanCenter -------------------------------------------------------------
C="$OUT/conan-center/recipes/strictnum/all"
mkdir -p "$C/test_package"
cat >"$C/conandata.yml" <<YML
sources:
  "$VERSION":
    url: "https://github.com/$OWNER_REPO/releases/download/v$VERSION/strictnum-$VERSION.tar.gz"
    sha256: "$REL_SHA256"
YML
cat >"$C/config.yml" <<YML
versions:
  "$VERSION":
    folder: all
YML
# The registry recipe is the in-tree recipe with source() fetching the release
# archive (via conandata.yml) instead of exporting the working tree.
python3 - "$ROOT/packaging/conan/conanfile.py" "$C/conanfile.py" <<'PY'
import re, sys
src = open(sys.argv[1]).read()
src = src.replace('from conan.tools.files import copy, load', 'from conan.tools.files import copy, get')
src = re.sub(r'    def set_version\(self\):.*?\n\n    def export_sources\(self\):.*?\n\n    def layout',
             '    def source(self):\n        get(self, **self.conan_data["sources"][self.version], strip_root=True)\n\n    def layout',
             src, flags=re.S)
src = src.replace('import os\nimport re\n', 'import os\n')
src = src.replace('"""Conan 2 recipe for strictnum, tested in-tree against the checked-out source.\n\nThis recipe builds from the repository it lives in (export_sources), so CI can\nverify it on every commit. The ConanCenter recipe is different only in\nsource(): see packaging/README.md for the release procedure.\n"""',
                  '"""Conan 2 recipe for strictnum (ConanCenter variant: builds the release archive)."""')
open(sys.argv[2], 'w').write(src)
PY
cp "$ROOT/packaging/conan/test_package/"* "$C/test_package/"

# --- vcpkg ---------------------------------------------------------------------
V="$OUT/vcpkg/ports/strictnum"
mkdir -p "$V"
cp "$ROOT/packaging/vcpkg/ports/strictnum/vcpkg.json" "$ROOT/packaging/vcpkg/ports/strictnum/usage" "$V/"
python3 - "$ROOT/packaging/vcpkg/ports/strictnum/portfile.cmake" "$V/portfile.cmake" "$OWNER_REPO" "$ARC_SHA512" <<'PY'
import sys
src = open(sys.argv[1]).read()
repo, sha = sys.argv[3], sys.argv[4]
head, rest = src.split('get_filename_component(SOURCE_PATH', 1)
rest = rest.split('\n', 1)[1]
new = head.replace(
    '# In-tree overlay port: builds from the repository this file lives in, so CI\n'
    '# verifies it against the checked-out commit. The registry port differs only\n'
    '# in how SOURCE_PATH is obtained (vcpkg_from_github with a release tag and\n'
    '# SHA512): see packaging/README.md.\n',
    '# Registry port: builds the tagged release.\n')
new += ('vcpkg_from_github(\n    OUT_SOURCE_PATH SOURCE_PATH\n    REPO %s\n    REF "v${VERSION}"\n    SHA512 %s\n    HEAD_REF main\n)\n' % (repo, sha))
open(sys.argv[2], 'w').write(new + rest)
PY
echo "prepared $OUT (release sha256 $REL_SHA256; archive sha512 ${ARC_SHA512%"${ARC_SHA512#????????????????}"}...)"
