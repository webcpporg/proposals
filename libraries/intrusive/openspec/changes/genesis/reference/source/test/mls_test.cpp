// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <array>
#include <boost/core/lightweight_test.hpp>
#include <cstdint>
#include <intrusive/examples/mls/tree.hpp>
#include <span>
#include <string_view>
#include "../example/intrusive/examples/mls/fixture.hpp"
#include "support/checked_main.hpp"
using namespace webcpp::intrusive::examples::mls;
using namespace example::mls;

namespace {
void lengths() {
    for (auto const value_size : {63u, 64u, 16383u, 16384u}) {
        auto field_size = length(value_size);
        BOOST_TEST_EQ(field_size.size(), (value_size < 64 ? 1u : value_size < 16384 ? 2u : 4u));
        BOOST_TEST(read_length(field_size) == value_size);
    }
    BOOST_TEST(length(1u << 30u).empty());
    BOOST_TEST(!read_length(bytes{0xc0}));
    BOOST_TEST(!read_length(bytes{0x40, 63}));
    BOOST_TEST(!read_length(bytes{0x80, 0, 0, 64}));
    BOOST_TEST(!read_length(bytes{0x40}));
    BOOST_TEST(!digest_size(0) && !digest_size(8));
}

void blank_tree() {
    std::array<bytes, 3> blank_nodes{};
    std::array<bytes, 3> hash_table{};
    auto tree_root = tree_hash(1, blank_nodes, hash_table);
    if (!BOOST_TEST(tree_root.has_value())) {
        return;
    }
    BOOST_TEST(hex(hash_table[0]) ==
               "36c159d76b52e03e496363607c5940227f62f4e048df344b050159bc97bba3d7");
    BOOST_TEST(hex(hash_table[2]) ==
               "a90d4563c6a0ae0417ab3110f1ba68592833465954774201b0a69e8c457dc6ad");
    BOOST_TEST(hex(*tree_root) ==
               "d7c368e06ce04517a1a9378b8bee6e886ede978a91da686b94018602db996b23");
    auto parent_value = parent_hash(1, bytes{1, 2}, {}, hash_table[0]);
    BOOST_TEST(parent_value &&
               hex(*parent_value) ==
                   "358e4fe4f7ce74f7caa4c8ea8e2a16a5cbf220ac132d079101405ba5fe6dafa2");
    BOOST_TEST(!tree_hash(8, blank_nodes, hash_table));
    BOOST_TEST(!tree_hash(1, blank_nodes, std::span(hash_table).first(2)));
    auto old_hashes = hash_table;
    blank_nodes[1] = {1, 2, 3};
    hash_table[1].clear();
    auto changed_root = tree_hash(1, blank_nodes, hash_table, true);
    BOOST_TEST(changed_root && *changed_root != *tree_root && old_hashes[0] == hash_table[0] &&
               old_hashes[2] == hash_table[2]);
}
}  // namespace

namespace {
void run_tests() {
    lengths();
    blank_tree();
}
}  // namespace

int main() {
    return webcpp::test::checked_main(run_tests);
}
