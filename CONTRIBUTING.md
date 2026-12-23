# Contributing

1. Keep `strictnum.h` portable C89/C++98: no declarations after statements,
   no `//` comments, no non-ASCII source.
2. Every behaviour change needs a test in `tests/`. A change to what is
   accepted or rejected starts in [`docs/grammar.md`](docs/grammar.md) and
   the oracle in `tests/vectors/gen_vectors.py` (then regenerate the CSV).
3. Before opening a pull request run, from the repository root:

       sh tests/run_all.sh
       sh tests/run_static_analysis.sh

   Optionally `ctest` after configuring with CMake.
4. If the public surface changes, run `sh tests/api_inventory.sh --update`,
   add a `CHANGELOG.md` entry (with a **Migration** note when behaviour or
   installed layout changes) and state the version impact in the pull
   request ([`docs/stability.md`](docs/stability.md)).
5. Version, licence, changelog and docs consistency are checked by
   `tests/check_release_metadata.sh`, `tests/check_docs.sh` (which compiles
   and runs the documentation examples) and `tests/check_api_docs.sh` (every
   public symbol must be in `docs/API.md`). Releases follow the checklist in
   [`docs/project/maintenance.md`](docs/project/maintenance.md).
6. Style is by example: match the surrounding code. There is no automatic
   formatter (an unenforced `.clang-format` was removed because it disagreed
   with the existing header); keep lines to about 100 columns where practical.
7. Commit messages: a short imperative subject (about 50 to 72 characters,
   for example "Reject leading zeros when asked"), then a blank line and a body
   that says what and why. One logical change per commit; no "fix", "patches"
   or file-name-only subjects. Pull requests are squash-merged with the pull
   request title as the subject.
8. AI-assisted contributions are welcome under the same rules as any other:
   you are responsible for understanding and testing what you submit, the
   checks above apply unchanged, and the pull request should say that an
   assistant was used.
9. Suppressing a warning or analyzer finding needs a written rationale, the
   narrowest scope and an entry in the registry in
   [`docs/project/engineering-policy.md`](docs/project/engineering-policy.md).
