/* SPDX-License-Identifier: MIT */
/* Parse a TCP port number from the command line.
 *
 *   cc -I.. port.c -o port && ./port 8080
 *   ./port 70000        -> invalid port "70000": number out of range
 *   ./port 0            -> invalid port "0": number out of range
 *   ./port 80abc        -> invalid port "80abc": not a valid number
 *
 * The range check (1 to 65535) is part of the parse: one call, one status.
 */
#include <stdio.h>
#include "strictnum.h"

int main(int argc, char **argv)
{
    sn_u16 port;
    sn_status st;

    if (argc != 2) {
        fprintf(stderr, "usage: %s PORT\n", argv[0]);
        return 2;
    }

    st = sn_parse_u16_range_z(argv[1], 1u, 65535u, &port);
    if (st != SN_OK) {
        fprintf(stderr, "invalid port \"%s\": %s\n", argv[1], sn_status_string(st));
        return 1;
    }

    printf("port = %u\n", (unsigned)port);
    return 0;
}
