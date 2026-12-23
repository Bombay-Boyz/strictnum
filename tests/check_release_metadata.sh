#!/bin/sh
# Check version and licence metadata that must remain consistent at release time.
set -eu
ROOT=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)

header_major=$(sed -n 's/^#define STRICTNUM_VERSION_MAJOR[[:space:]]*//p' "$ROOT/strictnum.h")
header_minor=$(sed -n 's/^#define STRICTNUM_VERSION_MINOR[[:space:]]*//p' "$ROOT/strictnum.h")
header_patch=$(sed -n 's/^#define STRICTNUM_VERSION_PATCH[[:space:]]*//p' "$ROOT/strictnum.h")
header_comment_version=$(sed -n 's/^ \* Version \([0-9.]*\)$/\1/p' "$ROOT/strictnum.h")
header_version="$header_major.$header_minor.$header_patch"

if [ "$header_version" != "$header_comment_version" ]; then
    echo "release metadata: version mismatch (header macros=$header_version, header comment=$header_comment_version)" >&2
    exit 1
fi
# CMake takes its version from the header; make sure nobody re-hard-codes it.
if ! grep -q 'STRICTNUM_VERSION_(MAJOR|MINOR|PATCH)' "$ROOT/CMakeLists.txt" ||
   grep -Eq '^project\(strictnum VERSION [0-9]' "$ROOT/CMakeLists.txt"; then
    echo 'release metadata: CMakeLists.txt must read its version from strictnum.h' >&2
    exit 1
fi

# Every other place that states the version must agree with the header.
vcpkg_version=$(sed -n 's/^[[:space:]]*"version":[[:space:]]*"\([^"]*\)".*$/\1/p' "$ROOT/packaging/vcpkg/ports/strictnum/vcpkg.json")
if [ "$vcpkg_version" != "$header_version" ]; then
    echo "release metadata: vcpkg.json version '$vcpkg_version' != header version '$header_version'" >&2
    exit 1
fi
meson_version=$(sed -n "s/^[[:space:]]*version:[[:space:]]*'\([0-9][0-9.]*\)',\$/\1/p" "$ROOT/meson.build" | head -n 1)
if [ "$meson_version" != "$header_version" ]; then
    echo "release metadata: meson.build version '$meson_version' != header version '$header_version'" >&2
    exit 1
fi
for doc in README.md docs/integration.md; do
    wrong=$(sed -n 's/^.*GIT_TAG[[:space:]]*v\([0-9][0-9.]*\).*$/\1/p' "$ROOT/$doc" | grep -v "^$header_version$" || true)
    if [ -n "$wrong" ]; then
        echo "release metadata: $doc pins GIT_TAG v$wrong but the header version is $header_version" >&2
        exit 1
    fi
done

# A release needs a curated changelog entry. Always require the file and the
# [Unreleased] section; when STRICTNUM_RELEASE=1 (set by the release workflow)
# also require a section for exactly this version.
if [ ! -f "$ROOT/CHANGELOG.md" ]; then
    echo 'release metadata: CHANGELOG.md is missing' >&2
    exit 1
fi
if ! grep -q '^## \[Unreleased\]' "$ROOT/CHANGELOG.md"; then
    echo 'release metadata: CHANGELOG.md has no [Unreleased] section' >&2
    exit 1
fi
if [ "${STRICTNUM_RELEASE:-0}" = 1 ] && ! grep -q "^## \[$header_version\]" "$ROOT/CHANGELOG.md"; then
    echo "release metadata: CHANGELOG.md has no section for $header_version" >&2
    exit 1
fi

if [ "${STRICTNUM_RELEASE:-0}" = 1 ] && ! grep -q "^\[$header_version\]: " "$ROOT/CHANGELOG.md"; then
    echo "release metadata: CHANGELOG.md has no link reference for $header_version" >&2
    exit 1
fi

# Documents referenced from the README must exist.
for doc in docs/README.md docs/TUTORIAL.md docs/TESTING.md docs/portability.md docs/grammar.md docs/stability.md docs/project/engineering-policy.md docs/integration.md docs/api-inventory.txt docs/API.md docs/migration.md docs/security.md docs/benchmarks.md docs/project/ecosystem.md docs/project/maintenance.md; do
    if [ ! -f "$ROOT/$doc" ]; then
        echo "release metadata: missing $doc" >&2
        exit 1
    fi
done

license_notice=$(sed -n 's/^\(Copyright (c) .*$\)/\1/p' "$ROOT/LICENSE" | head -n 1)
header_notice=$(sed -n 's/^ \* \(Copyright (c) .*$\)/\1/p' "$ROOT/strictnum.h" | head -n 1)
if [ -z "$license_notice" ] || [ "$license_notice" != "$header_notice" ]; then
    echo 'release metadata: LICENSE and strictnum.h copyright notices differ' >&2
    exit 1
fi

# Scan the files that belong to the project. Inside a git checkout that means
# tracked plus untracked-but-not-ignored files (so generated build output is
# never scanned); outside one, every file except .git and the fuzz corpus.
marker_pattern='YOUR NAME|Your Name|example\.invalid|@COPYRIGHT_HOLDER@|TODO|FIXME'
if git -C "$ROOT" rev-parse --git-dir >/dev/null 2>&1; then
    placeholder_hits=$(cd "$ROOT" && git ls-files --cached --others --exclude-standard |
        grep -v -e '^tests/fuzz_corpus/' -e '^tests/check_release_metadata\.sh$' |
        while IFS= read -r f; do
            if [ -f "$f" ]; then
                grep -nIE "$marker_pattern" -- "$f" | sed "s|^|$f:|" || true
            fi
        done)
else
    placeholder_hits=$(find "$ROOT" -type f \
        ! -path "$ROOT/.git/*" \
        ! -path "$ROOT/tests/fuzz_corpus/*" \
        ! -name check_release_metadata.sh \
        -exec grep -nIE "$marker_pattern" {} + 2>/dev/null || true)
fi
if [ -n "$placeholder_hits" ]; then
    printf '%s\n' "$placeholder_hits" >&2
    echo 'release metadata: placeholder or unfinished marker found' >&2
    exit 1
fi

echo "release metadata: version $header_version and copyright notices consistent"
