# Benchmarks

**strictnum makes no performance claim.** It is designed for strictness,
exact-width types and portability, not for speed, and nothing in the project's
documentation says it is fast, "zero overhead" or the fastest. This page exists
so that anyone can measure for themselves and so that the project's own numbers,
including the unflattering ones, are public and reproducible.

## What is compared

All four implementations parse a complete NUL-terminated string to a 32-bit
integer:

| Name | What it is | Equivalent semantics? |
|---|---|---|
| `strictnum` | `sn_parse_u32_base_z` / `sn_parse_i32_base_z` | (the reference) |
| `strtol/strtoul (checked)` | `strtol`/`strtoul` plus the end-pointer, `errno`, narrowing and leading-character checks needed to match strictnum | yes |
| `std::from_chars` | C++17 `std::from_chars` plus an end-pointer check | yes |
| `raw strtoul (no checks)` | `strtol`/`strtoul` with no validation at all | **no**: reference only |

Comparing against an unchecked `strtol` would be misleading, because it is
faster only by doing less. The benchmark therefore **verifies, before timing
anything, that all equivalent implementations accept and reject exactly the
same inputs and produce the same values**, and exits with an error otherwise.
A side effect is that this is also a differential test of strictnum against the
platform's C library and C++ standard library on 1,000,000 inputs.

## Inputs

Generated from a fixed seed, so every run sees identical data (200,000 strings
per dataset by default):

1. **short-decimal u32:** uniform 0..65535 (ports, small counts).
2. **full-width decimal u32:** uniform over the whole 32-bit range.
3. **signed decimal i32:** uniform over the whole signed range, including negatives.
4. **hex u32:** 8 hexadecimal digits.
5. **mixed u32:** 90% valid decimals, 10% invalid (empty, trailing text,
   sign, whitespace, overflow, prefix, separator) to include the error paths.

Each dataset is one contiguous buffer of NUL-terminated strings, so memory
layout is identical for every implementation.

## Method

- Each measurement is 15 runs of 5 passes over the dataset after a warm-up;
  the **minimum and median** nanoseconds per parse are reported.
- Every result feeds a checksum that is stored to a `volatile`, so the compiler
  cannot discard the parsing.
- Compiled with `-std=c++17 -O2 -DNDEBUG`. The compiler, flags, OS and CPU are
  printed with the results.
- Timings are **never** used to pass or fail anything: CI only runs a tiny
  `--quick` mode to check that the harness builds and the implementations agree.

## Reproduce

```sh
sh tests/run_benchmark.sh              # full run: environment + results
sh tests/run_benchmark.sh --csv        # machine-readable
CXX=clang++ sh tests/run_benchmark.sh  # another compiler
```

Needs a C++17 compiler. For stable numbers use an otherwise idle machine, fix
the CPU frequency governor, and run several times.

## A sample run, and how to read it

Measured once on a shared single-vCPU cloud VM (Intel Xeon @ 2.10 GHz,
Linux x86-64, GCC 13.3.0, `-std=c++17 -O2 -DNDEBUG`). **Treat this as an
example of the report format, not as a result to cite**: a shared VM is a noisy
platform, and a different compiler, standard library or CPU will differ.

ns per parse, minimum / median:

| Dataset | strictnum | strtol/strtoul (checked) | std::from_chars | raw strtoul (not equivalent) |
|---|---|---|---|---|
| short decimal u32 | 16.6 / 18.2 | 20.4 / 24.4 | 11.8 / 13.2 | 17.7 / 19.4 |
| full-width decimal u32 | 29.8 / 32.9 | 29.0 / 31.5 | 16.3 / 17.5 | 26.4 / 27.5 |
| signed decimal i32 | 29.7 / 31.6 | 31.9 / 34.1 | 23.2 / 24.5 | 29.4 / 31.4 |
| hex u32 | 46.5 / 50.2 | 55.6 / 57.7 | 12.7 / 14.6 | 50.3 / 52.6 |
| mixed u32 (10% invalid) | 28.5 / 32.0 | 28.5 / 30.2 | 16.7 / 17.8 | 24.7 / 26.1 |

What this sample does and does not show:

- strictnum is in the same range as a carefully written, fully checked
  `strtol`/`strtoul` wrapper, which is the fair comparison for "replace
  `strtol` and keep its checks".
- `std::from_chars` was clearly faster in this sample, most of all for
  hexadecimal. If parsing speed dominates your workload and you are on C++17 or
  newer, measure `from_chars` first.
- strictnum's per-digit overflow check divides; this is a known cost of the
  current implementation and a possible future optimisation. Any change would
  have to keep the vectors in `tests/vectors` passing unchanged.
- The numbers say nothing about cold caches, branch behaviour on real data
  mixes, other compilers or other CPUs.

## Rules for performance statements in this project

A statement about speed may appear in the documentation only if it is backed by
a reproducible measurement from this harness, with the environment stated. Until
then the documentation makes none.
