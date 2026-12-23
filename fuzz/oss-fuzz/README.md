# OSS-Fuzz templates

`project.yaml`, `Dockerfile` and `build.sh` are ready-to-adapt templates for
continuous fuzzing on [OSS-Fuzz](https://google.github.io/oss-fuzz/). They are
not used by this repository's own CI (which runs seeded per-commit and nightly
campaigns, including MemorySanitizer, in `.github/workflows/`). To enrol:

1. Replace the contact address in `project.yaml`.
2. Copy the three files to `projects/strictnum/` in a fork of
   `google/oss-fuzz`, check them against the current OSS-Fuzz documentation,
   and open a pull request there.

The harnesses are `tests/fuzz_strictnum.c` (core, compared with
`strtoll`/`strtoull`) and `tests/fuzz_extended.c` (range, flags, positions,
scans, compared with the core and with invariants).
