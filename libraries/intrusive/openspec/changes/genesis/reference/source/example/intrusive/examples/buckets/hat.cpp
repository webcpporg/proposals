// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// tag::hat-source[]
#include <webcpp/intrusive/bucket_tree.hpp>

#include <array>
#include <cstdint>
#include <cstdio>
#include <string_view>

namespace wi = webcpp::intrusive;

int main() {
    using tree = wi::basic_hat_trie<int, 2>;
    std::array<wi::bucket_node<std::uint32_t>, 6> nodes{};
    std::array<wi::bucket_entry<int>, 24> slots{};
    std::array<std::uint32_t, 5> children{};
    std::array<wi::bucket_entry<int>, 2> scratch{};
    std::array records{10, 20, 30};
    tree index({
        .nodes = nodes,
        .entries = slots,
        .links = children,
        .scratch = scratch,
    });

    constexpr std::string_view binary_key("a\0b", 3);
    if (!index.insert("a", records[0]) || !index.insert(binary_key, records[1]) ||
        !index.insert("ab", records[2])) {
        return 1;
    }
    if (!index.erase("a") || index.find(binary_key) != &records[1]) {
        return 1;
    }

    int total = 0;
    for (int const item : index.prefix_range("a")) {
        total += item;
    }
    std::printf("%zu keys, total %d\n", index.size(), total);
}

// end::hat-source[]
