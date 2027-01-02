// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// tag::capacity-source[]
#include <webcpp/intrusive/bucket_tree.hpp>
#include <webcpp/intrusive/error.hpp>

#include <array>
#include <cstdint>
#include <cstdio>

namespace wi = webcpp::intrusive;

int main() {
    using tree = wi::basic_burst_trie<int, 1>;
    std::array<wi::bucket_node<std::uint32_t>, 1> nodes{};
    std::array<wi::bucket_entry<int>, 1> slots{};
    std::array<wi::bucket_entry<int>, 1> scratch{};
    int first = 7;
    int second = 9;
    tree index({.nodes = nodes, .entries = slots, .scratch = scratch});

    if (!index.insert("old", first)) {
        return 1;
    }
    auto const changed = index.insert("other", second);
    if (changed || changed.error() != wi::error::insufficient_capacity) {
        return 1;
    }
    if (index.find("old") != &first || index.find("other") != nullptr) {
        return 1;
    }
    std::printf("split declined, %zu original record\n", index.size());
}

// end::capacity-source[]
