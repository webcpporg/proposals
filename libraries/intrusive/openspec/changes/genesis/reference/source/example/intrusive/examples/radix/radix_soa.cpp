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

// tag::radix_soa[]
int main() {
    using link = std::uint16_t;
    std::array<wi::radix_key<4>, 3> label_slots{};
    std::array<std::array<link, 2>, 3> child_slots{};
    std::array<int*, 3> record_slots{};
    using store = wi::radix_soa<int, 4, link>;
    store const node_store{
        .prefixes = label_slots,
        .links = child_slots,
        .records = record_slots,
    };
    std::array values{2, 5};
    wi::basic_radix_tree<int, 4, wi::storage<store>> index_tree{node_store};
    if (!index_tree.status() || !index_tree.insert({.data = {1, 2, 3, 4}, .bits = 32}, values[0]) ||
        !index_tree.insert({.data = {1, 2, 3, 5}, .bits = 32}, values[1])) {
        return 1;
    }
    std::printf("%zu nodes for %zu records\n", index_tree.node_count(), index_tree.size());
}

// end::radix_soa[]
