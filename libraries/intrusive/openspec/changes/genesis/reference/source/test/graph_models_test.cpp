// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/graph.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/graph/adjacency_list.hpp>
#include <boost/graph/breadth_first_search.hpp>
#include <boost/graph/compressed_sparse_row_graph.hpp>
#include <boost/graph/filtered_graph.hpp>
#include <boost/graph/reverse_graph.hpp>
#include <boost/graph/subgraph.hpp>
#include <boost/intrusive/bs_set_hook.hpp>
#include <boost/pending/queue.hpp>
#include <boost/property_map/property_map.hpp>
#include <boost/system/result.hpp>

#include <algorithm>
#include <array>
#include <compare>
#include <cstddef>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <ranges>
#include <type_traits>
#include <utility>
#include <vector>

namespace {
namespace client {
struct links {
    std::array<std::size_t, 3> targets{1, 1, 2};
    links() = default;
    links(links const&) = delete;
};

auto out_edges(std::size_t vertex, links const& graph) {
    return std::pair{vertex == 0 ? graph.targets.begin() : graph.targets.end(),
                     graph.targets.end()};
}

std::size_t target(std::size_t vertex, links const& /*graph*/) {
    return vertex;
}

struct name {
    char label;
    auto operator<=>(name const&) const = default;
};

struct named_links {
    std::array<name, 2> targets{{{'b'}, {'c'}}};
};

auto out_edges(name vertex, named_links const& graph) {
    return std::pair{vertex.label == 'a' ? graph.targets.begin() : graph.targets.end(),
                     graph.targets.end()};
}

name target(name vertex, named_links const& /*graph*/) {
    return vertex;
}

static_assert(!std::is_convertible_v<name, std::size_t>);
static_assert(!std::is_default_constructible_v<std::hash<name>>);
}  // namespace client

namespace wi = webcpp::intrusive;
template <class Graph>
concept supports_visit = requires(Graph const& graph) {
    wi::for_each_out_edge(graph, std::size_t{},
                          [](auto, auto) -> boost::system::result<void> { return {}; });
};
static_assert(supports_visit<client::links>);
static_assert(!supports_visit<std::array<std::pair<int, int>, 2>>);

template <class Graph, class Vertex, class Id>
auto targets(Graph const& graph, Vertex start, Id id) {
    std::vector<std::size_t> seen;
    auto const result =
        wi::for_each_out_edge(graph, start, [&](auto, auto to) -> boost::system::result<void> {
            seen.push_back(id(to));
            return {};
        });
    BOOST_TEST(result);
    std::ranges::sort(seen);
    return seen;
}

// TOP-BGL-003..004, TOP-BGL-010. A local source has no BGL base class or global index.
void projections() {
    client::named_links const named;
    std::map<client::name, std::size_t> numbers{{{'b'}, 27}, {{'c'}, 12}};
    boost::associative_property_map number_map(numbers);
    auto const found =
        targets(named, client::name{'a'}, [&](client::name key) { return get(number_map, key); });
    BOOST_TEST((found == std::vector<std::size_t>{12, 27}));
    using dense = boost::adjacency_list<>;
    using sparse = boost::adjacency_list<boost::listS, boost::listS, boost::directedS>;
    using descriptor = boost::graph_traits<sparse>::vertex_descriptor;
    dense graph(3);
    sparse other;
    std::map<descriptor, std::size_t> ids;
    boost::associative_property_map id_map(ids);
    std::array<descriptor, 3> names{};
    for (std::size_t i = 0; i < names.size(); ++i) {
        names[i] = add_vertex(other);
        put(id_map, names[i], i);
    }
    std::array<std::pair<std::size_t, std::size_t>, 4> arcs{{{0, 1}, {0, 1}, {0, 2}, {1, 2}}};
    for (auto [from, to] : arcs) {
        add_edge(from, to, graph);
        add_edge(names[from], names[to], other);
    }
    boost::compressed_sparse_row_graph<> const compact(boost::edges_are_sorted, arcs.begin(),
                                                       arcs.end(), 3);
    auto const identity = [](auto vertex) { return vertex; };
    auto const map = [&](auto vertex) { return get(id_map, vertex); };
    for (std::size_t i = 0; i < 3; ++i) {
        auto const expected = targets(graph, i, identity);
        BOOST_TEST(expected == targets(other, names[i], map));
        BOOST_TEST(expected == targets(compact, i, identity));
    }
    client::links const local;
    BOOST_TEST((targets(local, 0, identity) == std::vector<std::size_t>{1, 1, 2}));
    BOOST_TEST(targets(local, 0, identity) == targets(compact, std::size_t{}, identity));
    std::size_t visits = 0;
    auto const failed =
        wi::for_each_out_edge(local, 0, [&](auto, auto) -> boost::system::result<void> {
            ++visits;
            if (visits == 2) {
                return wi::error::invalid_state;
            }
            return {};
        });
    BOOST_TEST(!failed && failed.error() == wi::error::invalid_state);
    BOOST_TEST_EQ(visits, 2U);
}

// TOP-BGL-006..007. Preserve the original domain including gaps in a filtered traversal.
void filters() {
    using graph_type = boost::adjacency_list<boost::vecS, boost::vecS, boost::bidirectionalS,
                                             boost::no_property, std::size_t>;
    graph_type graph(5);
    auto const edge = add_edge(0, 2, 17, graph).first;
    add_edge(2, 4, 18, graph);
    add_edge(2, 3, 19, graph);
    auto const even = [](std::size_t vertex) { return vertex % 2 == 0; };
    auto const view = boost::make_filtered_graph(graph, boost::keep_all{}, even);
    auto const visible = vertices(view);
    BOOST_TEST_EQ(num_vertices(view), 5U);
    BOOST_TEST_EQ(std::distance(visible.first, visible.second), 3);
    std::array<boost::default_color_type, 5> colors{};
    auto const map =
        boost::make_iterator_property_map(colors.begin(), boost::identity_property_map{});
    boost::queue<std::size_t> queue;
    boost::breadth_first_visit(view, 0, queue, boost::default_bfs_visitor{}, map);
    BOOST_TEST(colors[0] == boost::black_color && colors[2] == boost::black_color &&
               colors[4] == boost::black_color);
    BOOST_TEST(colors[1] == boost::white_color && colors[3] == boost::white_color);
    auto const identity = [](auto vertex) { return vertex; };
    BOOST_TEST((targets(view, 2, identity) == std::vector<std::size_t>{4}));
    auto rev = boost::make_reverse_graph(graph);
    BOOST_TEST((targets(rev, 2, identity) == std::vector<std::size_t>{0}));
    auto twice = boost::make_reverse_graph(rev);
    auto const restored = *out_edges(0, twice).first;
    BOOST_TEST_EQ(source(restored, twice), 0U);
    BOOST_TEST_EQ(target(restored, twice), 2U);
    BOOST_TEST_EQ(twice[restored], graph[edge]);
    BOOST_TEST(get(boost::edge_underlying, rev, get(boost::edge_underlying, twice, restored)) ==
               edge);
}

// TOP-BGL-008. Round-trip a renumbered induced graph.
void induced() {
    using base =
        boost::adjacency_list<boost::vecS, boost::vecS, boost::directedS, boost::no_property,
                              boost::property<boost::edge_index_t, std::size_t>>;
    boost::subgraph<base> graph(5);
    add_edge(1, 3, graph);
    add_edge(1, 4, graph);
    auto& sub = graph.create_subgraph();
    add_vertex(1, sub);
    add_vertex(4, sub);
    BOOST_TEST_EQ(sub.local_to_global(0), 1U);
    BOOST_TEST_EQ(sub.global_to_local(4), 1U);
    BOOST_TEST(!sub.find_vertex(3).second);
    auto const seen = targets(sub, 0, [&](auto vertex) { return sub.local_to_global(vertex); });
    BOOST_TEST((seen == std::vector<std::size_t>{4}));
}

// TOP-APP-010, TOP-CON-002..004 and TOP-STL-005..006, TOP-STL-010.
struct directory : boost::intrusive::bs_set_base_hook<> {
    std::unique_ptr<std::size_t> bytes;

    explicit directory(std::size_t size) : bytes(std::make_unique<std::size_t>(size)) {}
};
template <class Graph, class Vertex>
concept incoming = requires(Graph const& graph, Vertex id) { in_edges(id, graph); };
static_assert(!incoming<client::links, std::size_t>);
static_assert(incoming<wi::linked_graph, std::size_t>);
static_assert(std::movable<directory> && !std::copy_constructible<directory> &&
              !std::default_initializable<directory>);
using directory_tree = wi::linked_tree<directory>;
using order_range = decltype(std::declval<directory_tree const&>().walk(wi::walk_order::postorder));
static_assert(std::ranges::borrowed_range<order_range>);
static_assert(std::same_as<std::ranges::range_reference_t<order_range>, directory const&>);
static_assert(std::same_as<std::ranges::range_value_t<order_range>, directory>);
static_assert(std::same_as<std::ranges::range_difference_t<order_range>, std::ptrdiff_t>);
static_assert(
    std::same_as<std::ranges::borrowed_iterator_t<directory_tree>, std::ranges::dangling>);

void directory_bytes() {
    directory root(0);
    directory chapter(0);
    directory a(17);
    directory b(23);
    directory c(2);
    directory_tree tree;
    BOOST_TEST_EQ(std::ranges::distance(tree), 0);
    BOOST_TEST(tree.link_root(root));
    BOOST_TEST_EQ(std::ranges::distance(tree), 1);
    BOOST_TEST(tree.link(root, wi::child_side::left, chapter));
    BOOST_TEST(tree.link(root, wi::child_side::right, c));
    BOOST_TEST(tree.link(chapter, wi::child_side::left, a));
    BOOST_TEST(tree.link(chapter, wi::child_side::right, b));
    auto const& index = tree;
    auto const cursor = std::ranges::find_if(
        index.walk(wi::walk_order::postorder), [](auto const& bytes) { return *bytes == 23; },
        &directory::bytes);
    if (!BOOST_TEST(cursor != index.walk(wi::walk_order::postorder).end())) {
        return;
    }
    BOOST_TEST(&*cursor == &b);
    BOOST_TEST_EQ(std::distance(index.cbegin(), index.cend()), 5);
    std::size_t size = 0;
    std::ranges::for_each(index, [&](auto const& bytes) { size += *bytes; }, &directory::bytes);
    BOOST_TEST_EQ(size, 42U);

    auto const view = wi::as_graph(index);
    std::map<directory const*, boost::default_color_type> colors;
    boost::associative_property_map const color_map(colors);
    boost::queue<directory const*> queue;
    boost::breadth_first_visit(view, index.root(), queue, boost::default_bfs_visitor{}, color_map);
    BOOST_TEST_EQ(colors.size(), 5U);
    std::map<directory const*, std::size_t> totals;
    for (auto const& node : index.walk(wi::walk_order::postorder)) {
        auto& total = totals[&node];
        total = *node.bytes;
        auto const read = wi::for_each_out_edge(
            view, &node, [&](auto, auto child) -> boost::system::result<void> {
                if (!totals.contains(child)) {
                    return wi::error::missing_node;
                }
                total += totals[child];
                return {};
            });
        BOOST_TEST(read);
    }
    BOOST_TEST_EQ(totals[&root], size);
    BOOST_TEST_EQ(totals[&chapter], 40U);
}

}  // namespace

int main() {
    projections();
    filters();
    induced();
    directory_bytes();
    return boost::report_errors();
}
