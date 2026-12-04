#include "strictnum.h"

int main()
{
    sn_i32 value = 0;
    if (sn_parse_i32_z("-2147483648", &value) != SN_OK)
        return 1;
    return value == -2147483647 - 1 ? 0 : 1;
}
