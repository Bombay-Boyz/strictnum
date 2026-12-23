/* SPDX-License-Identifier: MIT */
/* Range-checked configuration: every setting has its own valid range, and the
 * parse enforces it, so a value that is a perfectly good number but not a
 * valid SETTING is rejected with the same status as one that overflows.
 *
 *   cc -I.. config_ranges.c -o config_ranges
 *   ./config_ranges workers=8 timeout_ms=2500 port=8080
 *   ./config_ranges workers=0       -> workers: number out of range (valid: 1..256)
 *   ./config_ranges port=http       -> port: not a valid number (valid: 1..65535)
 *   ./config_ranges colour=3        -> colour: unknown setting
 */
#include <stdio.h>
#include <string.h>
#include "strictnum.h"

struct setting {
    const char *name;
    sn_u32 lo;
    sn_u32 hi;
};

static const struct setting settings[] = {
    { "workers", 1u, 256u },
    { "timeout_ms", 10u, 60000u },
    { "port", 1u, 65535u }
};

int main(int argc, char **argv)
{
    int i, bad = 0;

    if (argc < 2) {
        fprintf(stderr, "usage: %s NAME=VALUE...\n", argv[0]);
        return 2;
    }
    for (i = 1; i < argc; ++i) {
        const char *eq = strchr(argv[i], '=');
        size_t klen, k;
        int found = 0;

        if (eq == NULL) {
            fprintf(stderr, "%s: expected NAME=VALUE\n", argv[i]);
            bad = 1;
            continue;
        }
        klen = (size_t)(eq - argv[i]);
        for (k = 0; k < sizeof settings / sizeof settings[0]; ++k) {
            sn_u32 value;
            sn_status st;

            if (strlen(settings[k].name) != klen ||
                strncmp(argv[i], settings[k].name, klen) != 0)
                continue;
            found = 1;
            st = sn_parse_u32_range_z(eq + 1, settings[k].lo, settings[k].hi, &value);
            if (st == SN_OK) {
                printf("%s = %lu\n", settings[k].name, (unsigned long)value);
            } else {
                fprintf(stderr, "%s: %s (valid: %lu..%lu)\n", settings[k].name,
                        sn_status_string(st), (unsigned long)settings[k].lo,
                        (unsigned long)settings[k].hi);
                bad = 1;
            }
        }
        if (!found) {
            fprintf(stderr, "%.*s: unknown setting\n", (int)klen, argv[i]);
            bad = 1;
        }
    }
    return bad;
}
