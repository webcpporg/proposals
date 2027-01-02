// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/graph.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/graph/adjacency_list.hpp>
#include <boost/graph/betweenness_centrality.hpp>
#include <boost/graph/biconnected_components.hpp>
#include <boost/graph/connected_components.hpp>
#include <boost/graph/copy.hpp>
#include <boost/graph/filtered_graph.hpp>
#include <boost/graph/kruskal_min_spanning_tree.hpp>
#include <boost/graph/max_cardinality_matching.hpp>
#include <boost/graph/prim_minimum_spanning_tree.hpp>
#include <boost/graph/push_relabel_max_flow.hpp>
#include <boost/property_map/property_map.hpp>
#include "support/checked_main.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <utility>
#include <vector>

namespace {
using weighted =
    boost::adjacency_list<boost::vecS, boost::vecS, boost::undirectedS, boost::no_property,
                          boost::property<boost::edge_weight_t, std::int32_t>>;

// TOP-ALG-005. Every tie may choose a different set of edges.
void spanning() {
    weighted graph(4);
    add_edge(0, 1, 1, graph);
    add_edge(1, 2, 1, graph);
    add_edge(2, 0, 1, graph);
    add_edge(2, 3, 2, graph);
    add_edge(1, 3, 5, graph);
    std::vector<weighted::edge_descriptor> first;
    boost::kruskal_minimum_spanning_tree(graph, std::back_inserter(first));
    std::array<std::size_t, 4> predecessor{};
    boost::prim_minimum_spanning_tree(graph, predecessor.data());
    std::vector<weighted::edge_descriptor> second;
    for (std::size_t i = 0; i < predecessor.size(); ++i) {
        if (predecessor[i] == i) {
            continue;
        }
        auto const link = edge(i, predecessor[i], graph);
        if (!BOOST_TEST(link.second)) {
            return;
        }
        second.push_back(link.first);
    }
    for (auto const& tree : {first, second}) {
        weighted connected(4);
        std::int32_t total = 0;
        for (auto const link : tree) {
            auto const weight = get(boost::edge_weight, graph, link);
            total += weight;
            add_edge(source(link, graph), target(link, graph), weight, connected);
        }
        std::array<std::size_t, 4> labels{};
        BOOST_TEST_EQ(num_edges(connected), 3U);
        BOOST_TEST_EQ(boost::connected_components(connected, labels.data()), 1U);
        BOOST_TEST_EQ(total, 4);
    }
}

// TOP-ALG-006. Reverse arcs have zero initial capacity and each pair is involutive.
void flow() {
    using edge_type = boost::adjacency_list_traits<boost::vecS, boost::vecS,
                                                   boost::bidirectionalS>::edge_descriptor;
    using capacity = std::int32_t;
    using graph_type = boost::adjacency_list<
        boost::vecS, boost::vecS, boost::bidirectionalS, boost::no_property,
        boost::property<boost::edge_capacity_t, capacity,
                        boost::property<boost::edge_residual_capacity_t, capacity,
                                        boost::property<boost::edge_reverse_t, edge_type>>>>;
    graph_type graph(4);
    auto limit = get(boost::edge_capacity, graph);
    auto reverse = get(boost::edge_reverse, graph);
    auto const residual = get(boost::edge_residual_capacity, graph);
    std::vector<edge_type> forward;
    auto const add = [&](std::size_t from, std::size_t to, capacity volume) {
        auto const link = add_edge(from, to, graph).first;
        auto const back = add_edge(to, from, graph).first;
        limit[link] = volume;
        limit[back] = 0;
        reverse[link] = back;
        reverse[back] = link;
        forward.push_back(link);
    };
    add(0, 1, 3);
    add(0, 2, 2);
    add(1, 2, 1);
    add(1, 3, 2);
    add(2, 3, 3);
    auto const value = boost::push_relabel_max_flow(graph, 0, 3);
    BOOST_TEST_EQ(value, 5);
    std::array<capacity, 4> balance{};
    for (auto const edge : forward) {
        auto const amount = limit[edge] - residual[edge];
        BOOST_TEST(amount >= 0 && amount <= limit[edge]);
        BOOST_TEST_EQ(residual[reverse[edge]], amount);
        balance[source(edge, graph)] -= amount;
        balance[target(edge, graph)] += amount;
    }
    BOOST_TEST((balance == std::array<capacity, 4>{-5, 0, 0, 5}));
    // Independently enumerate all four s-t cuts.
    capacity minimum = 6;
    for (std::size_t mask = 1; mask < 8; mask += 2) {
        capacity crossing = 0;
        for (auto const edge : forward) {
            auto const from = (mask >> source(edge, graph)) & 1U;
            auto const to = (mask >> target(edge, graph)) & 1U;
            if (from != 0U && to == 0U) {
                crossing += limit[edge];
            }
        }
        minimum = (std::min)(minimum, crossing);
    }
    BOOST_TEST_EQ(value, minimum);
}

// TOP-ALG-007. Compare with an exhaustive subset search.
void matching() {
    using model = boost::adjacency_list<boost::vecS, boost::vecS, boost::undirectedS>;
    model graph(6);
    constexpr std::array<std::pair<std::size_t, std::size_t>, 6> arcs{
        {{1, 2}, {0, 1}, {2, 3}, {3, 4}, {4, 5}, {1, 4}},
    };
    for (auto [from, to] : arcs) {
        add_edge(from, to, graph);
    }
    std::size_t optimal = 0;
    for (std::size_t mask = 0; mask < (std::size_t{1} << arcs.size()); ++mask) {
        std::array<bool, 6> taken{};
        bool valid = true;
        for (std::size_t i = 0; i < arcs.size(); ++i) {
            if (((mask >> i) & 1U) != 0u) {
                auto [from, to] = arcs[i];
                if (taken[from] || taken[to]) {
                    valid = false;
                    break;
                }
                taken[from] = taken[to] = true;
            }
        }
        if (valid) {
            optimal = (std::max)(optimal, static_cast<std::size_t>(std::popcount(mask)));
        }
    }
    std::array<std::size_t, 6> mate{};
    boost::edmonds_maximum_cardinality_matching(graph, mate.data());
    BOOST_TEST_EQ(boost::matching_size(graph, mate.data()), optimal);
    for (std::size_t i = 0; i < mate.size(); ++i) {
        if (!BOOST_TEST(mate[i] < mate.size())) {
            return;
        }
        BOOST_TEST(mate[mate[i]] == i && edge(i, mate[i], graph).second);
    }
}

// TOP-ALG-008. The unique single-edge block is the bridge.
void bridge() {
    using model = boost::adjacency_list<boost::vecS, boost::vecS, boost::undirectedS,
                                        boost::no_property, std::size_t>;
    model graph(6);
    for (std::size_t const base : {0U, 3U}) {
        add_edge(base, base + 1, graph);
        add_edge(base + 1, base + 2, graph);
        add_edge(base + 2, base, graph);
    }
    auto link = add_edge(2, 3, graph).first;
    std::vector<std::size_t> points;
    auto const count = boost::biconnected_components(graph, get(boost::edge_bundle, graph),
                                                     std::back_inserter(points))
                           .first;
    std::ranges::sort(points);
    BOOST_TEST((points == std::vector<std::size_t>{2, 3}));
    BOOST_TEST_EQ(count, 3U);
    auto const all = edges(graph);
    BOOST_TEST_EQ(
        std::count_if(all.first, all.second, [&](auto item) { return graph[item] == graph[link]; }),
        1);
    std::array<double, 6> centrality{};
    auto const values =
        boost::make_iterator_property_map(centrality.begin(), get(boost::vertex_index, graph));
    boost::brandes_betweenness_centrality(graph, boost::centrality_map(values));
    BOOST_TEST(centrality[2] == centrality[3] && centrality[2] > centrality[0]);
    BOOST_TEST(centrality[0] == centrality[1] && centrality[1] == centrality[4] &&
               centrality[4] == centrality[5]);
}

// TOP-ALG-009. The map records the new dense numbering of the visible vertices.
void compact() {
    using model = boost::adjacency_list<boost::vecS, boost::vecS, boost::bidirectionalS,
                                        std::size_t, std::size_t>;
    model graph(4);
    model copy;
    graph[0] = 17;
    graph[3] = 20;
    add_edge(0, 3, 9, graph);
    add_edge(0, 3, 7, graph);
    add_edge(1, 3, 8, graph);
    auto const view = boost::make_filtered_graph(graph, boost::keep_all{},
                                                 [](auto v) { return v == 0 || v == 3; });
    std::array<std::size_t, 4> remap{};
    boost::copy_graph(view, copy, boost::orig_to_copy(remap.data()));
    BOOST_TEST_EQ(num_vertices(copy), 2U);
    BOOST_TEST_EQ(num_edges(copy), 2U);
    BOOST_TEST_EQ(copy[remap[0]], 17U);
    BOOST_TEST_EQ(copy[remap[3]], 20U);
    std::vector<std::size_t> ids;
    auto const visited = webcpp::intrusive::for_each_out_edge(
        copy, remap[0], [&](auto item, auto to) -> boost::system::result<void> {
            BOOST_TEST_EQ(to, remap[3]);
            ids.push_back(copy[item]);
            return {};
        });
    BOOST_TEST(visited);
    std::ranges::sort(ids);
    BOOST_TEST((ids == std::vector<std::size_t>{7, 9}));
}

void run_tests() {
    spanning();
    flow();
    matching();
    bridge();
    compact();
}
}  // namespace

int main() {
    return webcpp::test::checked_main(run_tests);
}
