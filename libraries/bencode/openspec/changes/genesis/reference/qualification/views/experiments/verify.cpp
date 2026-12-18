// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <random>
#include <string>
#include <vector>
using trace = std::vector<std::size_t>;
#define VARIANT(s) void describe_##s(std::string const&, unsigned int, trace&);
#include "verify.inc"
#undef VARIANT
std::uint64_t count = 0, valid = 0;

void check(std::string const& s, unsigned setting) {
    trace a, b;
    describe_base(s, setting, a);
    count++;
    valid += a[0];
#define VARIANT(suffix)                                                                       \
    describe_##suffix(s, setting, b);                                                         \
    if (a != b) {                                                                             \
        std::cerr << "Mismatch in " << #suffix << " test " << count << " setting " << setting \
                  << "\n";                                                                    \
        std::abort();                                                                         \
    }
#include "verify.inc"
#undef VARIANT
}

int main(int argc, char** argv) {
    for (int i = 1; i < argc; i++) {
        std::ifstream f(argv[i], std::ios::binary);
        if (!f)
            return 2;
        std::string s((std::istreambuf_iterator<char>(f)), {});
        for (unsigned l = 0; l < 15; ++l)
            check(s, l);
    }
    std::mt19937 rand(507123);
    std::vector<std::string> seeds = {"le",
                                      "d0:0:1:a1:be",
                                      "i-0e",
                                      "i-1e",
                                      "i123456789012345678901e",
                                      "ld2:idi42e7:payload3:abcee",
                                      "l0:1:x2:ab10:abcdefghijee",
                                      "d1:ali0e0:e1:bdee",
                                      "03:abc",
                                      "d1:ai1e1:ai2ee",
                                      "d1:bi1e1:ai2ee",
                                      std::string("d1:\0i42e1:\xffle"
                                                  "e",
                                                  13)};
    for (auto s : seeds) {
        for (unsigned l = 0; l < 15; ++l) {
            for (std::size_t n = 0; n <= s.size(); ++n)
                check(s.substr(0, n), l);
        }
        for (auto& byte : s) {
            auto orig = byte;
            for (int i = 0; i <= 255; ++i) {
                byte = char(i);
                check(s, 0);
                check(s, 1 + rand() % 14);
            }
            byte = orig;
        }
    }
    for (int i = 0; i < 2000; ++i) {
        std::string s = "l";
        for (int j = 0, n = rand() % 75; j < n; ++j) {
            auto size = rand() % 123;
            s += "d2:idi" + std::to_string(rand()) + "e7:payload" + std::to_string(size) + ":" +
                 std::string(size, char(rand())) + "e";
        }
        s += "e";
        check(s, 0);
        check(s, 1 + rand() % 14);
        s.resize(rand() % s.size());
        check(s, 0);
    }
    std::cout << argc - 1 << " file fixtures, " << count << " input/limit combinations, " << valid
              << " successful base parses, zero mismatches\n";
}
