// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Compare acceptance and complete navigation traces on the same bounded profile.
#include <fstream>
#include <iostream>
#include <iterator>
#include <random>
#include "api.hpp"

using namespace study;

int main(int argc, char** argv) {
    auto ops = std::array{make_base(),       make_automatic(), make_hint(),   make_natural(),
                          make_lt_matched(), make_lt_strict(), make_lt_soft()};
    size cases = 0, ok = 0, soft_extra = 0, failures = 0;
    auto test = [&](std::string const& wire) {
        ++cases;
        trace reference;
        auto target = ops.front().inspect(wire.data(), wire.size(), reference);
        ok += !reference.empty();
        for (size i = 1; i < ops.size(); i++) {
            trace observed;
            auto got = ops[i].inspect(wire.data(), wire.size(), observed);
            if (got == target && observed == reference)
                continue;
            if (ops[i].name == "lt_soft" && !observed.empty() && reference.empty()) {
                bool invalid_negative = false;
                for (auto const& r : observed)
                    if (r[0] == unsigned(tag::integer) && wire.compare(r[1], 3, "i-0") == 0)
                        invalid_negative = true;
                if (invalid_negative) {
                    ++soft_extra;
                    continue;
                }
            }
            if (failures++ < 10)
                std::cerr << "Mismatch at case " << cases << " for " << ops[i].name << " ("
                          << wire.size() << " bytes, " << reference.size() << " vs "
                          << observed.size() << " nodes)\n";
        }
    };
    for (int i = 1; i < argc; ++i) {
        std::ifstream f(argv[i], std::ios::binary);
        if (!f)
            return 1;
        test(std::string(std::istreambuf_iterator<char>(f), {}));
    }
    std::vector<std::string> seeds = {"0:",
                                      "i0e",
                                      "i-1e",
                                      "i-0e",
                                      "i-01e",
                                      "i18446744073709551616e",
                                      "i123456789012345678901e",
                                      "li-11ei-0ee",
                                      "ld1:a0:1:bleeee",
                                      "d2:abi1e2:abi2ee",
                                      "d1:ai2e1:bli-1eee",
                                      "d0:0:1:a1:be",
                                      "d1:bi1e1:ai2ee",
                                      "03:abc",
                                      "4:i-0e",
                                      "d3:i-04:i-0ee",
                                      std::string("d1:\0i1e1:\xffi2ee", 14)};
    for (std::string s : seeds) {
        for (size n = 0; n <= s.size(); ++n)
            test(s.substr(0, n));
        for (auto& c : s) {
            char saved = c;
            for (int i = 0; i < 256; ++i) {
                c = char(i);
                test(s);
            }
            c = saved;
        }
    }
    std::mt19937 rng(2301193);
    for (int k = 0; k < 1000; ++k) {
        auto n = rng() % 66;
        std::string s(n, 'l');
        s += "d1:ai-" + std::to_string(rng()) + "e1:b";
        std::string payload(rng() % 80, ' ');
        for (char& b : payload)
            b = char(rng());
        if (k % 5 == 0)
            payload += "i-0";
        s += std::to_string(payload.size()) + ":" + payload + "e" + std::string(n, 'e');
        test(s);
        test(s.substr(0, rng() % s.size()));
        test(s + "e");
    }
    std::cout << argc - 1 << " file fixtures, " << seeds.size() << " seeds, " << cases
              << " input cases, " << ok << " accepted by the reference, " << soft_extra
              << " extra acceptances by the original soft check (negative zero prefix), "
              << failures << " unexpected mismatches\n";
    return failures != 0;
}
