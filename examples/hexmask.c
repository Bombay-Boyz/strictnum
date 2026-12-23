/* SPDX-License-Identifier: MIT */
/* Accept a hexadecimal mask with an OPTIONAL "0x" prefix, explicitly.
 *
 *   cc -I.. hexmask.c -o hexmask && ./hexmask 0xFF
 *   ./hexmask ff            -> mask = 0x000000ff
 *   ./hexmask 0x            -> invalid mask "0x": empty input
 *   ./hexmask 0xfg          -> invalid mask "0xfg": at offset 3: not a valid number
 *   ./hexmask 0x1ffffffff   -> invalid mask "0x1ffffffff": number out of range
 *
 * strictnum never infers a base from a prefix, so the program strips "0x"
 * itself and parses the rest in base 16. The _ex function reports the offset
 * of the first bad byte, relative to the digits; the program adds the prefix
 * length so the message points into the text the user typed.
 */
#include <stdio.h>
#include "strictnum.h"

int main(int argc, char **argv)
{
    const char *text, *digits;
    sn_u32 mask;
    size_t pos = 0, prefix = 0;
    sn_status st;

    if (argc != 2) {
        fprintf(stderr, "usage: %s [0x]HEX\n", argv[0]);
        return 2;
    }
    text = argv[1];
    digits = text;
    if (text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
        digits = text + 2;
        prefix = 2;
    }

    st = sn_parse_u32_ex_z(digits, 16u, 0u, &mask, &pos);
    if (st != SN_OK) {
        if (st == SN_ERR_SYNTAX)
            fprintf(stderr, "invalid mask \"%s\": at offset %lu: %s\n", text,
                    (unsigned long)(prefix + pos), sn_status_string(st));
        else
            fprintf(stderr, "invalid mask \"%s\": %s\n", text, sn_status_string(st));
        return 1;
    }
    printf("mask = 0x%08lx\n", (unsigned long)mask);
    return 0;
}
