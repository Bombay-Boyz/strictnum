# Maintenance, support and governance

This page tells a user whether strictnum is maintained and what to expect.
It is deliberately honest about the size of the project: strictnum is a small,
dependency-free single header looked after by one maintainer on a best-effort
basis. **There are no service-level guarantees.**

## Status

**Maintained, best-effort.** The maintainer changes this line if that stops
being true (see "If the project stops being maintained").

## Supported versions

| Version | Supported |
|---|---|
| Latest minor release of the latest major version | Yes: bug and security fixes |
| Anything older | No: upgrade to the latest release |

Releases follow [Semantic Versioning](https://semver.org/) as defined in
[`stability.md`](stability.md). Patch and minor releases within a major version
do not change parsing behaviour or remove public API.

## Reporting problems

| What | Where |
|---|---|
| A suspected **vulnerability** (memory safety, undefined behaviour, a violated documented contract with security impact) | GitHub private vulnerability reporting: the repository's **Security** tab, "Report a vulnerability". Do not open a public issue. See [`../SECURITY.md`](../SECURITY.md). |
| A bug, wrong result, build problem, or documentation error | A GitHub issue. Include the input, compiler, platform and configuration macros. |
| A question about use | A GitHub issue or discussion; the [migration guide](migration.md) and [API reference](API.md) cover common cases. |

## What to expect (best effort)

- **Triage order:** security and correctness defects first, then packaging and
  build problems, then documentation, then feature requests.
- **Response times are not guaranteed.** A vulnerability report is read as soon
  as the maintainer is able to, and coordinated disclosure is the default: a fix
  is prepared privately and published as a patch release with a security
  advisory.
- **Feature requests** are weighed against the project's scope (strict,
  fixed-width integer parsing). A new function is a minor release; a change to
  existing behaviour is a major release and needs a documented migration path.

## Releases

- **Cadence:** on demand. There is no schedule. Fixes for correctness or
  security defects are released as patch versions as soon as practical.
- **Every release** is built by the release workflow from a tag on `main` and
  contains the versioned source archive, `strictnum.h`, `LICENSE`, `SHA256SUMS`
  and a per-job evidence file recording what was verified and what was skipped
  ([`engineering-policy.md`](engineering-policy.md)). The release notes come
  from the curated [`../CHANGELOG.md`](../CHANGELOG.md).
- **Releasing (maintainer checklist):**
  1. Move the `[Unreleased]` changelog entries under a new `[X.Y.Z] - date`
     heading, add the compare link reference at the bottom, and include a
     **Migration** note for any behaviour or installed-layout change.
  2. Bump the version in `strictnum.h` (macro **and** comment),
     `packaging/vcpkg/ports/strictnum/vcpkg.json`, and the `GIT_TAG` lines in
     `README.md` and `docs/integration.md`.
  3. If the public surface changed: `sh tests/api_inventory.sh --update` and
     update `docs/API.md`.
  4. Update [`ecosystem.md`](ecosystem.md) if an integration's status changed.
  5. `STRICTNUM_RELEASE=1 sh tests/check_release_metadata.sh` must pass; it
     fails if any version string disagrees with the header.
  6. Open a pull request; merge only when every CI job is green.
  7. Tag `vX.Y.Z` on the merge commit and push the tag. The `release-gate`
     job refuses to publish unless every job succeeded, and the `release` job
     refuses unless the tag matches the header version and is on `main`.

## Deprecation and breaking changes

Defined in [`stability.md`](stability.md): a public name is documented as
deprecated for at least one minor release before removal in the next major
release; behaviour, status values and installed layout may change only as the
table there allows, with a migration note in the changelog.

## Ownership

| Area | Owner |
|---|---|
| `strictnum.h`, semantic vectors, grammar | @Bombay-Boyz |
| CI workflows, release process, evidence | @Bombay-Boyz |
| Package recipes (`packaging/`) | @Bombay-Boyz |
| Documentation | @Bombay-Boyz |

### Keeping CI working

CI depends on things outside the repository: runner images (`macos-15`,
`ubuntu-24.04`, `windows-2025`), distribution packages and third-party actions.
Actions are pinned to full commit SHAs and the minimum CMake is pinned with a
checksum, but runner images and distribution packages move. When a job turns
red without a code change, the usual causes are a tool version change or a
newly deprecated runner image; the per-job skip allow-lists in
`.github/workflows/ci.yml` and the pins above are the first places to look. A
red job is investigated before the next release; a release is not tagged over
red CI.

## If the project stops being maintained

The maintainer will say so at the top of the README and in the **Status**
line above, and may archive the repository. Existing releases remain valid and
are verifiable by their published checksums. The licence permits vendoring or
forking, and because the library is one dependency-free header, doing so is
straightforward.
