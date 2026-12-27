/* a differently configured TU in the same program */
#define STRICTNUM_NO_64 1
#define STRICTNUM_NO_STDINT 1
#include "strictnum.h"
int link_b(void);
int link_b(void) { sn_u16 v = 0; return sn_parse_u16_z("65535", &v) != SN_OK || v != 65535u; }
