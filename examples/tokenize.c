/* SPDX-License-Identifier: MIT */
/* Parse a comma-separated list of integers in place, without copying or
 * splitting the text, using the prefix scan functions.
 *
 *   cc -I.. tokenize.c -o tokenize && ./tokenize 10,-20,30
 *   ./tokenize 10,,30       -> item 2 at offset 3: not a valid number
 *   ./tokenize 10,99999999999 -> item 2 at offset 3: number out of range
 *   ./tokenize 10,20,       -> trailing comma at offset 5
 *
 * sn_scan_i32() reads a number at the START of its buffer and reports how many
 * bytes it used; the caller decides what must follow (here: a comma or the
 * end). The plain sn_parse_* functions are for "the whole text is one number".
 */
#include <stdio.h>
#include <string.h>
#include "strictnum.h"

int main(int argc, char **argv)
{
    const char *text;
    size_t len, off = 0;
    long sum = 0;
    int count = 0;

    if (argc != 2) {
        fprintf(stderr, "usage: %s N[,N...]\n", argv[0]);
        return 2;
    }
    text = argv[1];
    len = strlen(text);
    if (len == 0) {
        fprintf(stderr, "empty list\n");
        return 1;
    }

    while (off < len) {
        sn_i32 value;
        size_t used;
        sn_status st = sn_scan_i32(text + off, len - off, &value, &used);

        if (st != SN_OK) {
            fprintf(stderr, "item %d at offset %lu: %s\n", count + 1,
                    (unsigned long)off, sn_status_string(st));
            return 1;
        }
        sum += (long)value;
        ++count;
        off += used;
        if (off == len)
            break;
        if (text[off] != ',') {
            fprintf(stderr, "expected ',' at offset %lu\n", (unsigned long)off);
            return 1;
        }
        ++off;
        if (off == len) {
            fprintf(stderr, "trailing comma at offset %lu\n", (unsigned long)(off - 1u));
            return 1;
        }
    }

    printf("%d numbers, sum = %ld\n", count, sum);
    return 0;
}
