// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/graph.hpp>

#include "support/iterator_laws.hpp"

#include <boost/concept/assert.hpp>
#include <boost/core/lightweight_test.hpp>
#include <boost/graph/adjacency_list.hpp>
#include <boost/graph/breadth_first_search.hpp>
#include <boost/graph/depth_first_search.hpp>
#include <boost/graph/graph_concepts.hpp>
#include <boost/graph/topological_sort.hpp>
#include <boost/intrusive/bs_set_hook.hpp>
#include <boost/iterator/iterator_categories.hpp>
#include <boost/pending/queue.hpp>
#include <boost/property_map/property_map.hpp>
#include "support/checked_main.hpp"

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <iterator>
#include <limits>
#include <ranges>
#include <type_traits>
#include <utility>
#include <vector>

namespace {
namespace wi = webcpp::intrusive;
using index = wi::linked_graph;
using shape_view = decltype(wi::as_graph(std::declval<wi::perfect_tree const&>()));
using shape_edge = shape_view::out_edge_iterator;
static_assert(std::forward_iterator<shape_edge>);
static_assert(std::same_as<std::iter_value_t<shape_edge>, shape_view::edge_descriptor>);
static_assert(std::same_as<std::iter_reference_t<shape_edge>, shape_view::edge_descriptor>);
static_assert(
    std::same_as<std::iterator_traits<shape_edge>::iterator_category, std::input_iterator_tag>);
BOOST_CONCEPT_ASSERT((boost::IncidenceGraphConcept<shape_view>));
BOOST_CONCEPT_ASSERT((boost::BidirectionalGraphConcept<index>));
BOOST_CONCEPT_ASSERT((boost::VertexListGraphConcept<index>));
static_assert(!std::movable<wi::graph_vertex>);
static_assert(!std::movable<wi::graph_edge>);
static_assert(!std::movable<index>);
template <class T>
concept fixed_record = !std::is_copy_constructible_v<T> && !std::is_copy_assignable_v<T>;
static_assert(fixed_record<wi::graph_vertex> && fixed_record<wi::graph_edge> &&
              fixed_record<index>);
static_assert(!boost::is_vertex_list_graph<shape_view>::value);

using vertex = index::vertex_iterator;
static_assert(std::random_access_iterator<vertex>);
// C++20 concepts and Boost traversal are independent of the legacy category.
static_assert(std::derived_from<boost::iterators::iterator_traversal<vertex>::type,
                                boost::random_access_traversal_tag>);
static_assert(
    std::derived_from<std::iterator_traits<vertex>::iterator_category, std::input_iterator_tag>);
static_assert(
    !std::derived_from<std::iterator_traits<vertex>::iterator_category, std::forward_iterator_tag>);
static_assert(std::same_as<std::iter_value_t<vertex>, index::vertex_descriptor>);
static_assert(std::same_as<std::iter_reference_t<vertex>, index::vertex_descriptor>);
static_assert(std::same_as<std::iterator_traits<vertex>::reference, index::vertex_descriptor>);
static_assert(std::same_as<std::iter_reference_t<vertex>, decltype(std::declval<vertex>()[0])>);
static_assert(!std::indirectly_writable<vertex, index::vertex_descriptor>);
template <class Iter>
concept incidence =
    std::bidirectional_iterator<Iter> &&
    std::same_as<std::iter_reference_t<Iter>, index::edge_descriptor> &&
    std::same_as<std::iter_value_t<Iter>, index::edge_descriptor> &&
    std::same_as<typename std::iterator_traits<Iter>::reference, index::edge_descriptor>;
static_assert(incidence<index::out_edge_iterator>);
static_assert(incidence<index::in_edge_iterator>);
static_assert(!std::bidirectional_iterator<shape_edge>);
static_assert(!std::random_access_iterator<index::in_edge_iterator>);
static_assert(!std::random_access_iterator<index::out_edge_iterator>);
template <class Tree>
concept projects_temporary = requires(Tree&& tree) { wi::as_graph(std::move(tree)); };
static_assert(!projects_temporary<wi::perfect_tree>);
static_assert(!std::constructible_from<shape_view, wi::perfect_tree&&>);

void vertex_positions(index const& graph) {
    auto const [first, last] = vertices(graph);
    webcpp::test::check_iterator_laws(std::ranges::subrange(first, last));
    webcpp::test::check_iterator_laws(std::ranges::subrange(first, first));
    webcpp::test::check_iterator_laws(std::ranges::subrange(first, first + 1));
    vertex cursor{};
    cursor = first;
    auto projected = cursor.operator->();
    BOOST_TEST(last - first == 3 && first - last == -3);
    BOOST_TEST(first < last && first <= last && last > first && last >= first);
    auto const prior = cursor++;
    BOOST_TEST(prior == first && *cursor == 1);
    BOOST_TEST(*projected == 0);
    auto const next = cursor--;
    BOOST_TEST(next == first + 1 && cursor == first);
    BOOST_TEST(++cursor == 1 + first);
    BOOST_TEST(--cursor == first);
    BOOST_TEST((cursor += 3) == last);
    BOOST_TEST(cursor[-1] == 2 && cursor[-3] == 0);
    BOOST_TEST((cursor -= 2) == last - 2);
    BOOST_TEST(*cursor == 1 && cursor != first);
    auto reverse = std::make_reverse_iterator(last);
    BOOST_TEST(*reverse++ == 2);
    BOOST_TEST(*reverse == 1 && reverse[1] == 0);
    BOOST_TEST(reverse.base() == first + 2);
}

template <incidence Iter>
void edge_positions(Iter first, Iter last, index::edge_descriptor left,
                    index::edge_descriptor right) {
    webcpp::test::check_iterator_laws(std::ranges::subrange(first, last));
    webcpp::test::check_iterator_laws(std::ranges::subrange(first, first));
    webcpp::test::check_iterator_laws(std::ranges::subrange(first, std::next(first)));
    Iter current{};
    current = first;
    auto const saved = *current;
    auto projected = current.operator->();
    BOOST_TEST(current++ == first);
    BOOST_TEST(*projected == left);
    BOOST_TEST(*first == saved && saved == left);
    BOOST_TEST(current != first);
    BOOST_TEST(current-- == std::next(first));
    BOOST_TEST(current == first);
    BOOST_TEST(*--last == right);
    BOOST_TEST(*last++ == right);
    auto reverse = std::make_reverse_iterator(last);
    BOOST_TEST(*reverse++ == right);
    // Only the ranges concept advertises bidirectional traversal for by-value descriptors.
    BOOST_TEST(reverse.base() == std::ranges::prev(last));
    BOOST_TEST(++current == std::next(first));
}

// ELM-005. Descriptors must outlive an increment and a temporary reverse cursor.
void projections(index const& graph, std::array<wi::graph_edge, 4> const& edges) {
    vertex_positions(graph);
    auto [first, last] = vertices(graph);
    auto const& saved = *first;
    auto const copy = first;
    ++first;
    BOOST_TEST(saved == 0 && *copy == 0 && *first == 1 && first[1] == 2);
    BOOST_TEST(std::ranges::equal(std::ranges::subrange(copy, last) | std::views::reverse,
                                  std::array{2u, 1u, 0u}));
    auto [out_first, out_last] = out_edges(0, graph);
    edge_positions(out_first, out_last, edges.data(), &edges[1]);
    BOOST_TEST(std::ranges::equal(std::ranges::subrange(out_first, out_last) | std::views::reverse,
                                  std::array{&edges[1], edges.data()}));
    auto [in_first, in_last] = in_edges(1, graph);
    edge_positions(in_first, in_last, edges.data(), &edges[3]);
    BOOST_TEST(std::ranges::equal(std::ranges::subrange(in_first, in_last) | std::views::reverse,
                                  std::array{&edges[3], &edges[1], edges.data()}));
}

void binding_lifetime() {
    std::array<wi::graph_vertex, 2> records;
    wi::graph_edge loop;
    wi::graph_edge sibling;
    {
        index graph;
        BOOST_TEST(graph.bind({}));
        BOOST_TEST(graph.bind(records).error() == wi::error::invalid_state);
        auto const empty = vertices(graph);
        BOOST_TEST(empty.first == empty.second);
        graph.reset();
        BOOST_TEST(graph.bind(records));
        BOOST_TEST(graph.connect(0, 2, loop).error() == wi::error::invalid_parameters);
        BOOST_TEST(graph.connect(1, 1, loop));
        auto const saved = out_edges(1, graph).first;
        BOOST_TEST(graph.connect(1, 0, sibling));
        BOOST_TEST(*saved == &loop && *std::next(saved) == &sibling);
        BOOST_TEST(graph.disconnect(sibling));
        BOOST_TEST(*saved == &loop && std::next(saved) == out_edges(1, graph).second);
        BOOST_TEST(loop.from() == 1 && loop.to() == 1 && degree(1, graph) == 2);
    }
    index rebound;
    BOOST_TEST(rebound.bind(records));
    BOOST_TEST(rebound.connect(0, 1, loop));
    BOOST_TEST(loop.from() == 0 && loop.to() == 1);
    auto const bound = vertices(rebound);
    rebound.clear();
    BOOST_TEST(*bound.first == 0 && bound.second == vertices(rebound).second);
    BOOST_TEST(rebound.disconnect(loop).error() == wi::error::wrong_owner);
}

struct events {
    std::vector<std::size_t> reached;
    std::vector<std::size_t> examined;
    std::size_t tree_edges = 0;
    bool operator==(events const&) const = default;
};

template <class EdgeId>
struct visitor : boost::default_bfs_visitor {
    events& state;
    EdgeId id;

    template <class Vertex, class Graph>
    void discover_vertex(Vertex vertex, Graph const& /*graph*/) const {
        state.reached.push_back(vertex);
    }

    template <class Edge, class Graph>
    void examine_edge(Edge edge, Graph const& graph) const {
        state.examined.push_back(id(edge, graph));
    }

    template <class Edge, class Graph>
    void tree_edge(Edge /*edge*/, Graph const& /*graph*/) const {
        ++state.tree_edges;
    }
};

template <class Graph, class Id>
events traverse(Graph const& graph, std::size_t start, Id id) {
    events state;
    std::array<boost::default_color_type, 7> colors{};
    auto const map =
        boost::make_iterator_property_map(colors.begin(), boost::identity_property_map{});
    boost::queue<std::size_t> queue;
    boost::breadth_first_visit(graph, start, queue, visitor<Id>{{}, state, id}, map);
    BOOST_TEST_EQ(std::ranges::count(colors, boost::black_color),
                  static_cast<std::ptrdiff_t>(state.reached.size()));
    std::ranges::sort(state.examined);
    return state;
}

// INT-001..004 (external and control), TOP-BGL-009..010 and INT-009.
void parallel_edges() {
    using control = boost::adjacency_list<boost::vecS, boost::vecS, boost::bidirectionalS,
                                          boost::no_property, std::size_t>;
    control graph(3);
    auto const edge_10 = add_edge(0, 1, 10, graph).first;
    add_edge(0, 1, 11, graph);
    add_edge(1, 2, 12, graph);
    add_edge(1, 1, 13, graph);
    auto const read_id = [](auto edge, auto const& current) { return current[edge]; };
    std::array<wi::graph_vertex, 3> entries;
    std::array<wi::graph_vertex, 3> second;
    std::array<wi::graph_edge, 4> edges;
    auto const edge_id = [&](auto edge, auto const&) {
        return 10U + static_cast<std::size_t>(edge - edges.data());
    };
    index owner;
    index other;
    BOOST_TEST(owner.bind(entries));
    BOOST_TEST(!other.bind(entries));
    BOOST_TEST(other.bind(second));
    BOOST_TEST(!owner.bind(second));
    BOOST_TEST(owner.connect(0, 1, edges[0]));
    BOOST_TEST(owner.connect(0, 1, edges[1]));
    BOOST_TEST(owner.connect(1, 2, edges[2]));
    BOOST_TEST(owner.connect(1, 1, edges[3]));
    BOOST_TEST(other.connect(0, 1, edges[0]).error() == wi::error::already_linked);
    BOOST_TEST(other.disconnect(edges[0]).error() == wi::error::wrong_owner);
    BOOST_TEST_EQ(out_degree(0, owner), 2U);
    BOOST_TEST_EQ(in_degree(1, owner), 3U);
    BOOST_TEST_EQ(degree(1, owner), 5U);
    BOOST_TEST_EQ(num_vertices(owner), 3U);
    BOOST_TEST_EQ(owner.size(), 4U);
    projections(owner, edges);
    auto seen = traverse(owner, 0, edge_id);
    BOOST_TEST(seen == traverse(graph, 0, read_id));
    BOOST_TEST((seen == events{{0, 1, 2}, {10, 11, 12, 13}, 2}));
    auto const incoming = in_edges(1, owner);
    BOOST_TEST(*incoming.first == &edges.front());
    BOOST_TEST_EQ(source(*incoming.first, owner), 0U);
    BOOST_TEST_EQ(target(*incoming.first, owner), 1U);
    remove_edge(edge_10, graph);
    BOOST_TEST(owner.disconnect(edges[0]));
    BOOST_TEST(!owner.disconnect(edges[0]));
    BOOST_TEST_EQ(out_degree(0, owner), 1U);
    BOOST_TEST_EQ(in_degree(1, owner), 2U);
    BOOST_TEST_EQ(out_degree(0, owner), out_degree(0, graph));
    BOOST_TEST_EQ(in_degree(1, owner), in_degree(1, graph));
    seen = traverse(owner, 0, edge_id);
    BOOST_TEST(seen == traverse(graph, 0, read_id));
    BOOST_TEST((seen == events{{0, 1, 2}, {11, 12, 13}, 2}));
    BOOST_TEST(!owner.connect(3, 0, edges[0]));
    BOOST_TEST(other.connect(2, 0, edges[0]));
    BOOST_TEST(*out_edges(2, other).first == edges.data());
    BOOST_TEST_EQ(owner.size(), 3U);
    BOOST_TEST(owner.disconnect(edges[3]));
    BOOST_TEST_EQ(in_degree(1, owner), 1U);
    BOOST_TEST_EQ(out_degree(1, owner), 1U);
    BOOST_TEST_EQ(owner.size(), 2U);
    owner.clear();
    BOOST_TEST(owner.empty());
    BOOST_TEST_EQ(num_vertices(owner), 3U);
    BOOST_TEST_EQ(in_degree(1, owner), 0U);
    owner.reset();
    BOOST_TEST_EQ(num_vertices(owner), 0U);
    other.reset();
    BOOST_TEST(other.bind(entries));
    BOOST_TEST(other.connect(1, 0, edges[0]));
    BOOST_TEST_EQ(index::null_vertex(), std::numeric_limits<std::size_t>::max());
}

// TOP-BGL-001, TOP-BGL-005. Local implicit MLS incidence without global iteration.
void implicit_breadth_first() {
    BOOST_TEST_EQ(shape_view::null_vertex(), std::numeric_limits<std::size_t>::max());
    BOOST_TEST(shape_edge{} == shape_edge{});
    wi::perfect_tree const tree(4);
    auto const view = wi::as_graph(tree);
    auto const read = [](auto edge, auto const& graph) { return target(edge, graph); };
    auto const seen = traverse(view, 3, read);
    BOOST_TEST((seen == events{{3, 1, 5, 0, 2, 4, 6}, {0, 1, 2, 4, 5, 6}, 6}));
    BOOST_TEST((traverse(view, 5, read) == events{{5, 4, 6}, {4, 6}, 2}));
    BOOST_TEST_EQ(out_degree(0, view), 0U);
    BOOST_TEST_EQ(out_degree(3, view), 2U);
    auto edges = out_edges(3, view);
    auto independent = out_edges(3, wi::as_graph(tree)).first;
    BOOST_TEST(independent == edges.first);
    BOOST_TEST(independent != out_edges(1, view).first);
    auto saved_edge = independent.operator->();
    BOOST_TEST(independent->first == 3U);
    BOOST_TEST(source(*independent, view) == 3);
    BOOST_TEST(++independent != edges.first);
    BOOST_TEST(independent->second == 5U);
    BOOST_TEST(saved_edge->second == 1U);
    BOOST_TEST_EQ(std::ranges::distance(edges.first, edges.second), 2);
    BOOST_TEST_EQ(target(*edges.first++, view), 1U);
    BOOST_TEST_EQ(target(*edges.first, view), 5U);
}

// INT-005. Both the view and the returned pair are copied out of local scope.
struct item : boost::intrusive::bs_set_base_hook<> {
    item() = default;
    item(item const&) = delete;
    item& operator=(item const&) = delete;
};

auto neighbors(wi::linked_tree<item> const& tree) {
    auto const graph = wi::as_graph(tree);
    return out_edges(tree.root(), graph);
}

void linked_incidence() {
    item a;
    item b;
    item c;
    wi::linked_tree<item> tree;
    BOOST_TEST(tree.link_root(a));
    BOOST_TEST(tree.link(a, wi::child_side::right, c));
    auto const view = wi::as_graph(tree);
    static_assert(!projects_temporary<decltype(tree)>);
    static_assert(!std::constructible_from<decltype(view), decltype(tree)&&>);
    BOOST_TEST(decltype(view)::null_vertex() == nullptr);
    BOOST_TEST(out_degree(&c, view) == 0);
    BOOST_CONCEPT_ASSERT((boost::IncidenceGraphConcept<decltype(view)>));
    BOOST_TEST_EQ(out_degree(&a, view), 1U);
    BOOST_TEST(target(*neighbors(tree).first, view) == &c);
    BOOST_TEST(tree.link(a, wi::child_side::left, b));
    auto pair = neighbors(tree);
    static_assert(std::forward_iterator<decltype(pair.first)>);
    static_assert(std::same_as<std::iter_reference_t<decltype(pair.first)>,
                               std::pair<item const*, item const*>>);
    auto const copy = pair;
    BOOST_TEST(source(*pair.first, view) == &a);
    BOOST_TEST(target(*pair.first++, view) == &b);
    BOOST_TEST(target(*copy.first, view) == &b);
    BOOST_TEST(target(*pair.first++, view) == &c);
    BOOST_TEST(pair.first == pair.second);
}

struct dfs_visitor : boost::default_dfs_visitor {
    std::vector<std::size_t>& values;

    void discover_vertex(std::size_t vertex, index const& /*graph*/) const {
        values.push_back(vertex);
    }
};

// TOP-BGL-002. The fixed edge set is a DAG by construction.
void diamond() {
    std::array<wi::graph_vertex, 4> vertices;
    std::array<wi::graph_edge, 4> edges;
    index graph;
    BOOST_TEST(graph.bind(vertices));
    BOOST_TEST(graph.connect(0, 1, edges[0]));
    BOOST_TEST(graph.connect(0, 2, edges[1]));
    BOOST_TEST(graph.connect(1, 3, edges[2]));
    BOOST_TEST(graph.connect(2, 3, edges[3]));
    std::array<boost::default_color_type, 4> colors{};
    auto const map =
        boost::make_iterator_property_map(colors.begin(), boost::identity_property_map{});
    std::vector<std::size_t> seen;
    boost::depth_first_search(graph, dfs_visitor{{}, seen}, map);
    BOOST_TEST((seen == std::vector<std::size_t>{0, 1, 3, 2}));
    seen.clear();
    boost::topological_sort(graph, std::back_inserter(seen), boost::color_map(map));
    std::ranges::reverse(seen);
    BOOST_TEST_EQ(seen.size(), 4U);
    for (auto const& edge : edges) {
        auto const first = std::ranges::find(seen, source(&edge, graph));
        auto const last = std::ranges::find(seen, target(&edge, graph));
        BOOST_TEST(first < last && last != seen.end());
    }
}

constexpr bool arithmetic_limits() {
    auto const limit = std::numeric_limits<std::size_t>::max() / 2;
    using wi::detail::connection_error;
    return !connection_error(1, 0, 0, false, limit - 1) &&
           connection_error(1, 0, 0, false, limit) == wi::error::overflow &&
           connection_error(1, 0, 0, true, limit) == wi::error::already_linked &&
           connection_error(1, 0, 1, true, limit) == wi::error::invalid_parameters;
}

static_assert(arithmetic_limits());

void run_tests() {
    binding_lifetime();
    BOOST_TEST(arithmetic_limits());
    parallel_edges();
    implicit_breadth_first();
    linked_incidence();
    diamond();
}
}  // namespace

int main() {
    return webcpp::test::checked_main(run_tests);
}
