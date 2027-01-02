// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// tag::external-source[]
#include <webcpp/intrusive/bucket_tree.hpp>

#include <cstdint>
#include <cstdio>
#include <vector>

namespace wi = webcpp::intrusive;

namespace {
int run_example() {
    using arena = wi::bucket_arena<int, std::uint16_t, wi::ordered_bucket>;
    using tree = wi::basic_burst_trie<int, 4, wi::storage<arena>>;
    auto budget = tree::requirements(32);
    if (!budget) {
        return 1;
    }

    std::vector<wi::bucket_node<std::uint16_t>> nodes(budget->nodes);
    std::vector<wi::bucket_entry<int>> slots(budget->entries);
    std::vector<wi::bucket_entry<int>> scratch(budget->scratch);
    std::vector<std::uint16_t> children(budget->links);
    int id = 42;
    tree index(arena{
        .nodes = nodes,
        .entries = slots,
        .links = children,
        .scratch = scratch,
    });
    if (!index.insert("open", id) || index.find("open") != &id) {
        return 1;
    }
    std::printf("%zu node slots, %zu links, %zu mappings reserved\n", budget->nodes, budget->links,
                budget->entries);
    return 0;
}
}  // namespace

// end::external-source[]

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
