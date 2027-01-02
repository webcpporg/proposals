// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/compressed_sparse.hpp>
#include <webcpp/intrusive/compressed_sparse_tree.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>
#include <intrusive/examples/mssmt/tree.hpp>
#include <webcpp/intrusive/algorithm/sparse.hpp>
#include <webcpp/intrusive/basic_tree.hpp>
#include <webcpp/intrusive/sparse.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <ranges>
#include <span>
#include <type_traits>
#include <utility>

#include "support/iterator_laws.hpp"

namespace {
namespace wi = webcpp::intrusive;
namespace ms = wi::examples::mssmt;
using boost::system::result;
using wi::error;
using wi::patricia_paths;
using wi::terminal_paths;
using index = std::uint16_t;

struct value {
    unsigned n;
    value() = delete;

    explicit value(unsigned x) : n(x) {}

    bool operator==(value const&) const = default;
};

struct zero {
    result<value> operator()(std::size_t /*unused*/) const { return value{0}; }
};

struct combine {
    unsigned* calls;
    unsigned* fault;

    result<value> operator()(std::size_t h, value left, value right) const {
        if (++*calls == *fault) {
            return error::stale;
        }
        return value{std::rotl(left.n, 3) + (((static_cast<unsigned>(h) * 2u) + 1u) * right.n)};
    }
};

// CMP-001, CMP-002.
template <class Mode, class CP = wi::no_checkpoints>
using keep = wi::materialization<wi::compressed_commitments<Mode, CP>>;
using rows = wi::compressed_sparse_aos<value, 3, index, std::uint8_t>;
using columns = wi::compressed_sparse_soa<value, 3, index, std::uint8_t>;
template <class Store, class Mode>
using small_tree =
    wi::basic_compressed_sparse_tree<value, wi::sparse_depth<3>, wi::storage<Store>,
                                     wi::sparse_empty<zero>, wi::sparse_parent<combine>,
                                     keep<Mode, wi::checkpoint_interval<1>>>;
using small = small_tree<rows, terminal_paths>;
using manual = wi::basic_tree<value, wi::topology<wi::binary_trie>,
                              keep<terminal_paths, wi::checkpoint_interval<1>>, wi::sparse_depth<3>,
                              wi::sparse_empty<zero>, wi::sparse_parent<combine>,
                              wi::node_layout<wi::lifted_layout>, wi::storage<rows>>;
static_assert(std::same_as<small, manual>);
static_assert(!std::is_move_constructible_v<manual>);
static_assert(std::ranges::bidirectional_range<small const>);
using endpoints = decltype(std::declval<small const&>().nodes());
using terminals = decltype(std::declval<small const&>().leaves());
static_assert(std::same_as<small::stored_type, value>);
static_assert(std::same_as<small::reference, std::ranges::range_reference_t<endpoints>>);
static_assert(std::same_as<small::const_reference, std::ranges::range_reference_t<terminals>>);
static_assert(std::same_as<small::size_type, std::ranges::range_size_t<small>>);
static_assert(std::same_as<small::difference_type, std::ranges::range_difference_t<endpoints>>);
static_assert(!std::ranges::output_range<terminals, value>);
// CMP-007. No borrowed cursor or view may outlive a temporary binding.
template <class Tree>
concept lends_temporary = requires(Tree&& tree_ref) { std::move(tree_ref).begin(); } ||
                          requires(Tree&& tree_ref) { std::move(tree_ref).end(); } ||
                          requires(Tree&& tree_ref) { std::move(tree_ref).cbegin(); } ||
                          requires(Tree&& tree_ref) { std::move(tree_ref).cend(); } ||
                          requires(Tree&& tree_ref) { std::move(tree_ref).rbegin(); } ||
                          requires(Tree&& tree_ref) { std::move(tree_ref).rend(); } ||
                          requires(Tree&& tree_ref) { std::move(tree_ref).crbegin(); } ||
                          requires(Tree&& tree_ref) { std::move(tree_ref).crend(); } ||
                          requires(Tree&& tree_ref) { std::move(tree_ref).nodes(); } ||
                          requires(Tree&& tree_ref) { std::move(tree_ref).leaves(); };
static_assert(!lends_temporary<small> && !lends_temporary<small const>);
static_assert(requires(small const& tree_ref) {
    tree_ref.begin();
    tree_ref.end();
    tree_ref.cbegin();
    tree_ref.cend();
    tree_ref.rbegin();
    tree_ref.rend();
    tree_ref.crbegin();
    tree_ref.crend();
    tree_ref.nodes();
    tree_ref.leaves();
});

static_assert(wi::tree_traits<small>::supports_keys && wi::tree_traits<small>::retains_nodes);
template <class... Options>
concept accepts = requires { typename wi::basic_compressed_sparse_tree<value, Options...>; };
static_assert(!accepts<wi::sparse_empty<zero>>);
static_assert(!accepts<wi::sparse_empty<zero>, wi::sparse_parent<combine>, wi::storage<rows>>);
static_assert(!accepts<wi::sparse_empty<zero>, wi::sparse_parent<combine>,
                       wi::node_layout<wi::linked_layout>>);
static_assert(accepts<wi::sparse_empty<zero>, wi::sparse_parent<combine>>);
template <class I, class H>
concept fits = requires { typename wi::compressed_sparse_aos<value, 256, I, H>; };
static_assert(!fits<int, index> && !fits<bool, index> && !fits<index, std::uint8_t>);
static_assert(fits<index, index> && fits<std::uint64_t, index> && fits<std::size_t, index>);

void limits() {
    BOOST_TEST(wi::compressed_storage_bytes<rows>(1, 2) ==
               sizeof(rows::slot_type) + (2 * sizeof(wi::compressed_checkpoint<value>)));
    BOOST_TEST(wi::compressed_storage_bytes<columns>(1, 0) ==
               sizeof(columns::descriptor_type) + (2 * sizeof(std::optional<value>)));
    BOOST_TEST(wi::compressed_storage_bytes<rows>(65536, 0).error() == error::overflow);
    BOOST_TEST(wi::compressed_storage_bytes<rows>(1, SIZE_MAX).error() == error::overflow);
    using wide = wi::compressed_sparse_aos<value, 3, std::uint64_t>;
    BOOST_TEST(wi::compressed_storage_bytes<wide>(SIZE_MAX, 1).error() == error::overflow);
    auto const limit = SIZE_MAX / sizeof(wi::compressed_checkpoint<value>);
    BOOST_TEST(wi::compressed_storage_bytes<wide>(16, limit).error() == error::overflow);
    static_assert(
        accepts<wi::sparse_depth<65536>, wi::sparse_empty<zero>, wi::sparse_parent<combine>>);
    BOOST_TEST((wi::compressed_storage_size<3, index, terminal_paths>(0) == 0u));
    BOOST_TEST((wi::compressed_storage_size<3, index, terminal_paths>(2) == 5u));
    BOOST_TEST((wi::compressed_storage_size<3, index, patricia_paths>(8) == 15u));
    BOOST_TEST((wi::compressed_storage_size<3, index, patricia_paths>(9).error() ==
                error::invalid_parameters));
    BOOST_TEST((wi::compressed_storage_size<256, index, patricia_paths>(32768) == 65535u));
    BOOST_TEST((wi::compressed_storage_size<256, index, patricia_paths>(32769).error() ==
                error::overflow));
    BOOST_TEST((wi::compressed_storage_size<256, std::size_t, terminal_paths>(SIZE_MAX).error() ==
                error::overflow));
    BOOST_TEST((wi::compressed_checkpoint_size<256, wi::no_checkpoints>(10) == 0u));
    BOOST_TEST((wi::compressed_checkpoint_size<256, wi::checkpoint_interval<16>>(10) == 150u));
    BOOST_TEST((wi::compressed_checkpoint_size<256, wi::checkpoint_interval<4>>(SIZE_MAX).error() ==
                error::overflow));
}

void binding_limits() {
    unsigned calls = 0;
    unsigned fault = 0;
    std::array<rows::slot_type, 1> slots{};
    std::array<wi::compressed_checkpoint<value>, 2> cache{};
    rows table{slots, cache};
    std::array<small::frame_type, 4> work{};
    {
        small first{table, {}, combine{.calls = &calls, .fault = &fault}};
        small const second{table, {}, combine{.calls = &calls, .fault = &fault}};
        BOOST_TEST(second.status().error() == error::already_linked);
        BOOST_TEST(first.insert_or_assign({0}, value{1}, std::span(work).first(3)).error() ==
                   error::insufficient_capacity);
        BOOST_TEST(first.insert_or_assign({0}, value{0}, work).error() ==
                   error::invalid_parameters);
        BOOST_TEST(first.insert_or_assign({0}, value{2}, work).has_value());
        auto before = first.root();
        BOOST_TEST(first.insert_or_assign({4}, value{1}, work).error() ==
                   error::insufficient_capacity);
        BOOST_TEST(first.root() == *before);
        BOOST_TEST(first.checkpoint_count() == 2u);
        BOOST_TEST(first.at({8}) == value{2});
    }
    BOOST_TEST(!slots[0].value && !cache[0].value && !cache[1].value);
    rows missing{slots};
    small short_cache{missing, {}, combine{.calls = &calls, .fault = &fault}};
    BOOST_TEST(short_cache.insert_or_assign({1}, value{3}, work).error() ==
               error::insufficient_capacity);
    BOOST_TEST(short_cache.empty());
    std::array<std::optional<value>, 1> values{};
    columns invalid{values, {}, {}};
    small_tree<columns, terminal_paths> const broken{
        invalid, {}, combine{.calls = &calls, .fault = &fault}};
    BOOST_TEST(!broken.status());
}

template <class Mode, class Tree, class Oracle>
void compare_all(Tree const& tree, Oracle const& oracle, unsigned mask) {
    std::array<value, 3> left{value{0}, value{0}, value{0}};
    std::array<value, 3> right = left;
    auto const count = static_cast<std::size_t>(std::popcount(mask));
    BOOST_TEST(tree.root() == *oracle.root());
    BOOST_TEST_EQ(tree.leaf_count(), count);
    if constexpr (std::same_as<Mode, patricia_paths>) {
        BOOST_TEST_EQ(tree.size(), count != 0 ? (2 * count) - 1 : 0);
    }
    BOOST_TEST_EQ(std::ranges::distance(tree.nodes()), static_cast<std::ptrdiff_t>(tree.size()));
    BOOST_TEST_EQ(std::ranges::distance(tree.leaves()), static_cast<std::ptrdiff_t>(count));
    BOOST_TEST(std::ranges::equal(tree, tree.nodes()));
    for (unsigned i = 0; i < 8; ++i) {
        typename Tree::key_type const query{static_cast<std::uint8_t>(i)};
        BOOST_TEST(tree.at(query) == *oracle.at(query));
        BOOST_TEST(tree.prove(query, left) == *oracle.prove(query, right));
        BOOST_TEST(left == right);
    }
}

template <class Tree>
void check_sequences(Tree const& tree) {
    webcpp::test::check_iterator_laws(tree);
    webcpp::test::check_iterator_laws(tree.nodes());
    webcpp::test::check_iterator_laws(tree.leaves());
    BOOST_TEST(tree.cbegin() == tree.begin() && tree.cend() == tree.end());
    BOOST_TEST(tree.crbegin() == tree.rbegin() && tree.crend() == tree.rend());
    BOOST_TEST(std::ranges::equal(std::ranges::subrange(tree.crbegin(), tree.crend()),
                                  tree.nodes() | std::views::reverse));
}

// The Gray walk ends with an empty tree. Reuse its slots and then clear the binding.
template <class Mode, class Tree, class Workspace>
void check_reuse(Tree& tree, Workspace& work) {
    BOOST_TEST(tree.erase({7}, work).has_value() && tree.empty());
    check_sequences(tree);
    BOOST_TEST(tree.insert_or_assign({0}, value{1}, work).has_value());
    BOOST_TEST(tree.insert_or_assign({4}, value{2}, work).has_value());
    BOOST_TEST_EQ(tree.size(), (std::same_as<Mode, terminal_paths>) ? 5u : 3u);
    check_sequences(tree);
    tree.clear();
    BOOST_TEST(tree.empty() && tree.checkpoint_count() == 0u && tree.begin() == tree.end());
}

// CMP-003, CMP-005, CMP-007. Visit all subsets in Gray order across two layouts.
template <class Mode, class Store>
void exhaustive(Store& table) {
    using model = small_tree<Store, Mode>;
    using full = wi::sparse_tree<value, wi::sparse_depth<3>, wi::sparse_empty<zero>,
                                 wi::sparse_parent<combine>>;
    std::array<wi::sparse_slot<value>, 15> storage{};
    wi::sparse_aos<value> ordinary{storage};
    unsigned calls = 0;
    unsigned fault = 0;
    combine const parent{.calls = &calls, .fault = &fault};
    full oracle{ordinary, {}, parent};
    model tree{table, {}, parent};
    BOOST_TEST(tree.status().has_value());
    BOOST_TEST_EQ(table.capacity(), storage.size());
    BOOST_TEST_EQ(table.checkpoint_capacity(), 16u);
    BOOST_TEST_EQ(tree.capacity(), table.capacity());
    std::array<typename model::frame_type, model::workspace_size> work{};
    std::array<full::frame_type, 4> reference{};
    std::array<value, 3> short_path{value{0}, value{0}, value{0}};
    BOOST_TEST(tree.prove({0}, std::span(short_path).first(2)).error() ==
               error::insufficient_capacity);
    unsigned previous = 0;
    for (unsigned n = 1; n <= 256; ++n) {
        auto const mask = (n & 255u) ^ ((n & 255u) >> 1u);
        auto const pos = static_cast<unsigned>(std::countr_zero(previous ^ mask));
        typename model::key_type const key{static_cast<std::uint8_t>(pos)};
        if ((mask & (1u << pos)) != 0u) {
            if (!BOOST_TEST(tree.insert_or_assign(key, value{n}, work).has_value())) {
                return;
            }
            BOOST_TEST(oracle.insert_or_assign(key, value{n}, reference).has_value());
        } else {
            BOOST_TEST(tree.erase(key, work).has_value());
            BOOST_TEST(oracle.erase(key, reference).has_value());
        }
        compare_all<Mode>(tree, oracle, mask);
        previous = mask;
    }
    check_reuse<Mode>(tree, work);
}

template <class Mode>
void layouts() {
    std::array<wi::compressed_checkpoint<value>, 16> cache{};
    std::array<rows::slot_type, 15> slots{};
    rows row_store{slots, cache};
    exhaustive<Mode>(row_store);
    std::array<std::optional<value>, 15> endpoint{};
    std::array<std::optional<value>, 15> incoming{};
    std::array<columns::descriptor_type, 15> descriptor{};
    columns column_store{endpoint, incoming, descriptor, cache};
    exhaustive<Mode>(column_store);
}

// CMP-004, CMP-006. Every divergence after splitting and collapsing an edge.
template <class Mode, std::size_t K>
void divergence() {
    using store = wi::compressed_sparse_aos<unsigned, 256, index>;

    struct empty {
        result<unsigned> operator()(std::size_t /*unused*/) const { return 0u; }
    };

    struct branch {
        unsigned* calls;

        result<unsigned> operator()(std::size_t h, unsigned a, unsigned b) const {
            ++*calls;
            return std::rotl(a, 3) + (((2u * static_cast<unsigned>(h)) + 1u) * b);
        }
    };

    using model =
        wi::basic_compressed_sparse_tree<unsigned, wi::storage<store>,
                                         keep<Mode, wi::checkpoint_interval<K>>,
                                         wi::sparse_empty<empty>, wi::sparse_parent<branch>>;
    std::array<store::slot_type, std::same_as<Mode, terminal_paths> ? 258 : 3> slots{};
    std::array<wi::compressed_checkpoint<unsigned>, 512 / K> checkpoints{};
    std::array<typename model::frame_type, 257> work{};
    store arena{slots, checkpoints};
    unsigned calls = 0;
    branch const parent{&calls};
    model tree{arena, {}, parent};
    using lift = wi::trees::reduction_traits<wi::lifted_layout>;
    wi::lsb_path<256> const bits{};
    ms::key const key{};
    BOOST_TEST(!lift::lift<256>(1u, key, 257, 1, bits, empty{}, parent));
    BOOST_TEST(!lift::lift<256>(1u, key, 3, 4, bits, empty{}, parent));
    BOOST_TEST(lift::lift<256>(1u, key, 4, 4, bits, empty{}, parent) == 1u && calls == 0);
    BOOST_TEST(tree.insert_or_assign(key, 17u, work).has_value());
    std::array<unsigned, 256> proof{};
    for (unsigned bit = 0; bit < 256; ++bit) {
        auto other = key;
        other[bit / 8] = static_cast<std::uint8_t>(1u << (bit % 8));
        calls = 0;
        BOOST_TEST(tree.prove(other, proof) == false);
        BOOST_TEST_EQ(calls, (255 - bit) % K);
        auto before = tree.root();
        BOOST_TEST(wi::verify_sparse_absence<256>(*before, other, proof, bits, empty{}, parent) ==
                   true);
        BOOST_TEST(tree.insert_or_assign(other, 42u, work).has_value());
        BOOST_TEST(tree.prove(other, proof) == true);
        BOOST_TEST(wi::verify_sparse_update<256>(*before, *tree.root(), other, 0u, 42u, proof, bits,
                                                 parent) == true);
        BOOST_TEST(tree.insert_or_assign(other, 77u, work).has_value());
        BOOST_TEST(tree.erase(other, work).has_value());
        BOOST_TEST(tree.root() == *before);
    }
}

// CMP-008. Fail after a successful shadow edit and during sibling reconstruction.
void rollback() {
    std::array<rows::slot_type, 8> slots{};
    std::array<rows::slot_type, 8> copy{};
    std::array<wi::compressed_checkpoint<value>, 8> checkpoints{};
    std::array<wi::compressed_checkpoint<value>, 8> more{};
    rows live{slots, checkpoints};
    rows scratch{copy, more};
    unsigned calls = 0;
    unsigned fault = 0;
    small tree{live, {}, combine{.calls = &calls, .fault = &fault}};
    std::array<small::frame_type, 4> work{};
    BOOST_TEST(tree.insert_or_assign({0}, value{1}, work).has_value());
    auto before = tree.root();
    std::array batch{
        small::edit_type{.key = {1}, .value = value{7}},
        small::edit_type{.key = {0}, .value = std::nullopt},
    };
    {
        std::array<rows::slot_type, 7> short_table{};
        std::array<wi::compressed_checkpoint<value>, 7> short_cache{};
        rows fewer_nodes{short_table, more};
        rows fewer_checkpoints{copy, short_cache};
        BOOST_TEST(tree.apply_batch(batch, fewer_nodes, work).error() == error::invalid_parameters);
        BOOST_TEST(tree.apply_batch(batch, fewer_checkpoints, work).error() ==
                   error::invalid_parameters);
        BOOST_TEST(tree.root() == *before && tree.at({0}) == value{1});
    }
    fault = calls + 4;
    BOOST_TEST(tree.apply_batch(batch, scratch, work).error() == error::stale);
    BOOST_TEST(tree.root() == *before && tree.at({1}) == value{0} && tree.checkpoint_count() == 2u);
    BOOST_TEST(tree.apply_batch(batch, scratch, work).has_value());
    BOOST_TEST(tree.at({1}) == value{7} && tree.at({0}) == value{0});
    BOOST_TEST(tree.apply_batch(batch, live, work).error() == error::already_linked);
}

// CMP-002. The reserved link must never identify the last slot.
void index_limits() {
    using store = wi::compressed_sparse_aos<value, 3, std::uint8_t, std::uint8_t>;
    using model = small_tree<store, terminal_paths>;
    std::array<store::slot_type, 256> slots{};
    store excess{slots};
    store exact{std::span(slots).first(255)};
    unsigned calls = 0;
    unsigned fault = 0;
    model invalid{excess, {}, combine{.calls = &calls, .fault = &fault}};
    BOOST_TEST(invalid.status().error() == error::overflow);
    BOOST_TEST(invalid.root().error() == error::overflow &&
               invalid.at({0}).error() == error::overflow);
    BOOST_TEST(invalid.prove({0}, {}).error() == error::overflow);
    BOOST_TEST(invalid.erase({0}, {}).error() == error::overflow);
    model const valid{exact, {}, combine{.calls = &calls, .fault = &fault}};
    BOOST_TEST(valid.status().has_value() && valid.capacity() == 255);
}

struct msb {
    using key_type = std::array<std::uint8_t, 1>;

    bool operator()(key_type const& address, std::size_t offset) const {
        return static_cast<bool>(address[0] & (0x80u >> offset));
    }
};

struct entry {
    msb::key_type address;
    value commitment;
};

struct extract {
    using type = msb::key_type;

    type operator()(entry const& row) const { return row.address; }
};

// CMP-004, CMP-005, CMP-008. Partial byte equivalence and callback failure.
void projected() {
    using model =
        wi::basic_compressed_sparse_tree<value, wi::sparse_depth<3>, wi::sparse_bits<msb>,
                                         wi::sparse_empty<zero>, wi::sparse_parent<combine>,
                                         boost::intrusive::key_of_value<extract>>;
    using store = model::storage_type;
    std::array<store::slot_type, 5> slots{};
    store arena{slots};
    unsigned calls = 0;
    unsigned fault = 0;
    model tree{arena, {}, combine{.calls = &calls, .fault = &fault}};
    std::array<model::frame_type, 4> work{};
    std::array<value, 4> path{value{0}, value{0}, value{0}, value{123}};
    BOOST_TEST(
        tree.insert_or_assign(entry{{0x81}, value{2}}, &entry::commitment, work).has_value());
    auto root = tree.root();
    BOOST_TEST(tree.at({0x9f}) == value{2});
    BOOST_TEST(tree.prove({0x81}, path).error() == error::invalid_parameters);
    auto const out = std::span(path).first(3);
    fault = calls + 1;
    BOOST_TEST(tree.prove({0}, out).error() == error::stale);
    for (unsigned i = 1; i <= 5; ++i) {
        fault = calls + i;
        BOOST_TEST(tree.insert_or_assign({0}, value{17}, work).error() == error::stale);
        BOOST_TEST(tree.root() == *root && tree.size() == 1u);
    }
    fault = 0;
    BOOST_TEST(tree.prove({0}, out) == false);
    BOOST_TEST(wi::verify_sparse_absence<3>(*root, msb::key_type{0}, out, msb{}, zero{},
                                            combine{&calls, &fault}) == true);
    BOOST_TEST(path.back() == value{123});
    auto first = tree.cbegin();
    auto const last = tree.cend();
    auto const copy = first;
    BOOST_TEST(*copy == value{2} && ++first == last && *copy == value{2});
    BOOST_TEST(std::ranges::equal(tree.nodes() | std::views::reverse, tree));
    BOOST_TEST(tree.rbegin() != tree.rend() && *tree.rbegin() == value{2});
}

struct lifetime {
    int* count;
    unsigned payload;
    lifetime() = delete;

    lifetime(int& live, unsigned v) noexcept : count(&live), payload(v) { ++*count; }

    lifetime(lifetime const& rhs) noexcept : lifetime(*rhs.count, rhs.payload) {}

    lifetime(lifetime&& rhs) noexcept : lifetime(*rhs.count, rhs.payload) {}

    lifetime& operator=(lifetime const&) = default;
    lifetime& operator=(lifetime&&) = default;

    ~lifetime() { --*count; }

    bool operator==(lifetime const&) const = default;
};

// CMP-002, CMP-008. Every endpoint, top, checkpoint and frame owns a distinct lifetime.
void lifetimes() {
    int live = 0;
    auto const empty = [&](std::size_t) -> result<lifetime> { return lifetime{live, 0}; };
    auto const combine_values = [&](std::size_t, lifetime const& a,
                                    lifetime const& b) -> result<lifetime> {
        return lifetime{live, a.payload + b.payload};
    };
    using model =
        wi::basic_compressed_sparse_tree<lifetime, wi::sparse_depth<4>,
                                         wi::sparse_empty<decltype(empty)>,
                                         wi::sparse_parent<decltype(combine_values)>,
                                         keep<patricia_paths, wi::checkpoint_interval<2>>>;
    using store = model::storage_type;
    std::array<store::slot_type, 3> slots{};
    std::array<wi::compressed_checkpoint<lifetime>, 2> cache{};
    store table{slots, cache};
    BOOST_TEST_EQ(live, 0);
    {
        model tree{table, empty, combine_values};
        std::array<model::frame_type, 5> work{};
        BOOST_TEST(tree.insert_or_assign({0}, lifetime{live, 1}, work).has_value());
        BOOST_TEST(tree.insert_or_assign({1}, lifetime{live, 2}, work).has_value());
        BOOST_TEST(tree.erase({0}, work).has_value());
        BOOST_TEST(tree.insert_or_assign({0}, lifetime{live, 3}, work).has_value());
    }
    BOOST_TEST_EQ(live, 0);
}

// CMP-009. Check both complete commitments against independent Taproot vectors.
void mssmt(bool v1) {
    ms::empty_chain chain{};
    if (!BOOST_TEST(ms::fill(chain).has_value())) {
        return;
    }
    using store = wi::compressed_sparse_aos<ms::sum, 256, index>;
    using model =
        wi::basic_compressed_sparse_tree<ms::sum, wi::storage<store>, keep<patricia_paths>,
                                         wi::sparse_empty<ms::zero_table>,
                                         wi::sparse_parent<ms::branch>>;
    std::array<store::slot_type, 3> slots{};
    std::array<model::frame_type, 257> work{};
    store arena{slots};
    ms::zero_table const zeros{&chain};
    ms::branch const parent{.values = &chain, .version_one = v1};
    model tree{arena, zeros, parent};
    ms::key const a{};
    ms::key const b{1};
    ms::key const c{2};
    auto left = ms::leaf("left", 3);
    auto right = ms::leaf("right", 5);
    BOOST_TEST(tree.insert_or_assign(a, *left, work).has_value());
    BOOST_TEST(tree.insert_or_assign(b, *right, work).has_value());
    auto root = tree.root();
    BOOST_TEST_EQ(root->total, 8u);
    BOOST_TEST(ms::hex(*root) ==
               (v1 ? "c7901fd145288ed984460ce100ce23dfea0c00435f01e836b8b2766f964c9a6f"
                   : "0b37c4a105f9d928c87dfbe9f1329b4e7d41746fe956dfdb33cedce26348dd42"));
    ms::proof siblings{};
    BOOST_TEST(tree.prove(a, siblings) == true);
    BOOST_TEST(wi::verify_sparse_inclusion<256>(*root, a, *left, siblings, wi::lsb_path<256>{},
                                                zeros, parent) == true);
    BOOST_TEST(wi::verify_sparse_inclusion<256>(*root, a, *right, siblings, wi::lsb_path<256>{},
                                                zeros, parent) == false);
    BOOST_TEST(tree.prove(c, siblings) == false);
    BOOST_TEST(wi::verify_sparse_absence<256>(*root, c, siblings, wi::lsb_path<256>{}, zeros,
                                              parent) == true);
    BOOST_TEST(tree.insert_or_assign(a, *ms::leaf("high", UINT64_MAX), work).error() ==
               error::overflow);
    BOOST_TEST(tree.root() == *root);
    BOOST_TEST(tree.insert_or_assign(b, *left, work).has_value());
    BOOST_TEST(tree.root()->total == 6);
    BOOST_TEST(tree.erase(a, work).has_value());
    BOOST_TEST(tree.root()->total == 3);
    BOOST_TEST(tree.erase(b, work).has_value());
    BOOST_TEST(tree.root() == chain[256]);
}

int run_tests() {
    limits();
    binding_limits();
    index_limits();
    projected();
    lifetimes();
    layouts<terminal_paths>();
    layouts<patricia_paths>();
    divergence<terminal_paths, 16>();
    divergence<patricia_paths, 4>();
    divergence<patricia_paths, 8>();
    divergence<patricia_paths, 16>();
    divergence<patricia_paths, 32>();
    divergence<patricia_paths, 64>();
    rollback();
    mssmt(false);
    mssmt(true);
    return boost::report_errors();
}

}  // namespace

int main() {
#ifdef WEBCPP_HAS_EXCEPTIONS
    try {
        return run_tests();
    } catch (...) {
        return 1;
    }
#else
    return run_tests();
#endif
}
