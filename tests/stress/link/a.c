/* full API, C */
#include "strictnum.h"
int link_b(void);
int link_cpp(void);
int main(void)
{
    sn_u16 v = 0;
    if (sn_parse_u16_z("65535", &v) != SN_OK || v != 65535u) return 1;
    return link_b() || link_cpp();
}
