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
[`stability.md`](../stability.md). Patch and minor releases within a major version
do not change parsing behaviour or remove public API.

## Reporting problems

| What | Where |
|---|---|
| A suspected **vulnerability** (memory safety, undefined behaviour, a violated documented contract with security impact) | GitHub private vulnerability reporting: the repository's **Security** tab, "Report a vulnerability". Do not open a public issue. See [`../SECURITY.md`](../../SECURITY.md). |
| A bug, wrong result, build problem, or documentation error | A GitHub issue. Include the input, compiler, platform and configuration macros. |
| A question about use | A GitHub issue or discussion; the [migration guide](../migration.md) and [API reference](../API.md) cover common cases. |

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
  contains the versioned source archive, `strictnum.h`, `LICENSE`,
  `strictnum-X.Y.Z.spdx.json` (an SPDX software bill of materials), `SHA256SUMS`
  and a per-job evidence file recording what was verified and what was skipped
  ([`engineering-policy.md`](engineering-policy.md)). The release notes come
  from the curated [`../CHANGELOG.md`](../../CHANGELOG.md).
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
  7. Tag `vX.Y.Z` on the merge commit (an **annotated, signed** tag:
     `git tag -s -m "strictnum X.Y.Z" vX.Y.Z`) and push the tag. The `release-gate`
     job refuses to publish unless every job succeeded, and the `release` job
     refuses unless the tag matches the header version and is on `main`. The
     release job also publishes a signed build-provenance attestation for every
     asset (`gh attestation verify strictnum.h --repo <owner>/strictnum`).
  8. Do not move or re-create a published tag: downstream users pin by tag.
  9. After publishing, `sh tests/prepare_registry_submission.sh` computes the
     checksums and writes the Conan and vcpkg registry files
     ([`../../packaging/README.md`](../../packaging/README.md)).

## Deprecation and breaking changes

Defined in [`stability.md`](../stability.md): a public name is documented as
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

The same assignment is machine-readable in [`.github/CODEOWNERS`](../../.github/CODEOWNERS).

### Succession and second maintainer

A single maintainer is a risk for a library that parses untrusted input: a
vulnerability fix and release depend on one person being available. To reduce
it:

- The goal is **a second maintainer with repository admin rights** who can
  review, cut a security release and rotate secrets. Add them to `CODEOWNERS`,
  to the owner column above, and to the repository's security contacts.
- Until then, the maintainer keeps a documented hand-over: the recovery contact
  for the GitHub account, two-factor authentication with recovery codes held
  separately, and the release checklist above (nothing in it needs private
  knowledge).
- If the sole maintainer cannot be reached for 90 days, any contributor with a
  record in this repository may ask GitHub support to transfer the repository,
  or fork it; the licence and the dependency-free design are meant to make that
  painless.

### Repository settings checklist

These live in GitHub, not in the repository, so they cannot be enforced by a
test; review them when something changes and at least once a year:

| Setting | Value |
|---|---|
| Branch protection on `main` | Require a pull request, require the CI jobs (including `coverage` and `static-analysis`) to pass, require linear history, block force pushes, dismiss stale approvals; once a second maintainer exists, require one review |
| Signed commits and tags | Require signed commits on `main`; sign release tags |
| Two-factor authentication | Required for every maintainer |
| Private vulnerability reporting | Enabled (the issue-template links and `SECURITY.md` depend on it) |
| Dependabot alerts and security updates | Enabled; version updates are configured in `.github/dependabot.yml` |
| Secret scanning and push protection | Enabled |
| Discussions | Enabled (the issue-template config sends usage questions there) |
| Actions | Allow only actions pinned by SHA; default workflow token permissions read-only |
| Merge method | Squash, pull-request title as the subject (see `CONTRIBUTING.md`) |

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

Dependabot (`.github/dependabot.yml`) proposes one grouped pull request a month
to move the pinned actions forward, and the whole matrix also runs weekly
(`schedule` in `ci.yml`), so drift is noticed between commits rather than at
release time. Review those pull requests like any other change: read the
actions' release notes, and let CI judge them. The Conan version (`conan==`),
the pinned vcpkg commit and the minimum CMake checksum are bumped by hand with
the release checklist.

## If the project stops being maintained

The maintainer will say so at the top of the README and in the **Status**
line above, and may archive the repository. Existing releases remain valid and
are verifiable by their published checksums. The licence permits vendoring or
forking, and because the library is one dependency-free header, doing so is
straightforward.
