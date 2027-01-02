// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// tag::burst-source[]
#include <webcpp/intrusive/bucket_tree.hpp>

#include <array>
#include <cstdint>
#include <cstdio>
#include <string_view>

namespace wi = webcpp::intrusive;

int main() {
    using tree = wi::basic_burst_trie<int, 2>;
    std::array<wi::bucket_node<std::uint32_t>, 8> nodes{};
    std::array<wi::bucket_entry<int>, 16> entries{};
    std::array<std::uint32_t, 7> children{};
    std::array<wi::bucket_entry<int>, 2> scratch{};
    std::array records{1, 2, 3};
    tree commands({
        .nodes = nodes,
        .entries = entries,
        .links = children,
        .scratch = scratch,
    });

    if (!commands.insert("car", records[0]) || !commands.insert("carro", records[1]) ||
        !commands.insert("carta", records[2])) {
        return 1;
    }
    if (commands.longest_prefix("carroceria") != &records[1]) {
        return 1;
    }
    for (int const id : commands.common_prefixes("carroceria")) {
        std::printf("match %d\n", id);
    }
}

// end::burst-source[]
