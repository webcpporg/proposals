// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <boost/core/lightweight_test.hpp>
#include <cstdint>
#include <random>
#include <string_view>
#include <vector>

extern "C" int LLVMFuzzerTestOneInput(std::uint8_t const*, std::size_t);

int main() {
    std::mt19937 engine(43);
    for (std::string_view seed : {"", "d1:ai0ee", "li-4ele0:e", "123456789:", "03:abc",
                                  "d4:infod4:name1:xee", "i99999999999999999999e"}) {
        std::vector<std::uint8_t> orig(seed.begin(), seed.end());
        BOOST_TEST_EQ(LLVMFuzzerTestOneInput(orig.data(), orig.size()), 0);
        for (int i = 0; i < 400; ++i) {
            auto v = orig;
            if (i % 2 || v.empty())
                v.push_back(static_cast<std::uint8_t>(engine()));
            v[engine() % v.size()] = static_cast<std::uint8_t>(engine());
            BOOST_TEST_EQ(LLVMFuzzerTestOneInput(v.data(), v.size()), 0);
        }
    }
    return boost::report_errors();
}
