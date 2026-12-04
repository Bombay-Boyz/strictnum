# strictnum semantic test vectors

`strictnum-vectors-v1.csv` is a language-neutral conformance corpus for the
parsing rules in [`docs/grammar.md`](../../docs/grammar.md). Any binding,
port or protocol adapter can consume it; the C test suite
([`tests/test_vectors.c`](../test_vectors.c)) does.

The file is **generated** by [`gen_vectors.py`](gen_vectors.py), an
independent reference implementation of the grammar that uses arbitrary
precision integers and shares no code with `strictnum.h`. Do not edit the CSV
by hand: change the generator, regenerate, and commit both. CI runs
`python3 tests/vectors/gen_vectors.py --check` and fails if they differ.

## Schema (version 1)

Plain ASCII, LF line endings, no quoting, no field contains a comma.
Lines starting with `#` are comments. The first comment line carries the
schema version (`# strictnum semantic test vectors. schema: 1`); a consumer
must refuse a schema number it does not know. Each other line is one row:

    id,type,base,form,input_hex,status,value

| Column | Meaning |
|---|---|
| `id` | Stable row label (`v00001`, ...). |
| `type` | `i8 i16 i32 i64 u8 u16 u32 u64`. |
| `base` | Unsigned decimal integer passed as the `base` argument. `10` selects the decimal entry points as well as the `_base` ones. Values outside 2..36 are deliberate. |
| `form` | `len`: explicit-length entry points only. `z`: NUL-terminated entry points only. `both`: both families, which must agree (the input contains no NUL). |
| `input_hex` | Input bytes as lowercase hex, so embedded NUL and high-bit bytes are unambiguous. Empty field = zero-length input with a non-NULL pointer. `NULL` = null pointer, length 0. `NULL:<n>` = null pointer with length `n` (explicit-length API only). |
| `status` | `OK`, `EMPTY`, `SYNTAX`, `RANGE` or `ARG`, matching `SN_OK`, `SN_ERR_EMPTY`, `SN_ERR_SYNTAX`, `SN_ERR_RANGE`, `SN_ERR_ARG`. |
| `value` | Decimal value when `status` is `OK`, otherwise `-`. |

On any status other than `OK` the output object must be left unchanged; the C
consumer checks this with a sentinel.

A 64-bit row may be skipped by an implementation that does not provide 64-bit
types. A `NULL` output pointer is a C-API contract and is not representable
here; it is covered by `tests/test_strictnum.c`.

## Coverage guarantee

`test_vectors.c` fails if any combination of
(type, entry point family, status) provided by the build is never exercised,
so the corpus cannot silently stop covering a public function.

## Adding a rule

A new or changed semantic rule requires (1) an update to `docs/grammar.md`,
(2) an update to the oracle in `gen_vectors.py` plus new rows, (3) a schema
version bump if the file format itself changes, and (4) a `CHANGELOG.md`
entry. See [`docs/stability.md`](../../docs/stability.md).
