#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mutation testing for strictnum.h.

Each mutant changes one operator or constant in the implementation part of the
header (comments, preprocessor lines and string literals are left alone), then
the fast test programs are built against it. A mutant is KILLED if any test
fails and SURVIVES if every test still passes. Survivors are either equivalent
mutants (the change cannot alter behaviour) or evidence of a missing test: each
one should be reviewed.

    python3 tests/mutate.py                   all mutants (slow)
    python3 tests/mutate.py --sample 80       a random sample (default seed 1)
    python3 tests/mutate.py --list            list the mutants and exit
    python3 tests/mutate.py --max-survivors 0 exit 1 if more than N survive

Needs a C compiler ($CC, default cc). Nothing here is a pass/fail gate for the
library itself; it measures how good the tests are.
"""
import argparse
import os
import random
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CC = os.environ.get("CC", "cc")

# (regex over code, replacement) pairs; each match of each rule is one mutant.
RULES = [
    (r"<=", "<"),
    (r">=", ">"),
    (r"(?<![<#\w])<(?![<=\w/])", "<="),     # relational <, not << <= or #include <
    (r"(?<![>\-])>(?![>=])", ">="),         # relational >, not >> >= ->
    (r"==", "!="),
    (r"!=", "=="),
    (r"&&", "||"),
    (r"\|\|", "&&"),
    (r"(?<=[\w)\]]) \+ (?=[\w(])", " - "),
    (r"(?<=[\w)\]]) - (?=[\w(])", " + "),
    (r"(?<=[\w)\]]) \* (?=[\w(])", " / "),
    (r"\b10u\b", "11u"),
    (r"\b36u\b", "35u"),
    (r"\b2u\b", "3u"),
    (r"\b0u\b", "1u"),
]

TESTS = [  # fastest first; the first failure kills the mutant
    ("extended", ["tests/test_extended.c"], [], []),
    ("vectors", ["tests/test_vectors.c"], [], ["tests/vectors/strictnum-vectors-v1.csv"]),
    ("portable", ["tests/test_portable.c"], [], []),
    ("core", ["tests/test_strictnum.c"], [], []),
    ("extended-no64", ["tests/test_extended.c"], ["-DSTRICTNUM_NO_64"], []),
    ("portable-nonascii", ["tests/test_portable.c"], ["-DSTRICTNUM_TEST_FORCE_NONASCII_DIGITS"], []),
]


# Mutants that provably cannot change behaviour. Each entry is
# (substring of the original line, reason); matching lines are not mutated.
EQUIVALENT = [
    (", 0u, 1, ", "the length argument is ignored when the z flag is set"),
    ("for (i = 0; i < 26; ++i) {", "reading the table's NUL terminator would yield digit value 36, "
                                  "which is rejected for every base 2..36 anyway"),
]


def implementation_lines(lines):
    start = next(i for i, l in enumerate(lines) if "Implementation (internal" in l)
    end = next(i for i, l in enumerate(lines) if l.startswith("#endif /* STRICTNUM_H */"))
    return range(start, end)


def mutants(lines):
    out = []
    in_block = False
    skip_cont = False          # inside the continuation of a non-#define directive
    for i in implementation_lines(lines):
        line = lines[i]
        stripped = line.strip()
        if skip_cont:
            skip_cont = line.rstrip().endswith("\\")
            continue
        if stripped.startswith("#") and not stripped.startswith("#define"):
            skip_cont = line.rstrip().endswith("\\")
            continue
        if in_block:
            if "*/" in line:
                in_block = False
            continue
        if stripped.startswith("/*") or stripped.startswith("*"):
            if "*/" not in line:
                in_block = True
            continue
        if stripped.startswith("#define") and not stripped.endswith("\\"):
            continue            # single-line defines hold only constants
        if any(sub in line for sub, _ in EQUIVALENT):
            continue
        code = re.sub(r"/\*.*?\*/", lambda m: " " * len(m.group(0)), line)
        # Blank out string and character literals (same length) so operators
        # inside them are not mutated but the rest of the line still is.
        code = re.sub(r"'(\\.|[^'\\])'|\"(\\.|[^\"\\])*\"",
                      lambda m: "_" * len(m.group(0)), code)
        for rule, repl in RULES:
            for m in re.finditer(rule, code):
                mutated = line[:m.start()] + repl + line[m.end():]
                out.append((i + 1, line.rstrip("\n"), mutated.rstrip("\n"), rule))
    return out


def build_tree(src_header_text, tmp):
    shutil.copytree(os.path.join(ROOT, "tests"), os.path.join(tmp, "tests"),
                    ignore=shutil.ignore_patterns("fuzz_corpus", "*.sh", "*.ps1", "multi_tu",
                                                  "cmake_*", "*.txt", "__pycache__"))
    with open(os.path.join(tmp, "strictnum.h"), "w") as f:
        f.write(src_header_text)


def run_tests(tmp, timeout):
    """Returns ('killed', test) / ('survived', None) / ('compile-error', test)."""
    for name, srcs, flags, args in TESTS:
        exe = os.path.join(tmp, "t_" + name)
        cmd = [CC, "-std=c99", "-O1", "-w", "-I", tmp] + flags + [os.path.join(tmp, s) for s in srcs] + ["-o", exe]
        try:
            c = subprocess.run(cmd, capture_output=True, timeout=timeout)
        except subprocess.TimeoutExpired:
            return ("killed", name + " (compile timeout)")
        if c.returncode != 0:
            return ("compile-error", name)
        try:
            r = subprocess.run([exe] + [os.path.join(ROOT, a) for a in args],
                               capture_output=True, timeout=timeout)
        except subprocess.TimeoutExpired:
            return ("killed", name + " (timeout)")
        if r.returncode != 0:
            return ("killed", name)
    return ("survived", None)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--sample", type=int, default=0, help="test a random sample of N mutants")
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--list", action="store_true")
    ap.add_argument("--timeout", type=int, default=60)
    ap.add_argument("--max-survivors", type=int, default=-1,
                    help="exit 1 if more than this many mutants survive")
    ap.add_argument("--only-lines", default="", help="restrict to a line range, e.g. 400-520")
    args = ap.parse_args()

    with open(os.path.join(ROOT, "strictnum.h")) as f:
        text = f.read()
    lines = text.splitlines(keepends=True)
    muts = mutants([l for l in lines])
    if args.only_lines:
        lo, hi = (int(x) for x in args.only_lines.split("-"))
        muts = [m for m in muts if lo <= m[0] <= hi]
    if args.sample and args.sample < len(muts):
        rnd = random.Random(args.seed)
        muts = sorted(rnd.sample(muts, args.sample))
    print("mutants: %d" % len(muts))
    if args.list:
        for ln, old, new, _ in muts:
            print("%5d  %s\n       -> %s" % (ln, old.strip(), new.strip()))
        return 0

    tmp = tempfile.mkdtemp(prefix="strictnum-mutate.")
    try:
        build_tree(text, tmp)
        counts = {"killed": 0, "survived": 0, "compile-error": 0}
        survivors = []
        for n, (ln, old, new, _) in enumerate(muts, 1):
            mutated = list(lines)
            mutated[ln - 1] = new + "\n"
            with open(os.path.join(tmp, "strictnum.h"), "w") as f:
                f.write("".join(mutated))
            status, by = run_tests(tmp, args.timeout)
            counts[status] += 1
            if status == "survived":
                survivors.append((ln, old.strip(), new.strip()))
            sys.stdout.write("\r%d/%d killed=%d survived=%d no-compile=%d" %
                             (n, len(muts), counts["killed"], counts["survived"], counts["compile-error"]))
            sys.stdout.flush()
        print()
    finally:
        shutil.rmtree(tmp, ignore_errors=True)

    tested = counts["killed"] + counts["survived"]
    score = 100.0 * counts["killed"] / tested if tested else 100.0
    print("mutation score: %.1f%% (%d killed, %d survived; %d mutants did not compile)" %
          (score, counts["killed"], counts["survived"], counts["compile-error"]))
    for ln, old, new in survivors:
        print("SURVIVED line %d:\n    %s\n -> %s" % (ln, old, new))
    if 0 <= args.max_survivors < len(survivors):
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
