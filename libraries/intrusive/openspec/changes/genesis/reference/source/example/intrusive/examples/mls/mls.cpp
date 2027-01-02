// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// RFC 9420 sections 7.8 and C. This public subtree has two blank leaves.
// The caller owns the public fields and hash cache. No signature or identity is verified.
// tag::example[]
#include <webcpp/intrusive/config.hpp>

#include <intrusive/examples/mls/tree.hpp>
#include <webcpp/intrusive/geometry.hpp>

#include <array>
#include <iostream>

#include "fixture.hpp"

namespace {
int run_example() {
    using namespace webcpp::intrusive::examples::mls;
    using example::mls::hex;
    webcpp::intrusive::perfect_tree const tree_shape(2);
    std::array<bytes, 3> public_nodes{};
    std::array<bytes, 3> hash_table{};
    auto tree_root = tree_hash(1, public_nodes, hash_table);
    if (!tree_root) {
        return 1;
    }
    for (auto const node_id : tree_shape.nodes()) {
        std::cout << node_id << " " << hex(hash_table[node_id]) << "\n";
    }
    for (auto const pair_step : tree_shape.path_steps(0)) {
        std::cout << "parent " << pair_step.parent << " sibling " << pair_step.sibling << "\n";
    }
    return hex(*tree_root) == "d7c368e06ce04517a1a9378b8bee6e886ede978a91da686b94018602db996b23"
               ? 0
               : 1;
}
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

// end::example[]
