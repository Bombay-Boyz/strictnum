# Package-manager recipes

These recipes are **tested in-tree**: CI (`packaging` job, `tests/test_packaging.sh`)
builds and consumes them against the checked-out commit on every push. They
are *not* the registry submissions themselves.

| Directory | Manager | In-tree test | Registry status |
|---|---|---|---|
| `conan/` | Conan 2 | `conan create` + `test_package` | Not yet published to ConanCenter |
| `vcpkg/ports/strictnum/` | vcpkg (overlay port) | `vcpkg install` + `find_package` consumer | Not yet in the vcpkg registry |

Run locally:

```sh
pip install conan           # Conan 2
git clone https://github.com/microsoft/vcpkg && ./vcpkg/bootstrap-vcpkg.sh
VCPKG_ROOT=$PWD/vcpkg REQUIRE_PACKAGING=1 sh tests/test_packaging.sh
```

## Publishing procedure (after a tagged release)

`tests/prepare_registry_submission.sh <version> <release-tarball> <github-archive-tarball>`
does the mechanical part of steps 2 and 3 below: it computes the SHA-256 of the
release tarball and the SHA-512 of GitHub's tag archive, and writes
`conan-center/recipes/strictnum/all/` and `vcpkg/ports/strictnum/` ready to copy
into a fork of each registry. Read each registry's current contribution guide
first; the generated files are a starting point, not a substitute for their
review.


Registry recipes must consume the **published release archive**, never a moving
branch, and must record its checksum.

1. Tag the release and wait for the release workflow to publish
   `strictnum-X.Y.Z.tar.gz` and `SHA256SUMS`.
2. **ConanCenter** (`conan-center-index`): add `recipes/strictnum/all/` with a
   `conanfile.py` identical to `packaging/conan/conanfile.py` except that
   `source()` downloads the release tarball via `conandata.yml`
   (`url` and `sha256` from `SHA256SUMS`) instead of using `export_sources()`.
   Keep `test_package/` unchanged. Follow the repository's current
   contribution guide.
3. **vcpkg**: add `ports/strictnum` to `microsoft/vcpkg` with the same
   `portfile.cmake`, replacing the `SOURCE_PATH` line with
   `vcpkg_from_github(OUT_SOURCE_PATH SOURCE_PATH REPO Bombay-Boyz/strictnum
   REF "v${VERSION}" SHA512 <sha512 of the release tag archive>)`, then run
   `vcpkg x-add-version strictnum`.
4. When a registry accepts the recipe, change the "Registry status" cells above
   and in `docs/integration.md` in the same commit.

The in-tree recipes must keep passing CI; a recipe that is not tested is
removed rather than left to go stale.
