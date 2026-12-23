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
sh tests/run_benchmark.sh --c          # the C harness (needs only a C11 compiler)
```

The default harness needs a C++17 compiler; the C harness
(`bench/bench_c.c`) does not. For stable numbers use an otherwise idle machine, fix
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
- This sample was measured with the 1.0.2 implementation, which divided once
  per digit to detect overflow. The current implementation computes the
  overflow bound once per call; see the C harness comparison below.
- The numbers say nothing about cold caches, branch behaviour on real data
  mixes, other compilers or other CPUs.

## The C harness, and the effect of computing the overflow bound once

`bench/bench_c.c` is built by a C compiler and measures what a C user runs:
`strictnum` with a **literal base** (the decimal functions, or a constant such as
`16u`), `strictnum` with a **runtime base** (a base that is not known at compile
time, such as one read from configuration), and a fully checked
`strtoul`/`strtoull` wrapper with the same semantics. It verifies that they
agree on every input first, as the C++ harness does.

Version 1.0.2 divided once per digit to detect overflow. With a literal base
the compiler turns that division into a multiply, so the cost was invisible
there; with a runtime base it was a real hardware division per digit, and
strictnum was slower than the checked `strtoul` it is meant to replace. The
current implementation computes the bound once per call (the same
`cutoff`/`cutlim` scheme that C libraries use for `strtoul`). Both versions
were measured with the same harness, compiler and machine, one after the other
(shared single-vCPU Intel Xeon @ 2.10 GHz, GCC 13.3.0, `-std=c11 -O2 -DNDEBUG`,
100,000 strings per dataset, minimum of 15 runs, ns per parse). **As before,
treat this as an example of the report format, not as a result to cite.**

| Dataset | strictnum 1.0.2, runtime base | current, runtime base | current, literal base | checked strtoul |
|---|---|---|---|---|
| u32 decimal | 34.2 | 17.6 | 15.9 | 30.8 |
| u32 hexadecimal | 50.3 | 48.5 | 44.1 | 58.4 |
| u64 decimal | 68.1 | 33.5 | 30.5 | 50.6 |
| u64 hexadecimal | 96.2 | 99.1 | 89.6 | 112.6 |

What it shows: for a runtime decimal base the change roughly halves the time
and moves strictnum from slower than the checked `strtoul` to clearly faster;
hexadecimal changes little because most of its cost is digit decoding, not the
bound; and a literal base was already cheap. The `_z` functions also now scan
the string once instead of twice. The numbers still say nothing about other
compilers or CPUs: run the harness on yours.

## Rules for performance statements in this project

A statement about speed may appear in the documentation only if it is backed by
a reproducible measurement from this harness, with the environment stated. Until
then the documentation makes none.
