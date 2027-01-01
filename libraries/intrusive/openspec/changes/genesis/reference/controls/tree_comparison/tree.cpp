// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/config.hpp>

#include <intrusive/examples/bitcoin/frontier.hpp>
#include <webcpp/hash/backends/bearssl.hpp>
#include <webcpp/intrusive/basic_tree.hpp>
#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/incremental_tree.hpp>
#include <webcpp/intrusive/trees/concepts.hpp>
#include <webcpp/intrusive/trees/options.hpp>

#include <concepts>
#include <cstddef>
#include <cstring>
#include <optional>
#include <ranges>
#include <span>

#include "client.h"

namespace wi = webcpp::intrusive;
namespace btc = wi::examples::bitcoin;

using provider = btc::basic_bitcoin_crypto<webcpp::hash::backends::bearssl>;
using rules = btc::basic_bitcoin<provider>;
using example_tree = btc::basic_bitcoin_frontier<provider>;
using incremental = wi::basic_incremental_tree<btc::commitment, wi::reduction<rules>>;
using table = std::span<std::optional<btc::commitment>>;
using explicit_tree =
    wi::basic_tree<btc::commitment, wi::topology<wi::binary_topology>,
                   wi::materialization<wi::subtree_roots>, wi::node_layout<wi::level_layout>,
                   wi::storage<table>, wi::reduction<rules>>;
using reordered_tree =
    wi::basic_tree<btc::commitment, wi::reduction<rules>, wi::storage<table>,
                   wi::node_layout<wi::level_layout>, wi::materialization<wi::subtree_roots>,
                   wi::topology<wi::binary_topology>>;

static_assert(std::same_as<example_tree, incremental>);
static_assert(std::same_as<explicit_tree, incremental>);
static_assert(std::same_as<reordered_tree, incremental>);
static_assert(std::same_as<wi::tree_traits<incremental>::store_type, table>);
static_assert(std::same_as<wi::tree_traits<incremental>::layout_type, wi::level_layout>);
static_assert(wi::trees::appendable<incremental>);
static_assert(wi::trees::single_root<incremental>);
static_assert(!wi::trees::updatable<incremental>);
static_assert(!wi::trees::materialized<incremental>);
static_assert(std::ranges::sized_range<incremental const>);
static_assert(std::ranges::bidirectional_range<incremental const>);
static_assert(!std::ranges::random_access_range<incremental const>);
static_assert(std::same_as<std::ranges::range_reference_t<incremental>, btc::commitment const&>);

using tree_type = WEBCPP_TEST_TREE_TYPE;

#ifdef WEBCPP_TEST_TREE_AUDIT
void webcpp::secure::test::wipe_record(void const* address, std::size_t size) noexcept {
    record_wipe(address, size);
}
#endif

int evaluate(txid const* identifiers, std::size_t count, prefix_result* results) {
    tree_type::storage_for<tree_levels> slots{};
    tree_type tree(slots);
    for (std::size_t i = 0; i < count; ++i) {
        btc::digest leaf{};
        static_assert(leaf.size() == txid_size);
        std::memcpy(leaf.data(), identifiers[i].bytes, txid_size);
        WEBCPP_TEST_STEP("append");
        auto added = tree.append(leaf);
        if (!added)
            return added.error() == wi::error::insufficient_capacity ? 2 : 3;
        WEBCPP_TEST_STEP("root");
        auto root = tree.root();
        if (!root)
            return 4;
#ifdef WEBCPP_TEST_TREE_AUDIT
        if (static_cast<std::size_t>(std::ranges::distance(tree.begin(), tree.end())) !=
            tree.size())
            return 5;
#endif
        std::memcpy(results[i].root.bytes, root->hash_value.data(), txid_size);
        results[i].mutated = root->mutated;
        results[i].peaks = tree.size();
        results[i].count = tree.leaf_count();
    }
    return 0;
}
