// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <array>
#include <cstddef>
#include <cstdio>
#include <set>
#include <string_view>
#include <vector>
#include <webcpp/intrusive/succinct.hpp>
namespace wi = webcpp::intrusive;
using namespace std::literals;

int main() {
    constexpr std::array keys{
        "longsuffix"sv, "banana"sv, "ban"sv,  ""sv,   "b"sv,      "ba"sv,
        "bar"sv,        "a"sv,      "\0\0"sv, "\0"sv, "a\0xyz"sv,
    };
    for (unsigned mask = 0; mask < (1u << keys.size()); ++mask) {
        std::vector<std::string_view> input;
        std::set<std::string_view> prefixes;
        for (std::size_t i = 0; i < keys.size(); ++i) {
            if (((mask >> i) & 1u) != 0) {
                input.push_back(keys[i]);
                for (std::size_t len = 1; len <= keys[i].size(); ++len) {
                    prefixes.insert(keys[i].substr(0, len));
                }
            }
        }
        std::size_t leaves = 0;
        for (auto const s : prefixes) {
            auto const next = prefixes.upper_bound(s);
            if (next == prefixes.end() || !next->starts_with(s)) {
                ++leaves;
            }
        }
        if (prefixes.empty()) {
            leaves = 1;
        }
        std::vector<std::size_t> scratch(4 * input.size());
        auto const actual = wi::detail::succinct_builder(input, scratch, false).prepare();
        if (actual.failure.has_value() || actual.sizes.labels != prefixes.size() ||
            actual.sizes.records != input.size() || actual.leaves != leaves ||
            actual.sizes.tails != 0) {
            return 1;
        }
    }
    std::puts("2048 prefix sets passed");
}
