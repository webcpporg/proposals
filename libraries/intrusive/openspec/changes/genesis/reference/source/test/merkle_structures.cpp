// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/merkle/structures.hpp>

#include <webcpp/intrusive/algorithm/multiproof.hpp>
#include <webcpp/intrusive/algorithm/sequence.hpp>
#include <webcpp/intrusive/algorithm/sparse.hpp>
#include <webcpp/intrusive/dense.hpp>
#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/mmr.hpp>
#include <webcpp/intrusive/sparse.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <span>
#include <utility>

#if defined(WEBCPP_HASH_CONFIG_HPP) || defined(WEBCPP_CRYPTO_CONFIG_HPP)
#error "Merkle structures must compile without cryptographic providers"
#endif

namespace {
namespace wi = webcpp::intrusive;
namespace merkle = wi::merkle;
using value = std::uint32_t;
using boost::system::result;

// MRK-006. These values let us check the shape and orientation by hand.
struct parent {
    result<value> operator()([[maybe_unused]] std::size_t position, value left, value right) const {
        return (10u * left) + right;
    }
};

struct zero {
    result<value> operator()([[maybe_unused]] std::size_t height) const { return 0u; }
};

using trie = merkle::sparse_tree<value, wi::sparse_depth<2>, wi::sparse_parent<parent>,
                                 wi::sparse_empty<zero>>;
using mountains = merkle::forest<value>;
using path = merkle::proof_view<value>;
using cover = merkle::multiproof_view<value>;

static_assert(std::same_as<merkle::tree<value>, wi::dense_tree<value>>);
static_assert(std::same_as<merkle::tree_view<value>, wi::dense_view<value>>);
static_assert(std::same_as<mountains, wi::mmr<value>>);
static_assert(std::same_as<trie, wi::sparse_tree<value, wi::sparse_empty<zero>,
                                                 wi::sparse_parent<parent>, wi::sparse_depth<2>>>);
static_assert(std::same_as<path, std::span<value const>>);
static_assert(std::same_as<cover, wi::multiproof_view<value>>);
static_assert(std::ranges::borrowed_range<path> && std::ranges::contiguous_range<path>);
static_assert(!std::ranges::output_range<path, value>);
static_assert(!std::ranges::output_range<decltype(cover::targets), wi::proof_node<value>>);
static_assert(!std::copy_constructible<mountains> && !std::copy_constructible<trie>);

using logical_positions = decltype(std::declval<merkle::tree_view<value> const&>().nodes());
using leaf_positions = decltype(std::declval<merkle::tree_view<value> const&>().leaves());
using materialized_nodes = decltype(std::declval<mountains const&>().nodes());
using materialized_peaks = decltype(std::declval<mountains const&>().peaks());
using occupied_nodes = decltype(std::declval<trie const&>().nodes());

static_assert(std::ranges::random_access_range<leaf_positions>);
static_assert(std::ranges::bidirectional_range<logical_positions>);
static_assert(!std::ranges::random_access_range<logical_positions>);
static_assert(std::ranges::random_access_range<materialized_nodes>);
static_assert(!std::ranges::contiguous_range<materialized_nodes>);
static_assert(std::ranges::bidirectional_range<materialized_peaks>);
static_assert(!std::ranges::random_access_range<materialized_peaks>);
static_assert(std::ranges::bidirectional_range<occupied_nodes>);
static_assert(!std::ranges::random_access_range<occupied_nodes>);
static_assert(std::same_as<std::ranges::range_reference_t<occupied_nodes>, value const&>);

template <class Tree>
concept editable = requires(Tree& tree) { tree.update_leaf(0, value{}); };

template <class Forest>
concept lends_peaks = requires(Forest&& forest) { std::forward<Forest>(forest).peaks(); };

template <class... Options>
concept valid_sparse = requires { typename merkle::sparse_tree<value, Options...>; };

static_assert(editable<merkle::tree<value>> && !editable<merkle::tree_view<value>>);
static_assert(lends_peaks<mountains&> && !lends_peaks<mountains>);
static_assert(valid_sparse<wi::sparse_parent<parent>, wi::sparse_empty<zero>>);
static_assert(!valid_sparse<wi::sparse_parent<parent>>);
static_assert(!valid_sparse<wi::sparse_empty<zero>>);

void dense_and_witnesses() {
    // Logical positions [1, 12, 2, 154, 3, 34, 4], physically in heap order.
    std::array<wi::dense_slot<value>, 7> slots{};
    auto tree = merkle::tree<value>::bind(4, slots, wi::layout::heap, 37);
    if (!BOOST_TEST(tree.has_value())) {
        return;
    }
    merkle::tree_view<value> const reader = tree->view();
    constexpr std::array<value, 4> leaves{1, 2, 3, 4};
    for (std::size_t ordinal = 0; ordinal < leaves.size(); ++ordinal) {
        if (!BOOST_TEST(tree->update_leaf(ordinal, leaves[ordinal]).has_value())) {
            return;
        }
    }
    BOOST_TEST(reader.root() == nullptr);
    if (!BOOST_TEST(tree->recompute_dirty(parent{}).has_value() && reader.root() != nullptr)) {
        return;
    }
    BOOST_TEST_EQ(*reader.root(), 154u);

    // A path owns no records. The independent verifier sees the exact extent.
    std::array<value, 2> siblings{2, 34};
    path const single{siblings};
    BOOST_TEST(wi::verify_inclusion(value{154}, value{1}, 0, 4, single, parent{}) == true);
    BOOST_TEST(
        wi::verify_inclusion(value{154}, value{1}, 0, 4, single.first(1), parent{}).error() ==
        wi::error::invalid_parameters);
    siblings[1] = 35;
    BOOST_TEST(wi::verify_inclusion(value{154}, value{1}, 0, 4, single, parent{}) == false);

    auto const lookup = [&](std::size_t position) -> result<value> {
        if (auto const* node = reader.find(position)) {
            return *node;
        }
        return wi::error::missing_node;
    };
    wi::proof_context const context{
        .shape = reader.shape(),
        .domain = reader.domain(),
        .generation = 1,
    };
    constexpr std::array<std::size_t, 2> targets{2, 0};
    std::array<wi::proof_node<value>, 4> records{};
    auto const generated = wi::make_multiproof(context, targets, lookup, std::span(records));
    if (!BOOST_TEST(generated.has_value())) {
        return;
    }
    cover const joint = *generated;
    BOOST_TEST(joint.targets.data() == records.data());
    BOOST_TEST_EQ(joint.size(), 3u);
    BOOST_TEST(wi::verify_multiproof(value{154}, context, joint, parent{}) == true);
    auto stale = context;
    ++stale.generation;
    BOOST_TEST(wi::validate_multiproof(stale, joint).error() == wi::error::stale);
    BOOST_TEST(tree->update_leaf(0, 9).has_value());
    BOOST_TEST(reader.root() == nullptr);
    BOOST_TEST(wi::verify_multiproof(value{154}, context, joint, parent{}) == true);
}

void append_only_forest() {
    std::array<std::optional<value>, 4> arena{};
    {
        mountains forest{arena};
        auto const combine = [](std::uint64_t position, value left, value right) -> result<value> {
            BOOST_TEST_EQ(position, 2u);
            return (10u * left) + right;
        };
        for (auto const leaf : std::array<value, 3>{1, 2, 3}) {
            if (!BOOST_TEST(forest.append(leaf, combine).has_value())) {
                return;
            }
        }
        BOOST_TEST((std::ranges::equal(forest.nodes(), std::array<value, 4>{1, 2, 12, 3})));
        BOOST_TEST((std::ranges::equal(forest.peaks(), std::array<value, 2>{12, 3}, {},
                                       [](auto peak) { return peak.value; })));
        BOOST_TEST(forest.append(4, combine).error() == wi::error::insufficient_capacity);
        BOOST_TEST_EQ(forest.leaf_count(), 3u);
    }
    BOOST_TEST(std::ranges::none_of(arena, [](auto const& slot) { return slot.has_value(); }));
}

void sparse_binding() {
    std::array<wi::sparse_slot<value>, 3> slots{};
    trie::storage_type arena{slots};
    std::array<trie::frame_type, trie::workspace_size> scratch{};
    trie tree{arena, zero{}, parent{}};
    if (!BOOST_TEST(tree.status().has_value())) {
        return;
    }
    trie::key_type const key{1};
    if (!BOOST_TEST(tree.insert_or_assign(key, 9u, scratch).has_value())) {
        return;
    }
    BOOST_TEST_EQ(tree.leaf_count(), 1u);
    BOOST_TEST_EQ(tree.size(), 3u);
    BOOST_TEST(tree.root() == 90u);
    BOOST_TEST(tree.insert_or_assign(trie::key_type{0}, 1u, scratch).error() ==
               wi::error::insufficient_capacity);
    std::array<value, trie::depth> siblings{};
    if (!BOOST_TEST(tree.prove(key, siblings) == true)) {
        return;
    }
    BOOST_TEST(wi::verify_sparse_inclusion<trie::depth>(value{90}, key, value{9}, path{siblings},
                                                        wi::lsb_path<trie::depth>{}, zero{},
                                                        parent{}) == true);
    BOOST_TEST(tree.erase(key, scratch).has_value());
    BOOST_TEST(tree.empty() && tree.root() == 0u);
}

// White-box fault injection. Normal users must lend each arena exclusively.
void damaged_storage() {
    std::array<std::optional<value>, 3> arena{};
    mountains forest{arena};
    auto const unexpected = [](std::uint64_t, value, value) -> result<value> {
        BOOST_ERROR("unexpected combination with a missing peak");
        return wi::error::missing_node;
    };
    if (!BOOST_TEST(forest.append(1, unexpected).has_value())) {
        return;
    }
    arena.front().reset();
    BOOST_TEST(forest.append(2, unexpected).error() == wi::error::invalid_state);
    BOOST_TEST_EQ(forest.leaf_count(), 1u);
    BOOST_TEST(!arena[1] && !arena[2]);

    std::array<wi::sparse_slot<value>, 3> slots{};
    trie::storage_type store{slots};
    std::array<trie::frame_type, trie::workspace_size> scratch{};
    trie tree{store, zero{}, parent{}};
    if (!BOOST_TEST(tree.insert_or_assign(trie::key_type{1}, 9u, scratch).has_value())) {
        return;
    }
    for (auto& slot : slots) {
        slot.value.reset();
    }
    BOOST_TEST(tree.root().error() == wi::error::invalid_state);
}

void run_tests() {
    damaged_storage();
    dense_and_witnesses();
    append_only_forest();
    sparse_binding();
}
}  // namespace

int main() {
#ifdef WEBCPP_HAS_EXCEPTIONS
    try {
        run_tests();
    } catch (...) {
        BOOST_ERROR("unexpected exception in structural Merkle tests");
    }
#else
    run_tests();
#endif
    return boost::report_errors();
}
