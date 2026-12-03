#!/usr/bin/env python3
"""Generate (or check) the strictnum language-neutral semantic test vectors.

This is an INDEPENDENT reference implementation of the grammar in
docs/grammar.md, written with arbitrary-precision integers. It shares no code
with strictnum.h, so a vector whose expected result disagrees with the C
implementation is a real finding in one of the two.

    python3 tests/vectors/gen_vectors.py            # rewrite the CSV
    python3 tests/vectors/gen_vectors.py --check    # fail if the CSV is stale

Output is fully deterministic (no dependence on the Python version or on the
random module). Schema: see tests/vectors/README.md.
"""
import os
import sys

SCHEMA = 1
HERE = os.path.dirname(os.path.abspath(__file__))
OUTPUT = os.path.join(HERE, "strictnum-vectors-v%d.csv" % SCHEMA)

# type name -> (is_signed, bits)
TYPES = [
    ("i8", True, 8), ("i16", True, 16), ("i32", True, 32), ("i64", True, 64),
    ("u8", False, 8), ("u16", False, 16), ("u32", False, 32), ("u64", False, 64),
]


def type_range(signed, bits):
    if signed:
        return -(1 << (bits - 1)), (1 << (bits - 1)) - 1
    return 0, (1 << bits) - 1


def digit_value(byte):
    """Value of an ASCII digit/letter byte, else None. Locale independent."""
    if 0x30 <= byte <= 0x39:
        return byte - 0x30
    if 0x61 <= byte <= 0x7A:
        return byte - 0x61 + 10
    if 0x41 <= byte <= 0x5A:
        return byte - 0x41 + 10
    return None


def oracle(signed, bits, base, data):
    """Return (status, value) per docs/grammar.md. data is bytes or None (NULL)."""
    if base < 2 or base > 36:
        return "ARG", None
    if not data:
        return "EMPTY", None
    body = data
    negative = False
    if signed and body[0] == 0x2D:
        negative = True
        body = body[1:]
        if not body:
            return "SYNTAX", None
    magnitude = 0
    for b in body:
        d = digit_value(b)
        if d is None or d >= base:
            return "SYNTAX", None
        magnitude = magnitude * base + d
    value = -magnitude if negative else magnitude
    lo, hi = type_range(signed, bits)
    if value < lo or value > hi:
        return "RANGE", None
    return "OK", value


def to_base(n, base, upper=False):
    if n == 0:
        return b"0"
    alphabet = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ" if upper else \
        "0123456789abcdefghijklmnopqrstuvwxyz"
    out = []
    n = abs(n)
    while n:
        n, r = divmod(n, base)
        out.append(alphabet[r])
    return "".join(reversed(out)).encode("ascii")


def render(n, base, upper=False):
    s = to_base(n, base, upper)
    return (b"-" + s) if n < 0 else s


class Lcg:
    """Tiny deterministic generator (64-bit LCG); stable across Pythons."""

    def __init__(self, seed):
        self.state = seed & ((1 << 64) - 1)

    def next(self):
        self.state = (self.state * 6364136223846793005 + 1442695040888963407) & ((1 << 64) - 1)
        return self.state >> 17

    def below(self, n):
        return self.next() % n


class Vectors:
    def __init__(self):
        self.rows = []
        self.seen = set()

    def add(self, name, signed, bits, base, form, data, null_len=0):
        """form: 'both' | 'len' | 'z'. data None means a NULL pointer.

        null_len is the length passed with a NULL pointer (explicit-length API
        only): zero is an empty input, anything else is an invalid argument.
        """
        if form == "both":
            assert data is not None and 0 not in data, "both-form input must be NUL-free"
        if form == "z":
            assert data is None or 0 not in data
        assert null_len == 0 or (data is None and form == "len")
        key = (name, base, form, data, null_len)
        if key in self.seen:
            return
        self.seen.add(key)
        if data is None:
            if form == "z" or null_len != 0 or not 2 <= base <= 36:
                # _z entry points reject NULL; (NULL, n>0) is invalid; bad base.
                status, value = "ARG", None
            else:
                status, value = oracle(signed, bits, base, b"")
            hexed = "NULL" if null_len == 0 else "NULL:%d" % null_len
        else:
            status, value = oracle(signed, bits, base, data)
            hexed = data.hex()
        self.rows.append((name, base, form, hexed, status, "-" if value is None else str(value)))

    def add_all_types(self, base, form, data, only=None):
        for name, signed, bits in TYPES:
            if only is None or name in only:
                self.add(name, signed, bits, base, form, data)


def build():
    v = Vectors()
    bases = [2, 3, 7, 8, 10, 16, 32, 35, 36]

    # 1. Range boundaries for every type in many bases, with letter-case variants.
    for name, signed, bits in TYPES:
        lo, hi = type_range(signed, bits)
        probes = [0, 1, hi - 1, hi, hi + 1, hi * 2, hi + 1000]
        if signed:
            probes += [-1, lo, lo + 1, lo - 1, lo * 2, lo - 1000]
        for base in bases:
            for n in probes:
                for upper in ((False, True) if base > 10 else (False,)):
                    v.add(name, signed, bits, base, "both", render(n, base, upper))
            # mixed case, where letters exist
            if base > 10:
                lower = render(hi, base, False)
                mixed = bytes(c ^ 0x20 if (i % 2 and 0x61 <= c <= 0x7A) else c
                              for i, c in enumerate(lower))
                v.add(name, signed, bits, base, "both", mixed)
        # negative zero and unary-minus handling
        v.add(name, signed, bits, 10, "both", b"-0")
        v.add(name, signed, bits, 10, "both", b"-00")
        v.add(name, signed, bits, 16, "both", b"-0")
        v.add(name, signed, bits, 10, "both", b"0")
        v.add(name, signed, bits, 10, "both", b"00")

    # 2. Leading zeros are digits (never octal); long zero runs do not overflow.
    for name, signed, bits in TYPES:
        lo, hi = type_range(signed, bits)
        for zeros in (1, 5, 40, 300):
            for base in (8, 10, 16):
                v.add(name, signed, bits, base, "both", b"0" * zeros + render(hi, base))
                v.add(name, signed, bits, base, "both", b"0" * zeros + render(hi + 1, base))
                if signed:
                    v.add(name, signed, bits, base, "both", b"-" + b"0" * zeros + render(-lo, base))
                    v.add(name, signed, bits, base, "both", b"-" + b"0" * zeros + render(-lo + 1, base))
        v.add(name, signed, bits, 10, "both", b"007")
        v.add(name, signed, bits, 10, "both", b"08")
        v.add(name, signed, bits, 8, "both", b"08")
        v.add(name, signed, bits, 8, "both", b"0777")

    # 3. Syntax rejection set (whole input must be a number).
    syntax_ascii = [
        b"-", b"--", b"--1", b"-+1", b"+", b"+1", b"-+", b" ", b" 1", b"1 ", b"\t1",
        b"1\n", b"1\r\n", b"\n1", b"\x0b1", b"\x0c1", b"1\r",
        b"1_0", b"1,0", b"1.0", b"1e3", b"0x10", b"0X10", b"0b1", b"0o7", b"0x", b"x",
        b"1x", b"x1", b"0x1f", b"-0x1f", b"/", b":", b"@", b"[", b"`", b"{",
        b"0/", b"9:", b"a@", b"Z[", b"z{", b"z`", b"--", b"- 1", b"-1 ", b" -1", b"1-",
        b"1-1", b"12abc", b"abc12",
    ]
    syntax_highbit = [
        b"\x80", b"\xff", b"1\xb2", b"\xb2", b"\xc2\xb2", b"\xef\xbc\x91",
        b"\xe2\x88\x921", b"\xe2\x80\x8b1", b"1\xe2\x80\x8b", b"\xa0" + b"1",
        b"-\xff", b"-\x80", b"1\xff1",
    ]
    for base in (2, 10, 16, 36):
        for data in syntax_ascii + syntax_highbit:
            v.add_all_types(base, "both", data)

    # 4. Embedded NUL is a syntax error, never a terminator (explicit-length API).
    nul_inputs = [b"\x00", b"1\x00", b"\x001", b"1\x002", b"12\x00", b"-\x00", b"-1\x00",
                  b"-\x001", b"\x00\x00", b"9" * 30 + b"\x00", b"0\x000"]
    for base in (10, 16):
        for data in nul_inputs:
            v.add_all_types(base, "len", data)

    # 5. Error precedence: syntax anywhere beats range; empty beats nothing; base beats all.
    big = b"9" * 30
    for base in (10, 16, 36):
        for data in (big, b"-" + big, big + b"x" if base < 34 else big + b"-", b"x" + big,
                     big + b"-", big + b" ", b"-" + big + b" ", b"99999999999999999999x",
                     b"-99999999999999999999x", b"z" * 20, b"z" * 20 + b"-", b"1" + b"0" * 60):
            v.add_all_types(base, "both", data)
        v.add_all_types(base, "len", big + b"\x00")

    # 6. Digit/base interplay.
    for name, signed, bits in TYPES:
        v.add(name, signed, bits, 2, "both", b"2")
        v.add(name, signed, bits, 2, "both", b"102")
        v.add(name, signed, bits, 8, "both", b"8")
        v.add(name, signed, bits, 8, "both", b"9")
        v.add(name, signed, bits, 35, "both", b"z")
        v.add(name, signed, bits, 35, "both", b"Z")
        v.add(name, signed, bits, 36, "both", b"z")
        v.add(name, signed, bits, 36, "both", b"Z")
        v.add(name, signed, bits, 36, "both", b"0x1f")
        v.add(name, signed, bits, 16, "both", b"0x1f")
        v.add(name, signed, bits, 16, "both", b"ff")
        v.add(name, signed, bits, 16, "both", b"FF")
        v.add(name, signed, bits, 16, "both", b"fF")
        v.add(name, signed, bits, 16, "both", b"g")

    # 7. Every single byte value as a whole input (letter-ordering and charset checks).
    for byte in range(256):
        single = bytes([byte])
        form = "len" if byte == 0 else "both"
        v.add("u8", False, 8, 36, form, single)
        v.add("i64", True, 64, 16, form, single)
        v.add("i16", True, 16, 36, form, b"-" + single)

    # 8. Invalid bases are ARG, even for empty/NULL/other-invalid input.
    for base in (0, 1, 37, 38, 64, 255, 256, 65535, 65536, 2147483648, 4294967295):
        for name, signed, bits in TYPES:
            v.add(name, signed, bits, base, "both", b"1")
            v.add(name, signed, bits, base, "both", b"")
            v.add(name, signed, bits, base, "both", b"-")
            v.add(name, signed, bits, base, "both", b"zz")
            v.add(name, signed, bits, base, "len", None)
            v.add(name, signed, bits, base, "z", None)

    # 9. Empty input and NULL pointers.
    for name, signed, bits in TYPES:
        for base in (2, 10, 16, 36):
            v.add(name, signed, bits, base, "both", b"")
            v.add(name, signed, bits, base, "len", None)   # (NULL, 0) is empty input
            v.add(name, signed, bits, base, "z", None)     # NULL _z input is ARG
            for n in (1, 2, 255):
                v.add(name, signed, bits, base, "len", None, null_len=n)  # (NULL, n>0) is ARG

    # 10. Deterministic pseudo-random valid numbers and single-edit mutations.
    rng = Lcg(0x5EED5EED)
    for name, signed, bits in TYPES:
        lo, hi = type_range(signed, bits)
        for _ in range(30):
            width = 1 + rng.below(bits)
            n = rng.next() & ((1 << width) - 1)
            if signed and rng.below(2):
                n = -n
            n = max(lo, min(hi, n))
            base = 2 + rng.below(35)
            text = render(n, base, bool(rng.below(2)))
            v.add(name, signed, bits, base, "both", text)
            # mutations
            pos = rng.below(len(text) + 1)
            ch = bytes([1 + rng.below(255)])
            v.add(name, signed, bits, base, "both", text[:pos] + ch + text[pos:])      # insert
            v.add(name, signed, bits, base, "both", text + ch)                          # append
            v.add(name, signed, bits, base, "both", ch + text)                          # prepend
            if len(text) > 1:
                v.add(name, signed, bits, base, "both", text[:-1])                      # truncate
            # overflow by appending a digit to a boundary value
            v.add(name, signed, bits, base, "both", render(hi, base) + b"0")
    return v.rows


def serialize(rows):
    lines = [
        "# strictnum semantic test vectors. schema: %d" % SCHEMA,
        "# Generated by tests/vectors/gen_vectors.py from the grammar in docs/grammar.md;",
        "# do not edit by hand. Format: tests/vectors/README.md",
        "# columns: id,type,base,form,input_hex,status,value",
    ]
    for i, (name, base, form, hexed, status, value) in enumerate(rows, 1):
        lines.append("v%05d,%s,%d,%s,%s,%s,%s" % (i, name, base, form, hexed, status, value))
    return "\n".join(lines) + "\n"


def main(argv):
    text = serialize(build())
    if "--check" in argv:
        try:
            with open(OUTPUT, "r", encoding="ascii", newline="") as f:
                current = f.read()
        except OSError as exc:
            sys.stderr.write("cannot read %s: %s\n" % (OUTPUT, exc))
            return 1
        if current != text:
            sys.stderr.write("%s is stale; run: python3 tests/vectors/gen_vectors.py\n" % OUTPUT)
            return 1
        print("vectors: %s is up to date (%d rows)" % (os.path.basename(OUTPUT), len(text.splitlines()) - 4))
        return 0
    with open(OUTPUT, "w", encoding="ascii", newline="") as f:
        f.write(text)
    print("wrote %s (%d rows)" % (OUTPUT, len(text.splitlines()) - 4))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
