// SPDX-License-Identifier: MIT
// Using strictnum from C++ with std::string: the overload set sn_parse()
// chooses the parser from the type of the output, and a std::string supplies
// data() and size() directly (no NUL terminator is needed).
//
//   c++ -I.. cpp_string.cpp -o cpp_string && ./cpp_string "  42 " 8080 -7
//
// Each argument is parsed three ways: strictly, with surrounding whitespace
// allowed (SN_F_TRIM_SPACE), and as a bounded port number.
#include <iostream>
#include <string>

#include "strictnum.h"

static void report(const std::string &text)
{
    sn_i32 strict = 0;
    sn_i32 relaxed = 0;
    sn_u16 port = 0;
    std::size_t pos = 0;

    sn_status st = sn_parse(text.data(), text.size(), &strict);
    std::cout << '"' << text << "\": strict: ";
    if (st == SN_OK)
        std::cout << strict;
    else
        std::cout << sn_status_string(st);

    st = sn_parse_i32_ex(text.data(), text.size(), 10u, SN_F_TRIM_SPACE, &relaxed, &pos);
    std::cout << "; trimmed: ";
    if (st == SN_OK)
        std::cout << relaxed;
    else
        std::cout << sn_status_string(st) << " at " << pos;

    st = sn_parse_u16_range(text.data(), text.size(), 1u, 65535u, &port);
    std::cout << "; port: ";
    if (st == SN_OK)
        std::cout << port;
    else
        std::cout << sn_status_string(st);
    std::cout << '\n';
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        std::cerr << "usage: " << argv[0] << " TEXT...\n";
        return 2;
    }
    for (int i = 1; i < argc; ++i)
        report(argv[i]);
    return 0;
}
