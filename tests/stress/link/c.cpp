#include "strictnum.h"
extern "C" int link_cpp(void);
extern "C" int link_cpp(void) { sn_u16 v = 0; return sn_parse_z("65535", &v) != SN_OK || v != 65535u; }
