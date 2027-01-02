// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/incremental_tree.hpp>

#include <boost/intrusive/options.hpp>

// TRE-002. Check a mismatched option before including the keyed implementation.
namespace {
template <class Option>
concept stream_choice =
    requires { typename webcpp::intrusive::basic_incremental_tree<unsigned, Option>; };
static_assert(!stream_choice<boost::intrusive::key_of_value<void>>);
}  // namespace

#include <webcpp/intrusive/tree.hpp>

#include "support/dense_operations.hpp"
#include "support/level_operations.hpp"
#include "support/sequence_contract.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/iterator/iterator_categories.hpp>
#include <boost/system/result.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <optional>
#include <ranges>
#include <span>
#include <utility>

#if defined(WEBCPP_HASH_CONFIG_HPP) || defined(WEBCPP_CRYPTO_CONFIG_HPP)
#error "Tree configuration must not introduce a digest provider"
#endif

namespace {
namespace wi = webcpp::intrusive;
namespace trees = wi::trees;
using boost::system::result;

struct add {
    result<unsigned> operator()(std::uint64_t /*unused*/, unsigned left, unsigned right) const {
        return left + right;
    }
};

struct zero {
    result<unsigned> operator()(std::size_t&& /*unused*/) const { return 0u; }
};

struct rules {
    using value_type = unsigned;
    unsigned* failures = nullptr;

    [[nodiscard]] result<unsigned> parent(std::size_t height, unsigned left, unsigned right) const {
        if ((failures != nullptr) && *failures == height) {
            return wi::error::conflict;
        }
        return left + right;
    }

    [[nodiscard]] static result<unsigned> unpaired(std::size_t /*unused*/, unsigned value) {
        return value;
    }

    [[nodiscard]] static result<unsigned> empty_root() { return 0u; }
};

struct record {
    unsigned id;
};

using small = boost::intrusive::size_type<std::uint8_t>;
using invalid = boost::intrusive::size_type<bool>;
using reduce = wi::reduction<rules>;
using binary = wi::topology<wi::binary_topology>;
using peaks = wi::materialization<wi::subtree_roots>;
using all = wi::materialization<wi::all_nodes>;
using levels = wi::storage<wi::level_storage>;
using indexed = wi::storage<wi::indexed_storage>;
using growing = wi::growth<wi::append_only>;
using stream = wi::basic_incremental_tree<unsigned, reduce, small>;
using fixed = wi::basic_dense_tree<unsigned>;
using heap = wi::basic_dense_tree<unsigned, wi::storage<wi::heap_storage>>;
using history = wi::basic_mmr<unsigned>;
using empty_op = wi::sparse_empty<zero>;
using parent_op = wi::sparse_parent<add>;
using depth = wi::sparse_depth<3>;
using trie = wi::basic_sparse_tree<unsigned, depth, empty_op, parent_op>;

// TRE-001. A repeated dimension is resolved before validation.
using selected = wi::make_tree<unsigned, invalid, levels, reduce, small, binary, peaks, growing>;
static_assert(std::same_as<selected::type, stream>);
static_assert(
    std::same_as<selected::traits_type, wi::make_tree<unsigned, small, reduce>::traits_type>);
static_assert(std::same_as<selected::traits_type::storage_type, wi::level_storage>);
static_assert(std::same_as<selected::traits_type::reduction_type, rules>);
static_assert(std::same_as<stream, wi::basic_frontier<unsigned, rules, std::uint8_t>>);
static_assert(std::same_as<wi::basic_tree<unsigned>, wi::basic_incremental_tree<unsigned>>);
static_assert(std::same_as<wi::basic_tree<unsigned, all>, fixed>);
static_assert(std::same_as<wi::basic_tree<unsigned, all, binary, indexed>, fixed>);
static_assert(!std::same_as<fixed, heap>);
static_assert(std::same_as<wi::basic_tree<unsigned, all, growing>, history>);
static_assert(
    std::same_as<
        wi::basic_tree<unsigned, wi::topology<wi::binary_trie>, parent_op, depth, empty_op>, trie>);
static_assert(std::same_as<trie, wi::sparse_tree<unsigned, empty_op, parent_op, depth>>);

// TRE-002. Never instantiate an unusable binding or silently drop an option.
template <class... Options>
concept accepts = requires { typename wi::make_tree<unsigned, Options...>::type; };
static_assert(!accepts<int> && !accepts<invalid> && !accepts<wi::reduction<int>>);
static_assert(!accepts<wi::topology<int>> && !accepts<wi::materialization<int>>);
static_assert(!accepts<wi::storage<int>> && !accepts<wi::growth<int>>);
static_assert(!accepts<wi::growth<wi::fixed_extent>, peaks>);
static_assert(!accepts<levels, all> && !accepts<indexed, growing, all>);
static_assert(!accepts<all, reduce> && !accepts<all, growing, small>);
static_assert(!accepts<parent_op> && !accepts<depth, empty_op, parent_op>);
static_assert(!accepts<wi::topology<wi::binary_trie>, parent_op>);
static_assert(!accepts<wi::topology<wi::binary_trie>, empty_op, parent_op, wi::sparse_depth<0>>);
static_assert(!accepts<wi::topology<wi::binary_trie>, empty_op, parent_op, levels>);

template <class Value>
concept valid_value = requires { typename wi::make_tree<Value>::type; };

struct immobile {
    immobile(immobile&&) = delete;
};

struct fallible_move {
    fallible_move(fallible_move&&) noexcept(false);
};

static_assert(!valid_value<immobile> && !valid_value<fallible_move>);

struct abstract_rules {
    virtual ~abstract_rules() = default;
    using value_type = unsigned;
    [[nodiscard]] virtual result<unsigned> parent(std::size_t, unsigned, unsigned) const = 0;
};

struct invalid_bits {
    using key_type = unsigned;
    static inline std::size_t max_depth{3};

    bool operator()(unsigned /*unused*/, std::size_t /*unused*/) const { return false; }
};

static_assert(
    !accepts<wi::topology<wi::binary_trie>, empty_op, parent_op, wi::sparse_bits<invalid_bits>>);

struct wrong_conversion : rules {
    using leaf_type = unsigned;

    [[nodiscard]] static int leaf(unsigned /*unused*/) { return 0; }
};

static_assert(!valid_value<std::nullopt_t> && !valid_value<std::in_place_t>);
static_assert(!accepts<wi::reduction<abstract_rules>>);
static_assert(!accepts<wi::reduction<wrong_conversion>>);
static_assert(!accepts<wi::topology<wi::binary_trie>, empty_op, parent_op,
                       boost::intrusive::key_of_value<void>>);

template <class Tree>
concept can_reset_history = requires(Tree const& state) { state.begin().base()->reset(); } ||
                            requires(Tree const& state) { state.nodes().base()[0].reset(); };
static_assert(!can_reset_history<history>);

// TRE-003. Rows match the guide. Probe availability independently of the concepts.
template <class Tree>
concept has_update = requires(Tree& state) { state.update_leaf(0, 1u); };
template <class Tree>
concept has_dirty = requires(Tree& state) {
    state.dirty_nodes();
    state.recompute_dirty(add{});
};
template <class Tree>
concept has_nodes = requires(Tree const& state) {
    state.nodes();
    state.leaves();
};
template <class Tree>
concept has_append = requires(Tree& state) { state.append(1u); } ||
                     requires(Tree& state) { state.append(1u, add{}); };
template <class Tree>
concept has_root = requires(Tree const& state) { state.root(); };
template <class Tree>
concept lends = requires(Tree&& state) { std::move(state).begin(); };

template <class Tree, bool Extend, bool Retained, bool Replace, bool Keyed, bool Single>
constexpr bool row =
    trees::readable<Tree> && trees::traversable<Tree> &&
    std::ranges::bidirectional_range<Tree const> && std::ranges::sized_range<Tree const> &&
    !std::ranges::borrowed_range<Tree> && !lends<Tree> && trees::appendable<Tree> == Extend &&
    has_append<Tree> == Extend && trees::materialized<Tree> == Retained &&
    has_nodes<Tree> == Retained && trees::updatable<Tree> == Replace &&
    has_update<Tree> == Replace && has_dirty<Tree> == Replace && trees::keyed<Tree> == Keyed &&
    trees::single_root<Tree> == Single && has_root<Tree> == Single;
static_assert(row<stream, true, false, false, false, true>);
static_assert(row<fixed, false, true, true, false, true>);
static_assert(row<history, true, true, false, false, false>);
static_assert(row<trie, false, true, false, true, true>);
static_assert(!trees::readable<int> && !trees::traversable<int>);
static_assert(!trees::appendable<stream const> && !trees::updatable<fixed const>);
static_assert(!trees::keyed<trie const> && !trees::single_root<wi::basic_tree<unsigned>>);
static_assert(!trees::updatable<decltype(std::declval<fixed&>().view())>);
static_assert(std::ranges::random_access_range<history const>);
static_assert(!std::ranges::random_access_range<fixed const> &&
              !std::ranges::random_access_range<trie const>);
static_assert(std::same_as<std::ranges::range_reference_t<trie>, unsigned const&>);
static_assert(std::same_as<std::ranges::range_reference_t<history>, unsigned const&>);
static_assert(std::same_as<std::ranges::range_value_t<fixed>, std::size_t>);

// ELM-006. Bidirectional traversal is independent of how a cursor reads.
// Legacy readers can rely only on an input category for a position by value.
template <class Iter>
concept bidirectional_cursor =
    std::bidirectional_iterator<Iter> && !std::random_access_iterator<Iter> &&
    std::derived_from<typename boost::iterators::iterator_traversal<Iter>::type,
                      boost::bidirectional_traversal_tag>;
static_assert(bidirectional_cursor<fixed::iterator>);
static_assert(bidirectional_cursor<stream::iterator>);
static_assert(bidirectional_cursor<trie::iterator>);
static_assert(std::same_as<std::iter_reference_t<fixed::iterator>, std::size_t>);
static_assert(std::same_as<std::iter_reference_t<stream::iterator>, unsigned const&>);
using position_category = std::iterator_traits<fixed::iterator>::iterator_category;
static_assert(std::derived_from<position_category, std::input_iterator_tag>);
static_assert(!std::derived_from<position_category, std::forward_iterator_tag>);

template <trees::traversable Tree>
void check_range(Tree const& tree) {
    auto left = tree.begin();
    auto const saved = left;
    auto right = tree.end();
    BOOST_TEST(std::ranges::distance(left, right) == static_cast<std::ptrdiff_t>(tree.size()));
    BOOST_TEST(tree.empty() == (left == right));
    if (!tree.empty()) {
        auto const first = *left++;
        BOOST_TEST(first == *saved);
        BOOST_TEST(*--left == first);
        BOOST_TEST(*--right == *tree.rbegin());
        BOOST_TEST(std::ranges::equal(tree | std::views::reverse,
                                      std::ranges::subrange(tree.rbegin(), tree.rend())));
    }
}

// ELM-001. The payload cannot be converted from a position. Using unsigned
// alone would hide a type error on targets where size_t is unsigned.
struct payload {
    unsigned data;

    explicit payload(unsigned value) : data(value) {}

    bool operator==(payload const&) const = default;
};

using table = wi::basic_dense_tree<payload>;
using reader = decltype(std::declval<table const&>().view());
static_assert(std::same_as<table::value_type, std::size_t>);
static_assert(std::same_as<table::stored_type, payload>);
static_assert(std::same_as<table::reference, std::size_t>);
static_assert(std::same_as<wi::tree_traits<table>::stored_type, payload>);
static_assert(std::same_as<wi::tree_traits<table>::value_type, std::size_t>);
static_assert(webcpp::test::sequence_contract<table> && webcpp::test::sequence_contract<reader>);
static_assert(webcpp::test::reverse_contract<table> && webcpp::test::reverse_contract<reader>);
static_assert(trees::updatable<table> && !trees::updatable<reader>);
static_assert(trees::single_root<reader> && trees::single_root<table>);
static_assert(wi::commitment_view<table> && wi::commitment_view<reader>);
static_assert(std::same_as<decltype(std::declval<reader const&>().root()), payload const*>);
static_assert(std::same_as<std::ranges::range_value_t<decltype(std::declval<reader>().roots())>,
                           std::size_t>);
static_assert(webcpp::test::sequence_contract<wi::frontier<payload const>>);
static_assert(webcpp::test::sequence_contract<wi::mmr<payload const>>);
static_assert(std::same_as<wi::frontier<payload const>::slot_type, std::optional<payload const>>);
static_assert(std::same_as<wi::frontier<payload const>::reference, payload const&>);

// An external model can omit associated names. If present they must agree.
struct external_range {
    unsigned const* first{};
    unsigned const* last{};

    [[nodiscard]] unsigned const* begin() const { return first; }

    [[nodiscard]] unsigned const* end() const { return last; }

    [[nodiscard]] unsigned leaf_count() const;
    [[nodiscard]] unsigned capacity() const;
    [[nodiscard]] unsigned size() const;
    [[nodiscard]] bool empty() const;
};

struct wrong_element : external_range {
    using value_type = payload;
};

struct wrong_reference : external_range {
    using value_type = unsigned;
    using const_reference = unsigned&;
};

static_assert(trees::traversable<external_range>);
static_assert(!trees::traversable<wrong_element> && !trees::traversable<wrong_reference>);

struct adapter {
    using value_type = unsigned;
    [[nodiscard]] std::size_t leaf_count() const;
    [[nodiscard]] unsigned domain() const;
    [[nodiscard]] unsigned const* find(std::size_t) const;
};

struct wrong_lookup : adapter {
    using stored_type = payload;
};

static_assert(wi::commitment_view<adapter> && !wi::commitment_view<wrong_lookup>);
static_assert(!wi::commitment_view<int> && !trees::updatable<int>);

// ELM-002. Keep the same positions even when there is no current root.
template <class Tree, class View>
void check_positions(Tree& tree, View const& snapshot) {
    constexpr std::array<std::size_t, 6> expected{0, 1, 2, 3, 4, 5};
    std::array<typename Tree::value_type, 7> output{};
    output.back() = 77;
    auto const copied = std::ranges::copy(tree, output.begin());
    BOOST_TEST(copied.in == tree.end() && copied.out == output.begin() + 6);
    BOOST_TEST(output.back() == 77 && std::ranges::equal(expected, std::span(output).first(6)));
    BOOST_TEST(std::ranges::equal(snapshot, expected) &&
               std::ranges::equal(tree.nodes(), expected));
    BOOST_TEST(std::ranges::equal(snapshot.roots(), std::array<std::size_t, 1>{3}));
    BOOST_TEST(std::ranges::equal(tree.leaves(), std::array<std::size_t, 3>{0, 2, 4}));
    BOOST_TEST(tree.size() == 6 && tree.leaf_count() == 3 && tree.capacity() == 7);
    check_range(snapshot);
}

template <class Order, class Store>
void positions(Store slots) {
    using model = wi::basic_dense_tree<payload, wi::node_layout<Order>, wi::storage<Store>>;
    auto tree = model::bind(3, slots);
    if (!BOOST_TEST(tree.has_value())) {
        return;
    }
    auto const snapshot = tree->view();
    check_positions(*tree, snapshot);
    for (unsigned i = 0; i < 3; ++i) {
        BOOST_TEST(tree->update_leaf(i, payload{i + 1}));
    }
    BOOST_TEST(tree->set_padding(3, payload{0}));
    auto sum = [](std::size_t, payload const& left, payload const& right) -> result<payload> {
        return payload{left.data + right.data};
    };
    BOOST_TEST(tree->recompute_dirty(sum));
    BOOST_TEST(snapshot.root() && snapshot.root()->data == 6);
    BOOST_TEST(snapshot.find(6) && !snapshot.contains(6));
    check_positions(*tree, snapshot);
    auto const copy_leaf = [](std::size_t, payload const&) -> result<void> {
        BOOST_ERROR("equal snapshots must not emit edits");
        return {};
    };
    BOOST_TEST(wi::diff(snapshot, *tree, copy_leaf) == result<std::size_t>(1));
    BOOST_TEST(tree->update_leaf(2, payload{8}));
    BOOST_TEST(!snapshot.root() && !std::ranges::empty(snapshot.dirty_nodes()));
    check_positions(*tree, snapshot);
    tree->clear();
    check_positions(*tree, snapshot);
    BOOST_TEST(!snapshot.root() && !snapshot.find(0));
}

// A directly bound history can hold const commitments in optional slots.
void qualified_history() {
    std::array<std::optional<payload const>, 3> slots{};
    wi::mmr<payload const> history_tree(slots);
    auto const combine = [](std::uint64_t, payload const& left,
                            payload const& right) -> result<payload const> {
        return payload{left.data + right.data};
    };
    if (!BOOST_TEST(history_tree.append(payload{1}, combine) &&
                    history_tree.append(payload{2}, combine))) {
        return;
    }
    auto roots = history_tree.roots();
    static_assert(std::same_as<std::ranges::range_reference_t<decltype(roots)>, payload const&>);
    if (!BOOST_TEST(std::ranges::equal(roots, std::array{payload{3}}))) {
        return;
    }
    auto const& last_slot = slots.back();
    if (!last_slot.has_value()) {
        BOOST_ERROR("The completed pair must occupy the final postorder slot");
        return;
    }
    BOOST_TEST(&*roots.begin() == &*last_slot);
}

struct read_empty {
    result<unsigned volatile> operator()(std::size_t) const;
};

struct read_parent {
    result<unsigned volatile> operator()(std::size_t, unsigned const volatile&,
                                         unsigned const volatile&) const;
};

using qualified_sparse = wi::sparse_tree<unsigned volatile, wi::sparse_empty<read_empty>,
                                         wi::sparse_parent<read_parent>>;
static_assert(webcpp::test::sequence_contract<qualified_sparse>);
static_assert(std::same_as<qualified_sparse::stored_type, unsigned volatile>);

void elements() {
    qualified_history();
    std::array<wi::dense_slot<payload>, 7> rows{};
    std::array<std::optional<payload>, 7> values{};
    std::array<bool, 7> dirty{};
    wi::dense_aos<payload> const records{rows};
    wi::dense_soa<payload> const columns{.values = values, .dirty_flags = dirty};
    positions<wi::inorder_layout>(records);
    positions<wi::heap_layout>(records);
    positions<wi::inorder_layout>(columns);
    positions<wi::heap_layout>(columns);
}

// TRE-004. A failed final carry must keep both the prefix and its iterators.
void incremental() {
    stream::storage_for<4> slots{};
    unsigned fail_at = 9;
    stream tree(slots, rules{&fail_at});
    check_range(tree);
    constexpr std::array<record, 7> inputs{{{1}, {2}, {3}, {4}, {5}, {6}, {7}}};
    if (!BOOST_TEST(tree.append_range(inputs, &record::id).has_value())) {
        return;
    }
    BOOST_TEST(tree.size() == 3 && tree.leaf_count() == 7);
    auto const prior = tree.begin();
    fail_at = 2;
    BOOST_TEST(tree.append(8u).error() == wi::error::conflict);
    BOOST_TEST(*prior == 10 && tree.size() == 3);
    fail_at = 9;
    for (unsigned n = 8; n <= 15; ++n) {
        if (!BOOST_TEST(tree.append(n).has_value())) {
            return;
        }
        check_range(tree);
        BOOST_TEST(tree.size() == std::popcount(n));
        BOOST_TEST(tree.root() == result<unsigned>(n * (n + 1) / 2));
    }
    BOOST_TEST(tree.append(16u).error() == wi::error::insufficient_capacity);
    wi::basic_tree<unsigned>::storage_for<2> scratch{};
    wi::basic_tree<unsigned> unbound(scratch);
    add parent;
    BOOST_TEST(unbound.append(3u, parent).has_value());
    BOOST_TEST(unbound.append_range(std::array{2u, 1u}, parent).has_value());
    BOOST_TEST(unbound.size() == 2);
}

// TRE-005. Position numbers are independent of physical order.
template <class Tree>
void layout_case(std::size_t root_index) {
    std::array<wi::dense_slot<unsigned>, 32> slots{};
    slots.back().value = 123;
    auto tree = Tree::bind(13, slots);
    if (!BOOST_TEST(tree.has_value())) {
        return;
    }
    BOOST_TEST(tree->size() == 27 && tree->capacity() == 31 && !tree->empty());
    BOOST_TEST(tree->index_of(15) == root_index);
    check_range(*tree);
    BOOST_TEST(std::ranges::equal(*tree, tree->nodes()));
    for (unsigned n = 0; n < 13; ++n) {
        BOOST_TEST(tree->update_leaf(n, n + 1).has_value());
    }
    for (unsigned n = 13; n < 16; ++n) {
        BOOST_TEST(tree->set_padding(n, 0).has_value());
    }
    if (!BOOST_TEST(tree->recompute_dirty(add{}).has_value())) {
        return;
    }
    BOOST_TEST(tree->root() && *tree->root() == 91);
    BOOST_TEST(std::ranges::distance(tree->roots()) == 1);
    BOOST_TEST(tree->update_leaf(1, 9).has_value());
    BOOST_TEST(tree->root() == nullptr);
    unsigned calls = 0;
    auto parent = [&](std::size_t, unsigned left, unsigned right) -> result<unsigned> {
        ++calls;
        return left + right;
    };
    BOOST_TEST(tree->recompute_dirty(parent).has_value());
    BOOST_TEST(calls == 4 && tree->root() && *tree->root() == 98);
    tree->clear();
    BOOST_TEST(tree->root() == nullptr && tree->size() == 27 && slots.back().value == 123);
}

void dense() {
    std::array<wi::dense_slot<unsigned>, 257> slots_for_counts{};
    for (std::size_t count = 1; count <= 128; ++count) {
        auto dense_table = fixed::bind(count, slots_for_counts);
        if (!BOOST_TEST(dense_table.has_value())) {
            return;
        }
        std::size_t visited = 0;
        for ([[maybe_unused]] auto const position : *dense_table) {
            ++visited;
        }
        BOOST_TEST(visited == dense_table->size());
    }
    layout_case<fixed>(15);
    layout_case<heap>(0);
    std::array<wi::dense_slot<unsigned>, 2> slots{};
    BOOST_TEST(fixed::bind(2, slots).error() == wi::error::insufficient_capacity);
    auto one = fixed::bind(1, slots);
    if (BOOST_TEST(one.has_value())) {
        check_range(*one);
    }
}

// TRE-006. Ordered append history keeps nodes after the current peaks move.
void mountains() {
    std::array<std::optional<unsigned>, 31> slots{};
    history tree(slots);
    check_range(tree);
    std::array<record, 13> inputs{};
    for (unsigned i = 0; i < 13; ++i) {
        inputs[i].id = i + 1;
    }
    if (!BOOST_TEST(tree.append_range(inputs, add{}, &record::id).has_value())) {
        return;
    }
    check_range(tree);
    BOOST_TEST(tree.size() == 23 && tree.leaf_count() == 13);
    BOOST_TEST(std::ranges::equal(tree.leaves(), inputs, {}, std::identity{}, &record::id));
    BOOST_TEST(std::ranges::equal(tree.roots(), std::array{36u, 42u, 13u}));
    auto const failed = [](std::uint64_t&&, unsigned, unsigned) -> result<unsigned> {
        return wi::error::conflict;
    };
    BOOST_TEST(tree.append(14u, failed).error() == wi::error::conflict);
    BOOST_TEST(!slots[23] && tree.size() == 23);
    BOOST_TEST(std::ranges::equal(tree, tree.nodes()));
    tree.clear();
    BOOST_TEST(tree.empty());
}

// TRE-007. The first erased key releases low slots before the second key disappears.
template <class Store>
void keyed_case(Store& arena) {
    using model = wi::basic_sparse_tree<unsigned, depth, parent_op, empty_op, wi::storage<Store>>;
    static_assert(std::same_as<model, wi::sparse_tree<unsigned, depth, empty_op, parent_op,
                                                      wi::sparse_storage<Store>>>);
    model tree(arena, zero{}, add{});
    std::array<typename model::frame_type, model::workspace_size> scratch{};
    if (!BOOST_TEST(tree.status().has_value())) {
        return;
    }
    check_range(tree);
    BOOST_TEST(tree.insert_or_assign({0}, 2, scratch).has_value());
    BOOST_TEST(tree.insert_or_assign({1}, 7, scratch).has_value());
    BOOST_TEST(tree.erase({0}, scratch).has_value());
    BOOST_TEST(tree.leaf_count() == 1 && tree.size() == 4);
    check_range(tree);
    BOOST_TEST(std::ranges::equal(tree, tree.nodes()));
    BOOST_TEST(tree.insert_or_assign({3}, 11, scratch).has_value());
    BOOST_TEST(tree.root() == result<unsigned>(18u));
    check_range(tree);
    tree.clear();
    check_range(tree);
}

// TRE-007. Observe every slot read through the external interface.
struct counting_arena {
    using value_type = unsigned;
    using index_type = std::uint16_t;
    bool bound{};
    unsigned reads{};
    std::array<wi::sparse_slot<unsigned, index_type>, 31> slots{};

    [[nodiscard]] std::size_t capacity() const noexcept { return slots.size(); }

    [[nodiscard]] bool valid() const noexcept { return !slots.empty(); }

    auto& links(std::size_t id) noexcept { return slots[id].children; }

    auto& value(std::size_t id) noexcept {
        ++reads;
        return slots[id].value;
    }
};

template <class Tree, class Frames>
void exercise_slots(Tree& tree, counting_arena& arena, Frames& scratch) {
    for (std::uint8_t key = 0; key < 16; ++key) {
        if (!BOOST_TEST(tree.insert_or_assign({key}, key + 1u, scratch).has_value())) {
            return;
        }
    }
    for (std::uint8_t key = 0; key < 16; ++key) {
        if (!BOOST_TEST(tree.erase({key}, scratch).has_value())) {
            return;
        }
        arena.reads = 0;
        auto const first = tree.begin();
        BOOST_TEST((first == tree.end()) == tree.empty());
        BOOST_TEST(arena.reads <= 1);
        BOOST_TEST(std::ranges::equal(tree, tree.nodes()));
    }
}

void sparse_begin() {
    using model = wi::basic_sparse_tree<unsigned, wi::sparse_depth<4>, empty_op, parent_op,
                                        wi::storage<counting_arena>>;
    counting_arena arena;
    model tree(arena, zero{}, add{});
    std::array<model::frame_type, model::workspace_size> scratch{};
    if (!BOOST_TEST(tree.status().has_value())) {
        return;
    }
    exercise_slots(tree, arena, scratch);
    exercise_slots(tree, arena, scratch);
}

void sparse() {
    sparse_begin();
    std::array<wi::sparse_slot<unsigned, std::uint16_t>, 8> records{};
    wi::sparse_aos<unsigned, std::uint16_t> rows(records);
    std::array<std::optional<unsigned>, 8> values{};
    std::array<std::array<std::uint32_t, 2>, 8> links{};
    wi::sparse_soa<unsigned, std::uint32_t> columns(values, links);
    keyed_case(rows);
    keyed_case(columns);
}

// TRE-008. An external table has its own layout and needs no inheritance.
struct external_table {
    using value_type = unsigned;
    unsigned count{};
    std::array<unsigned, 4> columns{};

    [[nodiscard]] unsigned leaf_count() const { return count; }

    [[nodiscard]] static unsigned leaf_capacity() { return 15; }

    [[nodiscard]] unsigned const* peak(std::size_t level) const {
        return level < 4 && (((count >> level) & 1u) != 0u) ? &columns[3 - level] : nullptr;
    }

    void publish(std::size_t level, unsigned value) noexcept {
        columns[3 - level] = value;
        ++count;
    }
};

static_assert(trees::appendable<external_table>);
static_assert(!trees::traversable<external_table>);

void external() {
    external_table table;
    const std::array input{record{1}, record{2}, record{3}, record{4}};
    BOOST_TEST(wi::append_range(table, input, add{}, &record::id).has_value());
    BOOST_TEST(table.columns[1] == 10);
}

// TRE-011. A final layout must never replace a store or vice versa.
void selection() {
    using order = wi::node_layout<wi::heap_layout>;
    using columns = wi::storage<wi::dense_soa<unsigned>>;
    using explicit_heap = wi::basic_tree<unsigned, all, order, columns>;
    using chosen = wi::make_tree<unsigned, columns, indexed, all, order>;
    using model = chosen::traits_type;
    static_assert(std::same_as<chosen::type, explicit_heap>);
    static_assert(
        std::same_as<explicit_heap,
                     wi::basic_dense_tree<unsigned, columns, wi::storage<wi::heap_storage>>>);
    static_assert(std::same_as<model::layout_type, wi::heap_layout>);
    static_assert(std::same_as<model::store_type, wi::dense_soa<unsigned>>);
    static_assert(std::same_as<model::layout_operations, trees::layout_traits<wi::heap_layout>>);
    static_assert(
        std::same_as<model::storage_operations, trees::storage_traits<wi::dense_soa<unsigned>>>);
    static_assert(std::same_as<wi::basic_dense_tree<unsigned, order, indexed>, fixed>);
    static_assert(
        std::same_as<
            wi::basic_dense_tree<unsigned, order, columns, wi::storage<wi::dense_aos<unsigned>>>,
            heap>);
    static_assert(!accepts<all, wi::node_layout<void>> && !accepts<columns>);
    static_assert(!accepts<wi::node_layout<wi::linked_layout>> && !accepts<order>);
    static_assert(!accepts<all, wi::storage<wi::dense_aos<long>>>);
    static_assert(!accepts<all, wi::storage<wi::heap_layout>, growing>);
    static_assert(!accepts<wi::topology<wi::binary_trie>, empty_op, parent_op, columns>);
    static_assert(!accepts<wi::topology<wi::binary_trie>, empty_op, parent_op, order>);
    static_assert(trees::topology_traits<wi::binary_topology>::carries(7u) == 3);
    static_assert(trees::topology_traits<wi::binary_topology>::carries(std::uint8_t{255}) == 8);
}

struct keyed_parent {
    bool* interrupt;

    result<unsigned> operator()(std::size_t height, unsigned left, unsigned right) const {
        if (height == 3 && *interrupt) {
            return wi::error::conflict;
        }
        return (left * 3) + right;
    }
};

template <class Tree, class Frames>
void check_reuse(Tree& tree, Frames& path) {
    BOOST_TEST(tree.root() == result<unsigned>(99u));
    std::array<unsigned, 3> proof{};
    BOOST_TEST(tree.prove({4}, proof) == result<bool>(true));
    BOOST_TEST(std::ranges::equal(proof, std::array{2u, 0u, 0u}));
    BOOST_TEST(tree.erase({0}, path).has_value());
    BOOST_TEST(tree.root() == result<unsigned>(45u));
    BOOST_TEST(tree.insert_or_assign({0}, 2, path).has_value());
    BOOST_TEST(tree.size() == 5 && tree.root() == result<unsigned>(99u));
    BOOST_TEST(tree.at({0}) == result<unsigned>(2u));
    BOOST_TEST(tree.at({4}) == result<unsigned>(5u));
    proof.fill(9u);
    BOOST_TEST(tree.prove({4}, proof) == result<bool>(true));
    BOOST_TEST(std::ranges::equal(proof, std::array{2u, 0u, 0u}));
}

template <class Store>
void replay_key(Store& arena) {
    using keyed = wi::basic_sparse_tree<unsigned, depth, empty_op, wi::sparse_parent<keyed_parent>,
                                        wi::node_layout<wi::linked_layout>, wi::storage<Store>>;
    using state = wi::tree_traits<keyed>;
    static_assert(std::same_as<typename state::store_type, Store>);
    static_assert(std::same_as<typename state::layout_type, wi::linked_layout>);
    static_assert(
        std::same_as<typename state::topology_operations, trees::topology_traits<wi::binary_trie>>);
    static_assert(state::storage_operations::absent ==
                  std::numeric_limits<typename Store::index_type>::max());
    static_assert(
        std::same_as<keyed, wi::basic_sparse_tree<
                                unsigned, depth, empty_op, wi::sparse_parent<keyed_parent>,
                                wi::storage<wi::sparse_aos<unsigned>>, wi::sparse_storage<Store>>>);
    bool interrupt = false;
    keyed tree(arena, zero{}, keyed_parent{&interrupt});
    std::array<typename keyed::frame_type, keyed::workspace_size> path{};
    if (!BOOST_TEST(tree.status().has_value()) ||
        !BOOST_TEST(tree.insert_or_assign({0}, 2, path).has_value())) {
        return;
    }
    auto const prior = tree.begin();
    std::array<unsigned, 4> saved{};
    if (!BOOST_TEST(tree.size() == saved.size())) {
        return;
    }
    std::ranges::copy(tree, saved.begin());
    interrupt = true;
    BOOST_TEST(tree.insert_or_assign({4}, 5, path).error() == wi::error::conflict);
    BOOST_TEST(tree.size() == 4);
    BOOST_TEST(tree.leaf_count() == 1);
    BOOST_TEST(*prior == 54);
    BOOST_TEST(tree.root() == result<unsigned>(54u));
    BOOST_TEST(tree.at({4}) == result<unsigned>(0u));
    BOOST_TEST(std::ranges::equal(tree, saved));
    interrupt = false;
    if (!BOOST_TEST(tree.insert_or_assign({4}, 5, path).has_value())) {
        return;
    }
    check_reuse(tree, path);
    check_range(tree);
}

// TRE-014. The same decisions and update journal work for three independent arenas.
void keyed_operations() {
    std::array<wi::sparse_slot<unsigned, std::uint16_t>, 5> records{};
    wi::sparse_aos<unsigned, std::uint16_t> rows(records);
    std::array<std::optional<unsigned>, 5> values{};
    std::array<std::array<std::uint64_t, 2>, 5> indices{};
    wi::sparse_soa<unsigned, std::uint64_t> columns(values, indices);
    counting_arena external_store;
    replay_key(rows);
    replay_key(columns);
    replay_key(external_store);
    BOOST_TEST(!external_store.bound);
    BOOST_TEST(std::ranges::none_of(values, [](auto const& slot) { return slot.has_value(); }));
}

void run_tests() {
    elements();
    selection();
    test_dense_operations();
    test_level_operations();
    keyed_operations();
    incremental();
    dense();
    mountains();
    sparse();
    external();
}
}  // namespace

int main() {
#ifdef WEBCPP_HAS_EXCEPTIONS
    try {
        run_tests();
    } catch (...) {
        BOOST_ERROR("unexpected exception in tree tests");
    }
#else
    run_tests();
#endif
    return boost::report_errors();
}
