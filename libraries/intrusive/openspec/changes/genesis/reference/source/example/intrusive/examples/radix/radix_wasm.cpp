// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/radix_tree.hpp>

#include <array>
#include <cstdint>
#include <cstdio>
#include <span>

namespace wi = webcpp::intrusive;

namespace {
// tag::radix_wasm[]
int run_example() {
    std::array<wi::radix_slot<int, 1, std::uint16_t>, 2> node_slots{};
    using store = wi::radix_aos<int, 1, std::uint16_t>;
    std::array values{1, 2};
    wi::basic_radix_tree<int, 1, wi::storage<store>> index_tree{std::span(node_slots)};
    wi::radix_key<1> const next_key{.data = {255}, .bits = 8};
    if (!index_tree.insert({.data = {0}, .bits = 8}, values[0])) {
        return 1;
    }
    auto extra_slots = index_tree.insertion_size(next_key);
    if (!extra_slots) {
        return 1;
    }
    auto const edit_result = index_tree.insert(next_key, values[1]);
    if (edit_result || edit_result.error() != wi::error::insufficient_capacity) {
        return 1;
    }
    std::printf("need %zu, free %zu, retained %zu\n", *extra_slots,
                index_tree.capacity() - index_tree.node_count(), index_tree.size());
    return 0;
}

// end::radix_wasm[]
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
