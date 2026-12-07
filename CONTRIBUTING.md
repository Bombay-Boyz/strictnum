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
   [`docs/maintenance.md`](docs/maintenance.md).
6. Suppressing a warning or analyzer finding needs a written rationale, the
   narrowest scope and an entry in the registry in
   [`docs/engineering-policy.md`](docs/engineering-policy.md).
