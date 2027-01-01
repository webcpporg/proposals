// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/graph.hpp>

#include <boost/concept/assert.hpp>
#include <boost/core/lightweight_test.hpp>
#include <boost/graph/adjacency_list.hpp>
#include <boost/graph/breadth_first_search.hpp>
#include <boost/graph/depth_first_search.hpp>
#include <boost/graph/graph_concepts.hpp>
#include <boost/graph/topological_sort.hpp>
#include <boost/intrusive/bs_set_hook.hpp>
#include <boost/pending/queue.hpp>
#include <boost/property_map/property_map.hpp>

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <iterator>
#include <limits>
#include <ranges>
#include <utility>
#include <vector>

namespace {
namespace wi = webcpp::intrusive;
using index = wi::linked_graph;
using shape_view = decltype(wi::as_graph(std::declval<wi::perfect_tree const&>()));
BOOST_CONCEPT_ASSERT((boost::IncidenceGraphConcept<shape_view>));
BOOST_CONCEPT_ASSERT((boost::BidirectionalGraphConcept<index>));
BOOST_CONCEPT_ASSERT((boost::VertexListGraphConcept<index>));
static_assert(!std::movable<wi::graph_vertex>);
static_assert(!std::movable<wi::graph_edge>);
static_assert(!std::movable<index>);
static_assert(!boost::is_vertex_list_graph<shape_view>::value);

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
    void discover_vertex(Vertex vertex, Graph const&) const {
        state.reached.push_back(vertex);
    }

    template <class Edge, class Graph>
    void examine_edge(Edge edge, Graph const& graph) const {
        state.examined.push_back(id(edge, graph));
    }

    template <class Edge, class Graph>
    void tree_edge(Edge, Graph const&) const {
        ++state.tree_edges;
    }
};

template <class Graph, class Id>
events traverse(Graph const& graph, std::size_t start, Id id) {
    events state;
    std::array<boost::default_color_type, 7> colors{};
    auto map = boost::make_iterator_property_map(colors.begin(), boost::identity_property_map{});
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
    auto edge_10 = add_edge(0, 1, 10, graph).first;
    add_edge(0, 1, 11, graph);
    add_edge(1, 2, 12, graph);
    add_edge(1, 1, 13, graph);
    auto read_id = [](auto edge, auto const& current) { return current[edge]; };
    std::array<wi::graph_vertex, 3> entries, second;
    std::array<wi::graph_edge, 4> edges;
    auto edge_id = [&](auto edge, auto const&) {
        return 10U + static_cast<std::size_t>(edge - edges.data());
    };
    index owner, other;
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
    auto seen = traverse(owner, 0, edge_id);
    BOOST_TEST(seen == traverse(graph, 0, read_id));
    BOOST_TEST((seen == events{{0, 1, 2}, {10, 11, 12, 13}, 2}));
    auto incoming = in_edges(1, owner);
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
    BOOST_TEST(*out_edges(2, other).first == &edges[0]);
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
    wi::perfect_tree tree(4);
    auto view = wi::as_graph(tree);
    auto read = [](auto edge, auto const& graph) { return target(edge, graph); };
    auto seen = traverse(view, 3, read);
    BOOST_TEST((seen == events{{3, 1, 5, 0, 2, 4, 6}, {0, 1, 2, 4, 5, 6}, 6}));
    BOOST_TEST((traverse(view, 5, read) == events{{5, 4, 6}, {4, 6}, 2}));
    BOOST_TEST_EQ(out_degree(0, view), 0U);
    BOOST_TEST_EQ(out_degree(3, view), 2U);
}

// INT-005. Both the view and the returned pair are copied out of local scope.
struct item : boost::intrusive::bs_set_base_hook<> {
    item() = default;
    item(item const&) = delete;
    item& operator=(item const&) = delete;
};

auto neighbors(wi::linked_tree<item> const& tree) {
    auto graph = wi::as_graph(tree);
    return out_edges(tree.root(), graph);
}

void linked_incidence() {
    item a, b, c;
    wi::linked_tree<item> tree;
    BOOST_TEST(tree.link_root(a));
    BOOST_TEST(tree.link(a, wi::child_side::right, c));
    auto view = wi::as_graph(tree);
    BOOST_CONCEPT_ASSERT((boost::IncidenceGraphConcept<decltype(view)>));
    BOOST_TEST_EQ(out_degree(&a, view), 1U);
    BOOST_TEST(target(*neighbors(tree).first, view) == &c);
    BOOST_TEST(tree.link(a, wi::child_side::left, b));
    auto pair = neighbors(tree);
    auto copy = pair;
    BOOST_TEST(source(*pair.first, view) == &a);
    BOOST_TEST(target(*pair.first++, view) == &b);
    BOOST_TEST(target(*copy.first, view) == &b);
    BOOST_TEST(target(*pair.first++, view) == &c);
    BOOST_TEST(pair.first == pair.second);
}

struct dfs_visitor : boost::default_dfs_visitor {
    std::vector<std::size_t>& values;

    void discover_vertex(std::size_t vertex, index const&) const { values.push_back(vertex); }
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
    auto map = boost::make_iterator_property_map(colors.begin(), boost::identity_property_map{});
    std::vector<std::size_t> seen;
    boost::depth_first_search(graph, dfs_visitor{{}, seen}, map);
    BOOST_TEST((seen == std::vector<std::size_t>{0, 1, 3, 2}));
    seen.clear();
    boost::topological_sort(graph, std::back_inserter(seen), boost::color_map(map));
    std::ranges::reverse(seen);
    BOOST_TEST_EQ(seen.size(), 4U);
    for (auto const& edge : edges) {
        auto first = std::ranges::find(seen, source(&edge, graph));
        auto last = std::ranges::find(seen, target(&edge, graph));
        BOOST_TEST(first < last && last != seen.end());
    }
}
}  // namespace

int main() {
    parallel_edges();
    implicit_breadth_first();
    linked_incidence();
    diamond();
    return boost::report_errors();
}
