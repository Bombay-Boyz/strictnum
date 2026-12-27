#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Tests the tests: plants specific bugs in a COPY of strictnum.h and requires
the stress suite to catch every one. A stale pattern is an error, so the list
cannot silently rot. (tests/mutate.py remains the broad, report-only sweep.)"""
import os, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HERE = os.path.join(ROOT, "tests", "stress")
CC = os.environ.get("CC", "cc")
M = [  # (name, exact text in strictnum.h, replacement)
    ("overflow off-by-one", "SN_DETAIL_CAST(unsigned, d) > cutlim))\n                overflow = 1;\n            else\n                acc = acc * b + SN_DETAIL_CAST(strictnum_detail_umax, d);\n        }\n        ++i;",
     "SN_DETAIL_CAST(unsigned, d) >= cutlim))\n                overflow = 1;\n            else\n                acc = acc * b + SN_DETAIL_CAST(strictnum_detail_umax, d);\n        }\n        ++i;"),
    ("negative limit", "is_neg ? posmax + 1u : posmax", "posmax"),
    ("range hides syntax", "                overflow = 1;\n            else", "                return SN_ERR_RANGE;\n            else"),
    ("base 36 rejected", "base < 2u || base > 36u ||", "base < 2u || base > 35u ||"),
    ("NULL slice allowed", "(s == NULL && n != 0u))", "(0))"),
    ("lone minus accepted", "            if (n == 0)\n                return SN_ERR_SYNTAX;", "            if (n == 0)\n                return SN_OK;"),
    ("embedded NUL ends input", "        } else if (i >= n) {", "        } else if (i >= n || s[i] == '\\0') {"),
    ("one byte over-read", "        } else if (i >= n) {", "        } else if (i > n) {"),
    ("vertical tab not space", "c == '\\v' || ", ""),
    ("leading zero flag", "i - ds > 1u && s[ds] == '0'", "i - ds > 2u && s[ds] == '0'"),
    ("lower bound ignored", "        if (v < lo || v > hi) return SN_ERR_RANGE; \\\n        *out = v; \\\n        return SN_OK; \\\n    } \\\n    SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_##TN##_range(",
     "        if (v > hi) return SN_ERR_RANGE; \\\n        *out = v; \\\n        return SN_OK; \\\n    } \\\n    SN_NODISCARD SN_DETAIL_FN sn_status sn_parse_##TN##_range("),
    ("unknown flags accepted", "#define SN_DETAIL_F_ALL      0x7u", "#define SN_DETAIL_F_ALL      0xFu"),
    ("output clobbered on error", "    st = strictnum_detail_scan(s, n, 0, base, SN_DETAIL_U8_MAX, &m);\n    if (st != SN_OK) return st;",
     "    st = strictnum_detail_scan(s, n, 0, base, SN_DETAIL_U8_MAX, &m);\n    if (st != SN_OK) { *out = 0; return st; }"),
    ("shared mutable state", "    strictnum_detail_umax acc = 0;\n    const", "    static strictnum_detail_umax acc; acc = 0;\n    {}\n    const"),
]

def build_and_run(d, src, extra, args):
    exe = os.path.join(d, "t")
    b = subprocess.run([CC, "-O1", "-I", d, "-I", HERE, os.path.join(HERE, src), "-o", exe] + extra,
                       capture_output=True, text=True)
    if b.returncode:
        return None, b.stderr
    try:
        return subprocess.run([exe] + args, capture_output=True, timeout=120).returncode, ""
    except subprocess.TimeoutExpired:
        return 1, ""

def no_writable_data(d):
    obj = os.path.join(d, "o.o")
    tu = os.path.join(d, "u.c")
    with open(tu, "w") as f:
        f.write('#include "strictnum.h"\n')
    ver = subprocess.run([CC, "--version"], capture_output=True, text=True, check=True).stdout
    keep = "-femit-all-decls" if "clang" in ver.lower() else "-fkeep-inline-functions"
    subprocess.run([CC, "-std=c99", "-O0", keep, "-I", d, "-c", tu, "-o", obj], check=True)
    out = subprocess.run(["nm", obj], capture_output=True, text=True, check=True).stdout
    if "sn_parse_u8_base" not in out:
        sys.exit("symbol check emitted no functions; cannot judge writable data")
    return not any(len(l.split()) >= 2 and l.split()[-2] in "bBdDC" for l in out.splitlines())

def main():
    src = open(os.path.join(ROOT, "strictnum.h"), encoding="utf-8").read()
    bad = 0
    for name, old, new in M:
        if old not in src:
            print("STALE    %s: update tests/stress/mutants.py" % name); bad += 1; continue
        with tempfile.TemporaryDirectory() as d:
            with open(os.path.join(d, "strictnum.h"), "w", encoding="utf-8") as f:
                f.write(src.replace(old, new, 1))
            if name == "shared mutable state":
                caught = not no_writable_data(d)
            else:
                rc, err = build_and_run(d, "stress_diff.c", ["-fsanitize=address", "-fno-sanitize-recover=all"], ["0"])
                if rc is None:
                    print("BROKEN   %s: mutant does not compile\n%s" % (name, err[:800])); bad += 1; continue
                if rc == 0:  # second line of defence: guard pages
                    rc, err = build_and_run(d, "stress_memory.c", [], [])
                    if rc is None:
                        print("BROKEN   %s: mutant does not compile\n%s" % (name, err[:800])); bad += 1; continue
                caught = rc != 0
        print("%s %s" % ("caught  " if caught else "SURVIVED", name))
        bad += not caught
    print("mutants: %d planted, %d not caught" % (len(M), bad))
    return 1 if bad else 0

if __name__ == "__main__":
    sys.exit(main())
