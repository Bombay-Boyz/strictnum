#!/bin/sh
# Write an SPDX 2.3 JSON software bill of materials for the release.
#
#   sh tests/make_sbom.sh <outdir> <version> <tarball> <header>
#
# strictnum has no dependencies, so the document describes one package and the
# files that make it up, with SHA-256 checksums. The creation time is the commit
# time, so the same commit always produces the same document.
set -eu
ROOT=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
OUT=${1:?usage: make_sbom.sh <outdir> <version> <tarball> <header>}
VERSION=${2:?missing version}
TARBALL=${3:?missing tarball path}
HEADER=${4:?missing header path}
REPO=${GITHUB_REPOSITORY:-Bombay-Boyz/strictnum}

sum256() {
    if command -v sha256sum >/dev/null 2>&1; then sha256sum "$1" | cut -d' ' -f1; else shasum -a 256 "$1" | cut -d' ' -f1; fi
}
commit=$(git -C "$ROOT" rev-parse HEAD)
created=$(TZ=UTC git -C "$ROOT" log -1 --format=%cd --date=format-local:%Y-%m-%dT%H:%M:%SZ HEAD)
header_sum=$(sum256 "$HEADER")
license_sum=$(sum256 "$ROOT/LICENSE")
tar_sum=$(sum256 "$TARBALL")

mkdir -p "$OUT"
cat >"$OUT/strictnum-$VERSION.spdx.json" <<JSON
{
  "spdxVersion": "SPDX-2.3",
  "dataLicense": "CC0-1.0",
  "SPDXID": "SPDXRef-DOCUMENT",
  "name": "strictnum-$VERSION",
  "documentNamespace": "https://github.com/$REPO/spdx/strictnum-$VERSION-$commit",
  "creationInfo": {
    "created": "$created",
    "creators": ["Tool: strictnum-tests/make_sbom.sh"]
  },
  "documentDescribes": ["SPDXRef-Package-strictnum"],
  "packages": [
    {
      "SPDXID": "SPDXRef-Package-strictnum",
      "name": "strictnum",
      "versionInfo": "$VERSION",
      "downloadLocation": "https://github.com/$REPO/releases/download/v$VERSION/strictnum-$VERSION.tar.gz",
      "filesAnalyzed": true,
      "licenseConcluded": "MIT",
      "licenseDeclared": "MIT",
      "licenseInfoFromFiles": ["MIT"],
      "copyrightText": "Copyright (c) 2026 sabrinathan nair",
      "checksums": [{"algorithm": "SHA256", "checksumValue": "$tar_sum"}],
      "hasFiles": ["SPDXRef-File-header", "SPDXRef-File-license"],
      "comment": "Single-header library with no dependencies; the package checksum is that of the release tarball."
    }
  ],
  "files": [
    {
      "SPDXID": "SPDXRef-File-header",
      "fileName": "./strictnum.h",
      "checksums": [{"algorithm": "SHA256", "checksumValue": "$header_sum"}],
      "licenseConcluded": "MIT",
      "licenseInfoInFiles": ["MIT"],
      "copyrightText": "Copyright (c) 2026 sabrinathan nair"
    },
    {
      "SPDXID": "SPDXRef-File-license",
      "fileName": "./LICENSE",
      "checksums": [{"algorithm": "SHA256", "checksumValue": "$license_sum"}],
      "licenseConcluded": "MIT",
      "licenseInfoInFiles": ["MIT"],
      "copyrightText": "NOASSERTION"
    }
  ],
  "relationships": [
    {"spdxElementId": "SPDXRef-DOCUMENT", "relationshipType": "DESCRIBES", "relatedSpdxElement": "SPDXRef-Package-strictnum"}
  ]
}
JSON
python3 -c 'import json,sys; json.load(open(sys.argv[1]))' "$OUT/strictnum-$VERSION.spdx.json" 2>/dev/null ||
    { command -v python3 >/dev/null 2>&1 && { echo "make_sbom: generated document is not valid JSON" >&2; exit 1; }; }
echo "SBOM: $OUT/strictnum-$VERSION.spdx.json"
