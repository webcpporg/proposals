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

// tag::radix_aos[]
int main() {
    using link = std::uint16_t;
    std::array<wi::radix_slot<int, 4, link>, 3> node_slots{};
    using store = wi::radix_aos<int, 4, link>;
    store const node_store{.slots = node_slots};
    std::array values{2, 5};
    wi::basic_radix_tree<int, 4, wi::storage<store>> index_tree{node_store};
    if (!index_tree.status() || !index_tree.insert({.data = {1, 2, 3, 4}, .bits = 32}, values[0]) ||
        !index_tree.insert({.data = {1, 2, 3, 5}, .bits = 32}, values[1])) {
        return 1;
    }
    std::printf("%zu nodes for %zu records\n", index_tree.node_count(), index_tree.size());
}

// end::radix_aos[]
