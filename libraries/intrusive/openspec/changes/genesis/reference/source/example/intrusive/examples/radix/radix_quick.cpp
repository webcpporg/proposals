// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/radix_tree.hpp>

#include <array>
#include <cstdio>
#include <span>
#include <string_view>

namespace wi = webcpp::intrusive;
using namespace std::literals;

namespace {
// tag::radix_quick[]
int run_example() {
    std::array<wi::radix_slot<int, 8>, 3> node_slots{};
    std::array values{7, 11};
    wi::basic_radix_tree<int, 8> word_index{std::span(node_slots)};
    auto short_key = wi::make_radix_key<8>("car"sv);
    auto long_key = wi::make_radix_key<8>("carro"sv);
    if (!short_key || !long_key || !word_index.insert(*short_key, values[0]) ||
        !word_index.insert(*long_key, values[1])) {
        return 1;
    }
    auto const* match_ptr = word_index.find(*short_key);
    if (match_ptr != values.data()) {
        return 1;
    }
    std::printf("value %d, terminals %zu, leaves %zu\n", *match_ptr, word_index.size(),
                word_index.leaf_count());
    return 0;
}

// end::radix_quick[]
}  // namespace

int main() {
#ifdef WEBCPP_HAS_EXCEPTIONS
    try {
        return run_example();
    } catch (...) {
        return 2;
    }
#else
    return run_example();
#endif
}
