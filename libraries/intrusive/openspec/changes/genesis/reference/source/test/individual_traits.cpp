// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/algorithm/forest.hpp>
#include <webcpp/intrusive/cursor.hpp>
#include <webcpp/intrusive/graph.hpp>
#include <webcpp/intrusive/snapshot.hpp>
#include <webcpp/intrusive/tree.hpp>

#include "support/sequence_contract.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/graph/graph_traits.hpp>
#include <boost/intrusive/bs_set_hook.hpp>
#include <boost/intrusive/options.hpp>
#include <boost/system/result.hpp>
#include "support/checked_main.hpp"

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <ranges>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>

namespace {
namespace wi = webcpp::intrusive;
namespace wt = wi::trees;
namespace bi = boost::intrusive;
using boost::system::result;
using wi::error;
using slots = std::span<std::optional<unsigned>>;

// The first argument is a position for dense trees and histories, a height for paths.
struct combine {
    bool reject{};

    result<unsigned> operator()(std::uint64_t position, unsigned left, unsigned right) const {
        if (reject) {
            return error::conflict;
        }
        return (static_cast<unsigned>(position) * 100) + (10 * left) + right;
    }
};

struct sibling {
    result<unsigned> operator()(std::size_t height) const {
        return static_cast<unsigned>(height) + 1;
    }
};

struct rules {
    using value_type = unsigned;
    combine parent{};

    static result<unsigned> unpaired(std::size_t level, unsigned value) {
        return value + static_cast<unsigned>(level) + 1;
    }

    static result<unsigned> empty_root() { return 99u; }
};

using stream =
    wi::basic_incremental_tree<unsigned, wi::reduction<rules>, bi::size_type<std::uint8_t>>;
using path = wi::lsb_path<2>;
using rows = wi::compressed_sparse_aos<unsigned, 2, std::uint16_t>;
using columns = wi::compressed_sparse_soa<unsigned, 2, std::uint32_t>;
using periodic = wi::compressed_commitments<wi::patricia_paths, wi::checkpoint_interval<3>>;

namespace options {
struct base {};

static_assert(std::same_as<wi::reduction<rules>, wi::frontier_traits<rules>>);
static_assert(std::same_as<wi::frontier_traits<rules>::pack<base>::traits_type, rules>);
static_assert(std::same_as<wi::external_reduction<unsigned>::value_type, unsigned>);
static_assert(!wi::frontier_reduction<wi::external_reduction<unsigned>, unsigned>);
static_assert(wi::root_reduction<rules, unsigned> && !wi::frontier_reduction<rules, int>);
static_assert(std::same_as<wi::topology<wi::byte_trie>::pack<base>::topology_type, wi::byte_trie>);
static_assert(
    std::same_as<wi::materialization<periodic>::pack<base>::materialization_type, periodic>);
static_assert(
    std::same_as<wi::growth<wi::keyed_growth>::pack<base>::growth_type, wi::keyed_growth>);
static_assert(
    std::same_as<wi::node_layout<wi::lifted_layout>::pack<base>::layout_type, wi::lifted_layout>);
static_assert(std::same_as<wi::storage<rows>::pack<base>::storage_type, rows>);
static_assert(wi::sparse_depth<2>::value == 2 && wi::sparse_depth<2>::pack<base>::depth == 2);
static_assert(std::same_as<wi::sparse_bits<path>::pack<base>::path_type, path>);
static_assert(std::same_as<wi::sparse_empty<sibling>::pack<base>::empty_type, sibling>);
static_assert(std::same_as<wi::sparse_parent<combine>::pack<base>::parent_type, combine>);
static_assert(std::same_as<wi::sparse_storage<columns>::pack<base>::storage_type, columns>);
}  // namespace options

// ELM-008. Check each rejected call separately. A single requires-expression
// containing all the calls would still pass after just one deletion disappeared.
template <class T>
concept unique_owner = !std::is_copy_constructible_v<T> && !std::is_copy_assignable_v<T>;

template <class T>
consteval bool temporary_access() {
    static_assert(!requires { std::declval<T&&>().begin(); });
    static_assert(!requires { std::declval<T&&>().end(); });
    static_assert(!requires { std::declval<T&&>().cbegin(); });
    static_assert(!requires { std::declval<T&&>().cend(); });
    static_assert(!requires { std::declval<T&&>().rbegin(); });
    static_assert(!requires { std::declval<T&&>().rend(); });
    static_assert(!requires { std::declval<T&&>().crbegin(); });
    static_assert(!requires { std::declval<T&&>().crend(); });
    return true;
}

template <class T>
consteval bool borrowed_records() {
    static_assert(!requires { std::declval<T&&>().nodes(); });
    static_assert(!requires { std::declval<T&&>().leaves(); });
    static_assert(!requires { std::declval<T&&>().terminals(); });
    static_assert(!requires { std::declval<T&&>().peaks(); });
    static_assert(!requires { std::declval<T&&>().roots(); });
    return true;
}

template <class T>
consteval bool borrowed_keys() {
    using key = T::key_type;
    static_assert(requires(T& tree, key const& query) {
        tree.prefix_range(query);
        tree.common_prefixes(query);
    });
    static_assert(!requires(key const& query) { std::declval<T&&>().prefix_range(query); });
    static_assert(!requires(key const& query) { std::declval<T&&>().common_prefixes(query); });
    return true;
}

template <class Tree>
consteval bool borrowed_peaks() {
    using access = wi::frontier_access<Tree>;
    using buffer = std::remove_reference_t<decltype(access::access(std::declval<Tree&>()))>;
    static_assert(unique_owner<Tree> && unique_owner<buffer>);
    static_assert(!requires { access::access(std::declval<Tree&&>()); });
    static_assert(!requires { std::declval<Tree&&>().traits(); });
    static_assert(!requires { std::declval<Tree&&>().front(); });
    static_assert(!requires { std::declval<Tree&&>().back(); });
    return borrowed_records<Tree>();
}

template <class Tree>
consteval bool borrowed_links() {
    static_assert(unique_owner<Tree> && temporary_access<Tree>());
    static_assert(!requires { std::declval<Tree&&>().walk(wi::walk_order::preorder); });
    static_assert(!requires { std::declval<Tree&&>().get_value_traits(); });
    static_assert(
        !requires(Tree::const_reference item) { std::declval<Tree&&>().iterator_to(item); });
    return true;
}

static_assert(unique_owner<wi::graph_edge> && unique_owner<wi::graph_vertex>);
static_assert(unique_owner<wi::linked_graph> && unique_owner<wi::snapshot_pool<unsigned>>);
static_assert(unique_owner<wi::depth_first_cursor<unsigned>>);
static_assert(unique_owner<wi::sparse_aos<unsigned>>);
static_assert(borrowed_records<wi::forest_stump<unsigned>>());
static_assert(borrowed_peaks<stream>());

namespace descriptions {
struct capabilities {
    bool append{};
    bool nodes{};
    bool update{};
    bool keyed{};
    bool lookup{};
    bool insert{};
    bool erase{};
    bool traverse{};
    bool root{};
    bool operator==(capabilities const&) const = default;
};

template <class Tree, class Topology, class Materialization, class Growth, class Layout,
          class Store, class Storage, class Reduction = void, class Count = std::size_t>
consteval capabilities describe() {
    using info = wi::tree_traits<Tree>;
    static_assert(webcpp::test::sequence_contract<Tree>);
    static_assert(temporary_access<Tree>() && temporary_access<Tree const>());
    if constexpr (!std::same_as<Growth, wi::fixed_extent> &&
                  !std::same_as<Growth, wi::immutable_growth>) {
        static_assert(unique_owner<Tree> && borrowed_records<Tree>());
    }
    if constexpr (std::same_as<Layout, wi::compressed_layout> ||
                  std::same_as<Topology, wi::byte_trie>) {
        static_assert(borrowed_keys<Tree>());
    }
    static_assert(std::same_as<typename info::value_type, std::ranges::range_value_t<Tree>>);
    static_assert(std::same_as<typename info::stored_type, unsigned>);
    static_assert(std::same_as<typename Tree::stored_type, unsigned>);
    if constexpr (requires(Tree const& tree) { tree.rbegin(); }) {
        static_assert(webcpp::test::reverse_contract<Tree>);
    }
    static_assert(std::same_as<typename info::count_type, Count>);
    static_assert(std::same_as<typename info::topology_type, Topology>);
    static_assert(std::same_as<typename info::materialization_type, Materialization>);
    static_assert(std::same_as<typename info::growth_type, Growth>);
    static_assert(std::same_as<typename info::layout_type, Layout>);
    static_assert(std::same_as<typename info::store_type, Store>);
    static_assert(std::same_as<typename info::storage_type, Storage>);
    static_assert(std::same_as<typename info::reduction_type, Reduction>);
    static_assert(std::same_as<typename info::topology_operations, wt::topology_traits<Topology>>);
    static_assert(std::same_as<typename info::layout_operations, wt::layout_traits<Layout>>);
    static_assert(std::same_as<typename info::storage_operations, wt::storage_traits<Store>>);
    static_assert(std::same_as<typename info::materialization_operations,
                               wt::materialization_traits<Materialization, Layout>>);
    static_assert(
        std::same_as<typename info::growth_operations, wt::growth_traits<Growth, Layout>>);
    static_assert(std::same_as<typename info::traversal_operations,
                               wt::traversal_traits<Materialization, Layout>>);
    static_assert(std::same_as<typename info::reduction_operations, wt::reduction_traits<Layout>>);
    return {
        .append = info::supports_append,
        .nodes = info::retains_nodes,
        .update = info::supports_update,
        .keyed = info::supports_keys,
        .lookup = info::supports_lookup,
        .insert = info::supports_insert,
        .erase = info::supports_erase,
        .traverse = info::supports_traversal,
        .root = info::has_single_root,
    };
}

static_assert(describe<wi::basic_incremental_tree<unsigned>, wi::binary_topology, wi::subtree_roots,
                       wi::append_only, wi::level_layout, slots, wi::level_storage>() ==
              capabilities{.append = true, .traverse = true});
static_assert(describe<stream, wi::binary_topology, wi::subtree_roots, wi::append_only,
                       wi::level_layout, slots, wi::level_storage, rules, std::uint8_t>() ==
              capabilities{.append = true, .traverse = true, .root = true});
static_assert(describe<wi::basic_mmr<unsigned>, wi::binary_topology, wi::all_nodes, wi::append_only,
                       wi::postorder_layout, slots, wi::postorder_storage, void, std::uint64_t>() ==
              capabilities{.append = true, .nodes = true, .traverse = true});
constexpr capabilities fixed{.nodes = true, .update = true, .traverse = true, .root = true};
static_assert(
    describe<wi::basic_dense_tree<unsigned>, wi::binary_topology, wi::all_nodes, wi::fixed_extent,
             wi::inorder_layout, wi::dense_aos<unsigned>, wi::indexed_storage>() == fixed);
using heap = wi::dense_tree<unsigned, wi::heap_layout, wi::dense_soa<unsigned>>;
static_assert(describe<heap, wi::binary_topology, wi::all_nodes, wi::fixed_extent, wi::heap_layout,
                       wi::dense_soa<unsigned>, wi::heap_storage>() == fixed);
static_assert(describe<wi::dense_tree<unsigned>, wi::binary_topology, wi::all_nodes,
                       wi::fixed_extent, void, wi::dense_aos<unsigned>, void>() == fixed);

constexpr capabilities authenticated{
    .nodes = true,
    .keyed = true,
    .lookup = true,
    .insert = true,
    .erase = true,
    .traverse = true,
    .root = true,
};
using linked_store = wi::sparse_soa<unsigned, std::uint16_t>;
using linked = wi::basic_sparse_tree<unsigned, wi::sparse_depth<2>, wi::sparse_empty<sibling>,
                                     wi::sparse_parent<combine>, wi::storage<linked_store>>;
static_assert(describe<linked, wi::binary_trie, wi::occupied_paths, wi::keyed_growth,
                       wi::linked_layout, linked_store, linked_store, combine>() == authenticated);
template <class Order, class Store>
using compact =
    wi::basic_compressed_sparse_tree<unsigned, wi::sparse_depth<2>, wi::sparse_empty<sibling>,
                                     wi::sparse_parent<combine>, wi::materialization<Order>,
                                     wi::storage<Store>>;
using terminal = wi::compressed_commitments<>;
static_assert(describe<compact<terminal, rows>, wi::binary_trie, terminal, wi::keyed_growth,
                       wi::lifted_layout, rows, rows, combine>() == authenticated);
static_assert(describe<compact<periodic, columns>, wi::binary_trie, periodic, wi::keyed_growth,
                       wi::lifted_layout, columns, columns, combine>() == authenticated);

using radix_store = wi::radix_aos<unsigned, 1>;
static_assert(describe<wi::basic_radix_tree<unsigned, 1>, wi::binary_trie, wi::compressed_paths,
                       wi::keyed_growth, wi::compressed_layout, radix_store, radix_store>() ==
              capabilities{
                  .nodes = true,
                  .lookup = true,
                  .insert = true,
                  .erase = true,
                  .traverse = true,
              });
using linear = wi::bucket_arena<unsigned>;
using hashed = wi::bucket_arena<unsigned, std::uint32_t, wi::hash_bucket>;
using direct = wi::basic_hat_trie<unsigned, 3, wi::node_layout<wi::dense_byte_layout>>;
constexpr capabilities dictionary{.lookup = true, .insert = true, .erase = true, .traverse = true};
static_assert(describe<wi::basic_burst_trie<unsigned, 2>, wi::byte_trie, wi::bucketed_paths,
                       wi::burst_growth<2>, wi::bitmap_layout, linear, linear>() == dictionary);
static_assert(describe<direct, wi::byte_trie, wi::bucketed_paths, wi::burst_growth<3>,
                       wi::dense_byte_layout, hashed, hashed>() == dictionary);
static_assert(describe<wi::basic_succinct_trie_view<unsigned>, wi::byte_trie, wi::compact_nodes,
                       wi::immutable_growth, wi::louds_layout, wi::succinct_storage,
                       wi::succinct_storage>() == capabilities{.lookup = true, .traverse = true});

// These six specializations deliberately restrict their operations to transaction owners.
template <class Trait>
concept complete = requires { sizeof(Trait); };
static_assert(complete<wt::layout_traits<wi::linked_layout>>);
static_assert(complete<wt::materialization_traits<wi::occupied_paths, wi::linked_layout>>);
static_assert(complete<wt::growth_traits<wi::keyed_growth, wi::linked_layout>>);
static_assert(complete<wt::traversal_traits<wi::occupied_paths, wi::linked_layout>>);
static_assert(complete<wt::growth_traits<wi::keyed_growth, wi::lifted_layout>>);
static_assert(complete<wt::traversal_traits<terminal, wi::lifted_layout>>);
static_assert(complete<wt::traversal_traits<periodic, wi::lifted_layout>>);

static_assert(!complete<wt::topology_traits<wi::level_layout>>);
static_assert(!complete<wt::layout_traits<void>>);
static_assert(!complete<wt::storage_traits<std::span<unsigned>>>);
static_assert(!complete<wt::materialization_traits<wi::all_nodes, wi::linked_layout>>);
static_assert(!complete<wt::growth_traits<wi::fixed_extent, wi::level_layout>>);
static_assert(!complete<wt::traversal_traits<wi::occupied_paths, wi::heap_layout>>);
static_assert(!complete<wt::reduction_traits<wi::compressed_layout>>);
}  // namespace descriptions

namespace topology {
using binary = wt::topology_traits<wi::binary_topology>;
static_assert(binary::carries(0u) == 0 && binary::carries(11u) == 2);
using decisions = wt::topology_traits<wi::binary_trie>;
constexpr path::key_type key{1};
static_assert(decisions::right(path{}, key, 0) && !decisions::right(path{}, key, 1));
using bytes = wt::topology_traits<wi::byte_trie>;
constexpr std::string_view text{"a\0\xff", 3};
static_assert(bytes::symbol(text, 1) == 0 && bytes::symbol(text, 2) == 255);
}  // namespace topology

void optional_slots() {
    using access = wt::storage_traits<slots>;
    std::array<std::optional<unsigned>, 2> values{4u, 5u};
    access::put(values, 0, 0u);
    auto const* first = access::find(values, 0);
    BOOST_TEST(first && *first == 0u);
    access::clear(slots{values}.first(1));
    BOOST_TEST(!access::find(values, 0) && values[1] == 5u);
    BOOST_TEST(!access::find(values, 2));
}

void level_materialization() {
    using layout = wt::layout_traits<wi::level_layout>;
    static_assert(layout::usable_slots<std::uint8_t>(3) == 3);
    static_assert(layout::leaf_capacity<std::uint8_t>(3) == 7);
    using retained = wt::materialization_traits<wi::subtree_roots, wi::level_layout>;
    static_assert(retained::size(0u) == 0 && retained::size(11u) == 3);
    std::array<std::optional<unsigned>, 4> values{1u, 2u, std::nullopt, 8u};
    retained::publish(slots{values}, 2, 4u);
    BOOST_TEST(!values[0] && !values[1] && values[2] == 4u && values[3] == 8u);
}

// Fail after the first successful parent to observe any partial publication.
struct reject_second {
    unsigned& calls;

    result<unsigned> operator()(std::uint64_t position, unsigned left, unsigned right) const {
        ++calls;
        return combine{.reject = calls == 2}(position, left, right);
    }
};

template <class State, class Leaf, class Parent>
concept level_insertion = requires(State& state, Leaf leaf, Parent parent) {
    {
        wt::growth_traits<wi::append_only, wi::level_layout>::append(state, leaf, parent)
    } -> std::same_as<result<void>>;
};

static_assert(level_insertion<stream, unsigned, combine>);
static_assert(!level_insertion<stream const, unsigned, combine>);
static_assert(!level_insertion<stream, std::string_view, combine>);
static_assert(!level_insertion<stream, unsigned, sibling>);
static_assert(!level_insertion<wi::basic_mmr<unsigned>, unsigned, combine>);

// A carry from three leaves retires both lower peaks only after the second merge.
void level_growth() {
    using growth = wt::growth_traits<wi::append_only, wi::level_layout>;
    BOOST_TEST(growth::next_level(3u, 7u) == 2u);
    BOOST_TEST(growth::next_level(7u, 7u).error() == error::insufficient_capacity);
    BOOST_TEST(growth::next_level<std::uint8_t>(255, 255).error() == error::overflow);

    std::array<std::optional<unsigned>, 3> values{};
    stream state(values);
    auto const& parent = state.traits().parent;
    for (auto const leaf : {1u, 2u, 3u}) {
        if (!BOOST_TEST(growth::append(state, leaf, parent))) {
            return;
        }
    }
    BOOST_TEST(state.leaf_count() == 3 && values[0] == 3u && values[1] == 12u && !values[2]);
    auto const saved = values;
    unsigned calls = 0;
    auto& table = wi::frontier_access<stream>::access(state);
    BOOST_TEST(growth::append(table, 4u, reject_second{calls}).error() == error::conflict);
    BOOST_TEST(calls == 2 && state.leaf_count() == 3 && values == saved);
    BOOST_TEST(growth::append(table, 4u, parent));
    BOOST_TEST(state.leaf_count() == 4 && !values[0] && !values[1] && values[2] == 254u);

    struct checked : rules {
        static result<unsigned> leaf(unsigned value) {
            if (value == 0) {
                return error::missing_node;
            }
            return value + 1;
        }
    };

    std::array<std::optional<unsigned>, 1> single{};
    wi::basic_incremental_tree<unsigned, wi::reduction<checked>> bound(single);
    BOOST_TEST(growth::append(bound, 0u, parent).error() == error::missing_node);
    BOOST_TEST(bound.empty() && !single[0]);
    BOOST_TEST(growth::append(bound, 1u, parent));
    BOOST_TEST(growth::append(bound, 0u, parent).error() == error::insufficient_capacity);
    BOOST_TEST(bound.leaf_count() == 1 && single[0] == 2u);
}

namespace level_traversal {
using walk = wt::traversal_traits<wi::subtree_roots, wi::level_layout>;
// Thirteen leaves give peak heights 3, 2, 0 in input order.
static_assert(walk::first(0u) == -1 && walk::first(13u) == 3);
static_assert(walk::next(13u, 3) == 2 && walk::next(13u, 2) == 0 && walk::next(13u, 0) == -1);
static_assert(walk::previous(13u, -1) == 0 && walk::previous(13u, 0) == 2 &&
              walk::previous(13u, 2) == 3);
}  // namespace level_traversal

void frontier_access() {
    using access = wi::frontier_access<stream>;
    static_assert(std::same_as<wi::frontier_value_t<stream const&>, unsigned>);
    static_assert(std::same_as<wi::frontier_count_t<stream&>, std::uint8_t>);
    std::array<std::optional<unsigned>, 2> values{};
    stream state(values);
    auto& table = access::access(state);
    auto const& view = access::access(std::as_const(state));
    static_assert(std::same_as<decltype(access::access(std::as_const(state))), decltype(view)>);
    using identity = wi::frontier_access<std::remove_reference_t<decltype(table)>>;
    static_assert(std::same_as<decltype(identity::access(table)), decltype(table)>);
    static_assert(std::same_as<decltype(identity::access(view)), decltype(view)>);
    BOOST_TEST(&table == &view && &identity::access(table) == &table &&
               &identity::access(view) == &view);
    table.publish(0, 7u);
    BOOST_TEST(view.leaf_count() == 1 && state.leaf_count() == 1 && values[0] == 7u);
}

void level_reduction() {
    using reduction = wt::reduction_traits<wi::level_layout>;
    std::array<std::optional<unsigned>, 2> values{};
    for (bool const reject : {false, true}) {
        stream state(values, rules{.parent = {.reject = reject}});
        BOOST_TEST(reduction::fold(state) == 99u);
        auto& table = wi::frontier_access<stream>::access(state);
        table.publish(0, 1u);
        table.publish(1, 12u);
        table.publish(0, 3u);
        if (reject) {
            BOOST_TEST(reduction::fold(state).error() == error::conflict);
        } else {
            BOOST_TEST(reduction::fold(state) == 224u);
        }
        BOOST_TEST(values[0] == 3u && values[1] == 12u && state.leaf_count() == 3);
    }
}

void postorder_traversal() {
    using walk = wt::traversal_traits<wi::all_nodes, wi::postorder_layout>;
    std::array const records{1u, 2u, 212u, 3u};
    BOOST_TEST(std::ranges::empty(walk::leaves(records, 0)));
    BOOST_TEST(std::ranges::equal(walk::leaves(records, 3), std::array{1u, 2u, 3u}));
    auto peaks = walk::peaks(records, 3);
    auto peak = peaks.begin();
    if (!BOOST_TEST(peak != peaks.end())) {
        return;
    }
    auto const left = *peak;
    BOOST_TEST(left.at.height == 1 && left.at.offset == 0 && &left.value == &records[2]);
    ++peak;
    if (!BOOST_TEST(peak != peaks.end())) {
        return;
    }
    auto const right = *peak;
    BOOST_TEST(right.at.height == 0 && right.at.offset == 2 && &right.value == &records[3]);
    ++peak;
    BOOST_TEST(peak == peaks.end());
}

void postorder_reduction() {
    using reduction = wt::reduction_traits<wi::postorder_layout>;
    std::optional<unsigned> const left{1u};
    std::optional<unsigned> const right{2u};
    std::optional<unsigned> const missing{};
    BOOST_TEST(reduction::parent(2, left, right, combine{}) == 212u);
    BOOST_TEST(reduction::parent(2, missing, right, combine{}).error() == error::invalid_state);
    BOOST_TEST(reduction::parent(2, left, missing, combine{}).error() == error::invalid_state);
    BOOST_TEST(reduction::parent(2, left, right, combine{.reject = true}).error() ==
               error::conflict);
}

// A late failure discards the staged leaf and parent without changing either count.
void postorder_growth() {
    using growth = wt::growth_traits<wi::append_only, wi::postorder_layout>;
    std::array<std::optional<unsigned>, 7> values{1u, 2u, 212u, 3u};
    std::uint64_t leaves = 3;
    std::size_t nodes = 4;
    auto const saved = values;
    unsigned calls = 0;
    auto const failed = growth::append(slots{values}, nodes, leaves, 4u, reject_second{calls});
    BOOST_TEST(failed.error() == error::conflict);
    BOOST_TEST(calls == 2 && nodes == 4 && leaves == 3 && values == saved);
    if (!BOOST_TEST(growth::append(slots{values}, nodes, leaves, 4u, combine{}))) {
        return;
    }
    constexpr std::array<std::optional<unsigned>, 7> expected{1u, 2u, 212u, 3u, 4u, 534u, 3254u};
    BOOST_TEST(nodes == 7 && leaves == 4 && values == expected);
    BOOST_TEST(growth::append(slots{values}, nodes, leaves, 5u, combine{}).error() ==
               error::insufficient_capacity);
    BOOST_TEST(nodes == 7 && leaves == 4 && values == expected);
}

namespace dense_layout {
using inorder = wt::layout_traits<wi::inorder_layout>;
using heap = wt::layout_traits<wi::heap_layout>;
constexpr wi::perfect_tree shape(4);
static_assert(inorder::index_of(shape, 6) == 6 && inorder::position_of(shape, 0) == 0);
static_assert(!inorder::index_of(shape, 7) && !inorder::position_of(shape, 7));
static_assert(heap::index_of(shape, 6) == 6 && heap::position_of(shape, 2) == 5);
}  // namespace dense_layout

void dense_storage() {
    using access = wt::storage_traits<wi::dense_soa<unsigned>>;
    std::array<std::optional<unsigned>, 2> values{};
    std::array<bool, 1> flags{};
    BOOST_TEST(access::capacity({.values = values, .dirty_flags = flags}) == 0);
}

template <class Order>
void dense_materialization() {
    using retained = wt::materialization_traits<wi::all_nodes, Order>;
    std::array<wi::dense_slot<unsigned>, 2> records{};
    wi::dense_aos<unsigned> const store{.records = records};
    auto slot = wt::storage_traits<wi::dense_aos<unsigned>>::slot(store, 0);
    BOOST_TEST(!retained::read(slot));
    slot.dirty = true;
    retained::publish(slot, 0u);
    auto const* value = retained::read(slot);
    BOOST_TEST(value && *value == 0 && !records[0].dirty);
    slot.dirty = true;
    BOOST_TEST(!retained::read(slot) && records[0].value == 0u);
    records[1].value = 7u;
    retained::clear(store, 1);
    BOOST_TEST(!records[0].value && !records[0].dirty && records[1].value == 7u);
}

template <class Order>
void dense_traversal() {
    using walk = wt::traversal_traits<wi::all_nodes, Order>;
    constexpr wi::perfect_tree shape(4);
    static_assert(walk::size(3) == 6 && walk::contains(shape, 3, 5));
    static_assert(!walk::contains(shape, 3, 6) && !walk::contains(shape, 3, 7));
    auto const levels = walk::levels(shape, 3);
    BOOST_TEST(std::ranges::equal(levels | std::views::join, std::array{3u, 1u, 5u, 0u, 2u, 4u}));
}

template <class Order>
void dense_growth() {
    using growth = wt::growth_traits<wi::fixed_extent, Order>;
    wi::perfect_tree const shape(2);
    std::array<wi::dense_slot<unsigned>, 3> records{};
    auto const access = [&](std::size_t id) {
        return wt::storage_traits<wi::dense_aos<unsigned>>::slot({.records = records}, id);
    };
    BOOST_TEST(growth::assign(shape, access, 2, 9u).error() == error::invalid_parameters);
    BOOST_TEST(!records[1].dirty && !records[0].value && !records[2].value);
    BOOST_TEST(growth::assign(shape, access, 1, 2u));
    BOOST_TEST(records[1].dirty && records[2].value == 2u && !records[2].dirty);
    BOOST_TEST(growth::assign(shape, access, 0, 1u));
    BOOST_TEST(records[1].dirty && records[0].value == 1u && !records[0].dirty);
}

template <class Order>
void dense_reduction() {
    using reduction = wt::reduction_traits<Order>;
    wi::perfect_tree const shape(2);
    std::array<wi::dense_slot<unsigned>, 3> records{};
    auto const access = [&](std::size_t id) {
        return wt::storage_traits<wi::dense_aos<unsigned>>::slot({.records = records}, id);
    };
    combine const parent{};
    combine const fail{.reject = true};
    records[1].dirty = true;
    records[0].value = 1u;
    BOOST_TEST(reduction::recompute_dirty(shape, access, parent).error() == error::missing_node);
    records[2].value = 2u;
    BOOST_TEST(reduction::recompute_dirty(shape, access, fail).error() == error::conflict);
    BOOST_TEST(records[1].dirty && !records[1].value);
    BOOST_TEST(reduction::recompute_dirty(shape, access, parent));
    BOOST_TEST(!records[1].dirty && records[1].value == 112u);
    BOOST_TEST(reduction::recompute_dirty(shape, access, fail));
}

namespace sparse_storage {
using linked_rows = wt::storage_traits<wi::sparse_aos<unsigned, std::uint8_t>>;
using linked_columns = wt::storage_traits<wi::sparse_soa<unsigned, std::uint16_t>>;
static_assert(linked_rows::absent == UINT8_MAX && linked_columns::absent == UINT16_MAX);
static_assert(wt::storage_traits<rows>::absent == UINT16_MAX);
static_assert(wt::storage_traits<columns>::absent == UINT32_MAX);
}  // namespace sparse_storage

void linked_reduction() {
    using reduction = wt::reduction_traits<wi::linked_layout>;
    BOOST_TEST(reduction::parent(combine{}, 2, false, 1u, 2u) == 212u);
    BOOST_TEST(reduction::parent(combine{}, 2, true, 1u, 2u) == 221u);
    BOOST_TEST(reduction::parent(combine{.reject = true}, 2, true, 1u, 2u).error() ==
               error::conflict);
}

namespace lifted_materialization {
using layout = wt::layout_traits<wi::lifted_layout>;
constexpr rows::descriptor_type node{.depth = 2};
static_assert(layout::endpoint(node, 2) && !layout::endpoint(node, 1));
using terminal = wt::materialization_traits<wi::compressed_commitments<>, wi::lifted_layout>;
using patricia = wt::materialization_traits<periodic, wi::lifted_layout>;
static_assert(terminal::retain(false, true) && !terminal::retain(false, false));
static_assert(!patricia::retain(false, true) && patricia::retain(true, true));
static_assert(terminal::interval == 0 && !terminal::checkpoint(3));
static_assert(patricia::interval == 3 && !patricia::checkpoint(0));
static_assert(patricia::checkpoint(6) && !patricia::checkpoint(5));
}  // namespace lifted_materialization

void lifted_reduction() {
    using reduction = wt::reduction_traits<wi::lifted_layout>;
    path::key_type const key{1};
    // Start on the left at depth two (171), then join on the right (391).
    BOOST_TEST(reduction::lift<2>(7u, key, 2, 0, path{}, sibling{}, combine{}) == 391u);
    auto const fail = [](std::size_t) -> result<unsigned> { return error::missing_node; };
    BOOST_TEST(reduction::lift<2>(7u, key, 2, 0, path{}, fail, combine{}).error() ==
               error::missing_node);
    BOOST_TEST(
        reduction::lift<2>(7u, key, 2, 0, path{}, sibling{}, combine{.reject = true}).error() ==
        error::conflict);
}

void radix_storage() {
    using row_access = wt::storage_traits<wi::radix_aos<unsigned, 1>>;
    using column_access = wt::storage_traits<wi::radix_soa<unsigned, 1>>;
    std::array<wi::radix_slot<unsigned, 1>, 2> records{};
    std::array<wi::radix_key<1>, 2> prefixes{};
    std::array<std::array<std::size_t, 2>, 2> links{};
    std::array<unsigned*, 2> pointers{};
    auto const row = row_access::at({.slots = records}, 1);
    auto const column =
        column_access::at({.prefixes = prefixes, .links = links, .records = pointers}, 1);
    BOOST_TEST(&row.prefix == &records[1].prefix && &row.links == &records[1].links &&
               &row.record == &records[1].record);
    BOOST_TEST(&column.prefix == &prefixes[1] && &column.links == &links[1] &&
               &column.record == &pointers[1]);
}

namespace radix_edges {
using layout = wt::layout_traits<wi::compressed_layout>;
using retained = wt::materialization_traits<wi::compressed_paths, wi::compressed_layout>;
using growth = wt::growth_traits<wi::keyed_growth, wi::compressed_layout>;
using walk = wt::traversal_traits<wi::compressed_paths, wi::compressed_layout>;
constexpr unsigned absent = std::numeric_limits<unsigned>::max();
constexpr std::array both{1u, 2u};
constexpr std::array left{1u, absent};
constexpr std::array right{absent, 2u};
static_assert(&layout::child(both, false) == both.data() && &layout::child(both, true) == &both[1]);
static_assert(retained::leaf(std::array{absent, absent}) && !retained::leaf(left) &&
              !retained::leaf(right));
static_assert(growth::split_size(3, 3) == 1 && growth::split_size(2, 3) == 2);
static_assert(walk::extreme(both, false) == 1 && walk::extreme(both, true) == 2);
static_assert(walk::extreme(left, true) == 1 && walk::extreme(right, false) == 2);
}  // namespace radix_edges

namespace bucket_layout {
using bitmap = wt::layout_traits<wi::bitmap_layout>;
using direct = wt::layout_traits<wi::dense_byte_layout>;
constexpr wi::bucket_node<unsigned> node{
    .symbols = {1, 1, 0, std::uint64_t{1} << 63u},
    .count = 3,
    .first = 9,
    .branch = true,
};
static_assert(bitmap::offset(node, 0) == 9 && bitmap::offset(node, 64) == 10);
static_assert(bitmap::offset(node, 200) == 11 && bitmap::offset(node, 255) == 11);
static_assert(direct::offset(2, 0) == 512 && direct::offset(2, 255) == 767);
}  // namespace bucket_layout

void linear_and_ordered_storage() {
    using linear = wt::storage_traits<wi::bucket_arena<unsigned>>;
    using ordered =
        wt::storage_traits<wi::bucket_arena<unsigned, std::uint16_t, wi::ordered_bucket>>;
    unsigned const value = 1;
    using entry = wi::bucket_entry<unsigned>;
    entry const first{.key = "pa", .value = &value};
    entry const second{.key = "pc", .value = &value};
    std::array const entries{first, second, entry{}};
    BOOST_TEST(linear::locate(entries, 2, "pc", 1) == 1);
    BOOST_TEST(linear::locate(entries, 2, "pb", 1) == 2);
    BOOST_TEST(ordered::locate(entries, 2, "pc", 1) == 1);
    BOOST_TEST(ordered::locate(entries, 2, "pb", 1) == 1);
    BOOST_TEST(ordered::locate(entries, 2, "pd", 1) == 2);
}

void hash_storage() {
    using search = wt::storage_traits<descriptions::hashed>;
    unsigned const value = 1;
    std::array<wi::bucket_entry<unsigned>, 2> entries{};
    // Three suffixes must collide in two slots, independent of the platform hash.
    std::array<std::string_view, 2> first{};
    for (std::string_view const key : {"pa", "pb", "pc"}) {
        auto const slot = std::hash<std::string_view>{}(key.substr(1)) % entries.size();
        if (!first[slot].empty()) {
            entries[slot] = {.key = first[slot], .value = &value};
            BOOST_TEST(search::locate(entries, 1, first[slot], 1) == slot);
            BOOST_TEST(search::locate(entries, 1, key, 1) == 1 - slot);
            return;
        }
        first[slot] = key;
    }
    BOOST_ERROR("Expected a pair of colliding suffixes");
}

namespace louds {
// Keys aa and b produce breadth-first nodes root, a, b, aa. Each degree ends in zero.
constexpr std::array<std::uint64_t, 1> words{0b0001011};
constexpr wi::bit_vector_view degrees(words, 7);
using layout = wt::layout_traits<wi::louds_layout>;
using interval = std::pair<std::size_t, std::size_t>;
static_assert(layout::children(degrees, 0) == interval{1, 3});
static_assert(layout::children(degrees, 1) == interval{3, 4});
static_assert(layout::children(degrees, 2) == interval{4, 4});
static_assert(layout::parent(degrees, 2) == 0 && layout::parent(degrees, 3) == 1);

constexpr std::array<std::uint64_t, 1> terminal_words{0b1100};
constexpr wi::bit_vector_view flags(terminal_words, 4);
constexpr std::array<std::size_t, 2> ids{1, 0};
using storage = wt::storage_traits<wi::succinct_storage>;
static_assert(storage::record_id(flags, ids, 2) == 1 && storage::record_id(flags, ids, 3) == 0);
}  // namespace louds

struct record : bi::bs_set_base_hook<> {
    bi::bs_set_member_hook<> hook;
};

using base_tree = wi::linked_tree<record>;
static_assert(webcpp::test::sequence_contract<base_tree>);
using member_tree =
    wi::linked_tree<record, bi::member_hook<record, bi::bs_set_member_hook<>, &record::hook>>;

static_assert(borrowed_links<base_tree>() && borrowed_links<member_tree>());

template <class Tree>
void hook_traits() {
    using nodes = Tree::node_traits;
    static_assert(std::same_as<nodes, typename Tree::value_traits::node_traits>);
    record item;
    Tree tree;
    auto const& conversion = tree.get_value_traits();
    auto const node = conversion.to_node_ptr(item);
    BOOST_TEST(conversion.to_value_ptr(node) == &item);
    BOOST_TEST(conversion.to_value_ptr(conversion.to_node_ptr(std::as_const(item))) == &item);
    BOOST_TEST(nodes::get_parent(node) == nullptr);
    BOOST_TEST(tree.link_root(item));
    BOOST_TEST(nodes::get_parent(node) == node);
    BOOST_TEST(!nodes::get_left(node) && !nodes::get_right(node));
    tree.clear();
    BOOST_TEST(nodes::get_parent(node) == nullptr);
}

void graph_traits() {
    using graph = boost::graph_traits<wi::linked_graph>;
    using implicit =
        boost::graph_traits<decltype(wi::as_graph(std::declval<wi::perfect_tree const&>()))>;
    using hooked = boost::graph_traits<decltype(wi::as_graph(std::declval<base_tree const&>()))>;
    static_assert(std::same_as<graph::directed_category, boost::bidirectional_tag>);
    static_assert(std::same_as<graph::edge_descriptor, wi::graph_edge const*>);
    static_assert(std::same_as<implicit::directed_category, boost::directed_tag>);
    static_assert(std::same_as<implicit::vertex_descriptor, std::size_t>);
    static_assert(std::same_as<hooked::vertex_descriptor, record const*>);
    BOOST_TEST(graph::null_vertex() == std::numeric_limits<std::size_t>::max());
    BOOST_TEST(implicit::null_vertex() == std::numeric_limits<std::size_t>::max());
    BOOST_TEST(hooked::null_vertex() == nullptr);
}

static_assert(boost::system::is_error_code_enum<error>::value);

template <class Order>
void dense_cases() {
    dense_materialization<Order>();
    dense_traversal<Order>();
    dense_growth<Order>();
    dense_reduction<Order>();
}
}  // namespace

int main() {
    return webcpp::test::checked_main([] {
        optional_slots();
        level_materialization();
        level_growth();
        frontier_access();
        level_reduction();
        postorder_traversal();
        postorder_reduction();
        postorder_growth();
        dense_storage();
        dense_cases<wi::inorder_layout>();
        dense_cases<wi::heap_layout>();
        dense_cases<void>();
        linked_reduction();
        lifted_reduction();
        radix_storage();
        linear_and_ordered_storage();
        hash_storage();
        hook_traits<base_tree>();
        hook_traits<member_tree>();
        graph_traits();
    });
}
