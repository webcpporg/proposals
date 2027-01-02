// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Johnson constructs its own directed adjacency_list. GCC 14 reports the inactive
// optional iterator of its end sentinel as maybe-uninitialized at -O2. Select
// Boost.Graph's pair representation in this single-file test only.
#if defined(__GNUC__) && !defined(__clang__) && __GNUC__ == 14
#define BOOST_GRAPH_NO_OPTIONAL
#endif

#include <webcpp/intrusive/graph.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/graph/adjacency_list.hpp>
#include <boost/graph/astar_search.hpp>
#include <boost/graph/bellman_ford_shortest_paths.hpp>
#include <boost/graph/breadth_first_search.hpp>
#include <boost/graph/dag_shortest_paths.hpp>
#include <boost/graph/dijkstra_shortest_paths.hpp>
#include <boost/graph/filtered_graph.hpp>
#include <boost/graph/floyd_warshall_shortest.hpp>
#include <boost/graph/johnson_all_pairs_shortest.hpp>
#include <boost/graph/visitors.hpp>
#include <boost/pending/queue.hpp>
#include <boost/property_map/property_map.hpp>
#include "support/checked_main.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

namespace {
namespace wi = webcpp::intrusive;
using cost = std::int32_t;
constexpr cost infinity = INT32_MAX;

// TOP-ALG-001. The caller owns the two maps, queue and sources.
void multi_source() {
    std::array<wi::graph_vertex, 6> entries;
    std::array<wi::graph_edge, 4> edges;
    wi::linked_graph graph;
    BOOST_TEST(graph.bind(entries));
    BOOST_TEST(graph.connect(0, 1, edges[0]));
    BOOST_TEST(graph.connect(1, 2, edges[1]));
    BOOST_TEST(graph.connect(2, 3, edges[2]));
    BOOST_TEST(graph.connect(4, 3, edges[3]));
    std::array<std::size_t, 2> sources{0, 4};
    std::array<cost, 6> distances{0, infinity, infinity, infinity, 0, infinity};
    std::array<wi::graph_edge const*, 6> via{};
    std::array<boost::default_color_type, 6> colors{};
    auto const visitor = boost::make_bfs_visitor(
        std::pair{boost::record_distances(distances.data(), boost::on_tree_edge{}),
                  boost::record_edge_predecessors(via.data(), boost::on_tree_edge{})});
    boost::queue<std::size_t> queue;
    boost::breadth_first_search(graph, sources.begin(), sources.end(), queue, visitor,
                                colors.data());
    BOOST_TEST((distances == std::array<cost, 6>{0, 1, 2, 1, 0, infinity}));
    BOOST_TEST(via[3] == &edges[3] && via[5] == nullptr);
}

struct channel {
    std::size_t id;
    cost base;
    bool enabled;
};

using network = boost::adjacency_list<boost::vecS, boost::vecS, boost::bidirectionalS,
                                      boost::no_property, channel>;

struct enabled {
    network const* graph;

    bool operator()(network::edge_descriptor edge) const { return (*graph)[edge].enabled; }
};

struct safe_add {
    cost operator()(cost left, cost right) const {
        if (left == infinity || right == infinity || left > infinity - right) {
            return infinity;
        }
        return left + right;
    }
};

// TOP-ALG-002, TOP-ALG-010, TOP-APP-006. Nonnegative base fees in a fixed snapshot.
void routes() {
    network graph(4);
    auto const direct = add_edge(0, 1, channel{.id = 10, .base = 1, .enabled = true}, graph).first;
    auto const backup = add_edge(0, 1, channel{.id = 11, .base = 6, .enabled = true}, graph).first;
    auto const first = add_edge(0, 2, channel{.id = 12, .base = 1, .enabled = true}, graph).first;
    auto const last = add_edge(2, 1, channel{.id = 13, .base = 2, .enabled = true}, graph).first;
    auto const reverse = add_edge(1, 0, channel{.id = 10, .base = 7, .enabled = true}, graph).first;
    auto view = boost::make_filtered_graph(graph, enabled{&graph});
    auto weights = get(&channel::base, graph);
    std::array<cost, 4> distance{};
    std::array<network::edge_descriptor, 4> predecessor{};
    auto recorder = boost::record_edge_predecessors(predecessor.data(), boost::on_edge_relaxed{});
    auto const search = [&](std::size_t source) {
        auto const pair = edges(view);
        if (!std::all_of(pair.first, pair.second,
                         [&](auto edge) { return get(weights, edge) >= 0; })) {
            return false;
        }
        boost::dijkstra_shortest_paths(view, source,
                                       boost::weight_map(weights)
                                           .distance_map(distance.data())
                                           .distance_combine(safe_add{})
                                           .visitor(boost::make_dijkstra_visitor(recorder)));
        return true;
    };
    BOOST_TEST(search(0));
    BOOST_TEST(predecessor[1] == direct);
    BOOST_TEST_EQ(distance[1], 1);
    BOOST_TEST_EQ(distance[3], infinity);
    BOOST_TEST(search(1));
    BOOST_TEST(predecessor[0] == reverse && distance[0] == 7);
    graph[direct].enabled = false;
    BOOST_TEST(search(0));
    BOOST_TEST_EQ(distance[1], 3);
    BOOST_TEST(predecessor[1] == last && predecessor[2] == first);
    BOOST_TEST_EQ(graph[predecessor[1]].id, 13U);
    BOOST_TEST_EQ(source(predecessor[1], graph), 2U);
    BOOST_TEST_EQ(target(predecessor[1], graph), 1U);
    std::array<cost, 4> score{};
    boost::astar_search(
        view, 0, [](auto) { return cost{}; },
        boost::weight_map(weights)
            .distance_map(score.data())
            .distance_combine(safe_add{})
            .visitor(boost::make_astar_visitor(recorder)));
    BOOST_TEST(distance == score);
    BOOST_TEST(predecessor[1] == last && predecessor[2] == first);

    graph[last].enabled = false;
    BOOST_TEST(search(0));
    BOOST_TEST(predecessor[1] == backup && distance[1] == 6);
    graph[last].enabled = true;
    graph[first].base = infinity - 1;
    BOOST_TEST(search(0));
    BOOST_TEST_EQ(distance[1], 6);
    BOOST_TEST_EQ(distance[2], infinity - 1);
    BOOST_TEST_EQ(safe_add{}(infinity - 1, 2), infinity);
    graph[first].base = -1;
    auto const before = distance;
    BOOST_TEST(!search(0));
    BOOST_TEST(before == distance);
    // Independent consumer calculation in millisatoshis on this bounded amount.
    constexpr std::uint64_t amount = 200000;
    constexpr std::uint64_t ppm = 250;
    BOOST_TEST_EQ(static_cast<std::uint64_t>(graph[backup].base) + (amount * ppm / 1000000), 56U);
}

using weighted =
    boost::adjacency_list<boost::vecS, boost::vecS, boost::bidirectionalS, boost::no_property,
                          boost::property<boost::edge_weight_t, cost>>;

// TOP-ALG-003..004. All finite paths in this fixture have magnitude under 32.
void signed_costs() {
    weighted graph(5);
    add_edge(0, 1, 4, graph);
    add_edge(1, 2, -3, graph);
    add_edge(0, 2, 3, graph);
    add_edge(2, 3, 1, graph);
    std::array<cost, 5> distance{};
    auto const params = boost::root_vertex(std::size_t{}).distance_map(distance.data());
    BOOST_TEST(boost::bellman_ford_shortest_paths(graph, 5, params));
    BOOST_TEST((distance == std::array<cost, 5>{0, 4, 1, 2, infinity}));
    using matrix = std::array<std::array<cost, 5>, 5>;
    matrix johnson{};
    matrix floyd{};
    BOOST_TEST(boost::johnson_all_pairs_shortest_paths(graph, johnson));
    BOOST_TEST(boost::floyd_warshall_all_pairs_shortest_paths(
        graph, floyd, boost::weight_map(get(boost::edge_weight, graph))));
    BOOST_TEST(johnson == floyd);
    for (std::size_t vertex = 0; vertex < distance.size(); ++vertex) {
        boost::dag_shortest_paths(graph, vertex, boost::distance_map(distance.data()));
        BOOST_TEST(distance == johnson[vertex]);
    }
    add_edge(3, 1, -1, graph);
    BOOST_TEST(!boost::bellman_ford_shortest_paths(graph, 5, params));
}

void run_tests() {
    multi_source();
    routes();
    signed_costs();
}
}  // namespace

int main() {
    return webcpp::test::checked_main(run_tests);
}
