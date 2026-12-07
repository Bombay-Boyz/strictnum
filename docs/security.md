# Security: what the caller must guarantee

strictnum validates the **text** it is given. It cannot validate the memory
that text lives in, where the text came from, or what the number will be used
for. Those are the caller's responsibility, and each one below is a real
source of bugs in code that parses numbers.

## The checklist

1. **The pointer must reference `n` readable bytes.** For the explicit-length
   functions (`sn_parse_*(s, n, &v)`), `s` must point to at least `n` bytes
   that stay valid and unchanged for the duration of the call. A `NULL`
   pointer is accepted only as an empty slice (`s == NULL && n == 0`, which
   returns `SN_ERR_EMPTY`). The library cannot detect a dangling, freed or
   too-short pointer.

2. **`_z` functions need a valid NUL-terminated string.** `sn_parse_*_z(s, &v)`
   reads until the first NUL byte. If the buffer is not terminated, that read
   runs past the end. When you do not control termination (network data,
   `fread` output, memory-mapped files), use the explicit-length functions.

3. **Check I/O errors before converting a length to `size_t`.** A failed read
   often returns `-1`. Converting that to `size_t` produces an enormous length
   that the explicit-length functions will happily try to scan. This is why
   the `_z` and length forms are separate functions: a length that came from a
   failed call cannot accidentally select "scan to NUL". The pattern:

   ```c
   #include <stdio.h>
   #include "strictnum.h"

   /* Read at most sizeof buf bytes, check for failure, THEN use the length. */
   static int read_u32(FILE *fp, sn_u32 *out)
   {
       char buf[16];
       size_t got = fread(buf, 1, sizeof buf, fp);

       if (ferror(fp))
           return -1;                       /* never parse after a failed read */
       return sn_parse_u32(buf, got, out) == SN_OK ? 0 : -1;
   }
   ```

4. **Bound the input length at the application boundary.** Reject or truncate
   oversized fields before parsing. The parser is linear in the input length,
   but your protocol should not hand it megabytes for a 5-digit field. A
   64-bit value never needs more than 64 characters (binary) plus a sign.

5. **Apply domain constraints after parsing.** A successful parse proves the
   text is a valid integer of the chosen type, nothing more. It does not make
   the value a valid port, timeout, count, offset or index. Check the rule you
   actually need ([migration guide, section 5](migration.md)).

6. **Do not modify the input while it is being parsed.** The functions have no
   internal state and are safe to call concurrently on *independent* data,
   but a buffer that another thread is writing while you parse it is a data
   race. Likewise, concurrent calls must not share one `out` object.

7. **A valid number is not a safe allocation size, index or loop bound.** The
   largest `u64` is a valid parse and an absurd `malloc` argument. Clamp to
   your own maximum before allocating, indexing or looping, and check for
   arithmetic overflow when you multiply the result by anything.

8. **Check the status before using the value.** `*out` is written only on
   `SN_OK` and is otherwise left exactly as it was, so an uninitialised `out`
   stays uninitialised after a failure.

## What the library guarantees

- No allocation, no global or static state, no `errno`, no locale or
  `<ctype.h>` dependence, no signed overflow, no out-of-bounds read for any
  `n` when the pointer precondition holds.
- Linear time in the input length and constant extra space.
- Exactly one status per call, with a fixed precedence
  ([`grammar.md`](grammar.md)).
- Thread safety for independent data (the functions are reentrant).

## Reporting a vulnerability

See [`../SECURITY.md`](../SECURITY.md). Findings from fuzzing or sanitizers
that indicate memory-safety problems or undefined behaviour are handled as
vulnerabilities.
