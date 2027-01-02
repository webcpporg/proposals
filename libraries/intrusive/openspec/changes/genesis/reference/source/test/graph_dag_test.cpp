// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/graph_walk.hpp>

#include <webcpp/intrusive/graph.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/graph/adjacency_list.hpp>
#include <boost/graph/compressed_sparse_row_graph.hpp>
#include <boost/graph/create_condensation_graph.hpp>
#include <boost/graph/strong_components.hpp>
#include <boost/graph/topological_sort.hpp>
#include <boost/graph/transitive_closure.hpp>
#include <boost/graph/transitive_reduction.hpp>
#include <boost/property_map/property_map.hpp>
#include <boost/system/result.hpp>
#include "support/checked_main.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <map>
#include <ranges>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace {
namespace wi = webcpp::intrusive;
using graph_type =
    boost::adjacency_list<boost::vecS, boost::vecS, boost::directedS, boost::no_property, char>;
using frame = wi::graph_frame<graph_type, std::size_t>;
using edge_type = graph_type::edge_descriptor;
using phase = wi::visit_phase;
using boost::system::result;

void check_cycle(graph_type const& graph, std::vector<std::size_t> const& witness) {
    BOOST_TEST((witness == std::vector<std::size_t>{1, 3, 1}));
    for (std::size_t i = 1; i < witness.size(); ++i) {
        BOOST_TEST(edge(witness[i - 1], witness[i], graph).second);
    }
}

// TOP-DAG-001..002, TOP-CUR-006. The client keeps the active path to report a cycle.
void diamond() {
    graph_type graph(4);
    add_edge(0, 1, graph);
    add_edge(0, 2, graph);
    add_edge(1, 3, graph);
    add_edge(2, 3, graph);
    std::vector<std::size_t> active;
    std::vector<std::size_t> entered;
    std::vector<std::size_t> witness;
    std::array<frame, 4> workspace{};
    std::array<boost::default_color_type, 4> colors{};
    bool prune = false;
    auto visit = [&](phase event, std::size_t vertex, edge_type const* edge_id) -> result<bool> {
        if (event == phase::enter) {
            active.push_back(vertex);
            entered.push_back(vertex);
            return !prune || vertex != 1;
        }
        if (event == phase::leave) {
            BOOST_TEST_EQ(active.back(), vertex);
            active.pop_back();
        }
        if (event == phase::cycle) {
            auto const first = std::ranges::find(active, vertex);
            witness.assign(first, active.end());
            witness.push_back(vertex);
            BOOST_TEST(edge_id && target(*edge_id, graph) == vertex);
        }
        return true;
    };
    auto const run = [&](wi::visit_mode mode) {
        active.clear();
        entered.clear();
        colors.fill(boost::white_color);
        return wi::visit_graph(graph, std::size_t{}, colors.data(), visit, std::span(workspace),
                               mode);
    };
    auto unique = run(wi::visit_mode::identity);
    BOOST_TEST(unique && unique->expansions == 4 && unique->edges == 4 && unique->peak == 3);
    BOOST_TEST((entered == std::vector<std::size_t>{0, 1, 3, 2}));
    auto all = run(wi::visit_mode::occurrences);
    BOOST_TEST(all && all->expansions == 5 && all->edges == 4);
    BOOST_TEST((entered == std::vector<std::size_t>{0, 1, 3, 2, 3}));
    prune = true;
    auto pruned = run(wi::visit_mode::identity);
    BOOST_TEST(pruned && pruned->edges == 3);
    BOOST_TEST((entered == std::vector<std::size_t>{0, 1, 2, 3}));
    prune = false;
    add_edge(3, 1, graph);
    auto const failed = run(wi::visit_mode::identity);
    BOOST_TEST(!failed && failed.error() == wi::error::cycle);
    check_cycle(graph, witness);
    BOOST_TEST(std::ranges::none_of(workspace, [](auto const& slot) { return slot.has_value(); }));
}

void occupied_workspace() {
    graph_type graph(2);
    add_edge(0, 1, graph);
    std::array<frame, 2> slots{};
    std::array<boost::default_color_type, 2> colors{};
    unsigned entries = 0;
    auto visit = [&](phase event, auto, auto) -> result<bool> {
        entries += event == phase::enter;
        return true;
    };
    for (unsigned const depth : {0u, 1u}) {
        entries = 0;
        slots[depth].emplace(std::size_t{1}, out_edges(1, graph));
        auto const rejected =
            wi::visit_graph(graph, std::size_t{}, colors.data(), visit, std::span(slots));
        BOOST_TEST(!rejected && rejected.error() == wi::error::invalid_state);
        BOOST_TEST_EQ(entries, depth);
        BOOST_TEST(colors[0] == boost::white_color && colors[1] == boost::white_color);
        auto const& record = slots[depth];
        BOOST_TEST(record && record->vertex == 1);
        slots[depth].reset();
        BOOST_TEST(!slots[0] && !slots[1]);
    }
    {
        // Check the internal diagnostic without mutating a borrowed frame during a visit.
        auto* map = colors.data();
        wi::detail::visit_stack<graph_type, std::size_t, decltype(map), 2> stack{
            .slots = std::span(slots),
            .colors = map,
            .count = 1,
        };
        BOOST_TEST(stack.prepare_edge(visit, 1).error() == wi::error::invalid_state);
    }
    auto const visited =
        wi::visit_graph(graph, std::size_t{}, colors.data(), visit, std::span(slots));
    BOOST_TEST(visited && visited->expansions == 2);
}

// TOP-DAG-005..006, TOP-APP-004. Distinct names can refer to the same UnixFS object.
void aliases() {
    graph_type graph(3);
    add_edge(0, 1, 'a', graph);
    add_edge(0, 1, 'b', graph);
    add_edge(1, 2, 'c', graph);
    std::array<frame, 3> workspace{};
    std::array<boost::default_color_type, 3> colors{};
    std::array<std::size_t, 3> memo{};
    std::array<std::size_t, 3> calls{};
    std::string names;
    auto reduce = [&](phase event, std::size_t vertex, edge_type const* via) -> result<bool> {
        if (event == phase::examine) {
            names += graph[*via];
        }
        if (event == phase::leave) {
            ++calls[vertex];
            memo[vertex] = vertex == 2 ? 17U : 0U;
            auto const ok =
                wi::for_each_out_edge(graph, vertex, [&](auto, auto to) -> result<void> {
                    memo[vertex] += memo[to];
                    return {};
                });
            if (!ok) {
                return ok.error();
            }
        }
        return true;
    };
    auto unique =
        wi::visit_graph(graph, std::size_t{}, colors.data(), reduce, std::span(workspace));
    BOOST_TEST(unique && unique->expansions == 3 && unique->edges == 3);
    BOOST_TEST_EQ(names, "acb");
    BOOST_TEST_EQ(calls[1], 1U);
    BOOST_TEST_EQ(memo[0], 34U);

    colors.fill(boost::white_color);
    std::map<std::pair<std::size_t, std::string>, std::string> contextual;
    std::string path;
    auto by_path = [&](phase event, std::size_t vertex, edge_type const* via) -> result<bool> {
        if (event == phase::examine) {
            path += graph[*via];
        }
        if (event == phase::enter) {
            contextual[{vertex, path}] = path;
        }
        if (event == phase::leave && !path.empty()) {
            path.pop_back();
        }
        return true;
    };
    auto all = wi::visit_graph(graph, std::size_t{}, colors.data(), by_path, std::span(workspace),
                               wi::visit_mode::occurrences);
    BOOST_TEST(all && all->expansions == 5 && all->edges == 4);
    BOOST_TEST_EQ(contextual.size(), 5U);
    BOOST_TEST(contextual.contains({2, "ac"}) && contextual.contains({2, "bc"}));
}

// TOP-DAG-009..010. A bounded depth and an independent expansion quota.
void limits() {
    constexpr std::size_t depth = 8192;
    graph_type chain(depth);
    for (std::size_t i = 1; i < depth; ++i) {
        add_edge(i - 1, i, chain);
    }
    std::vector<frame> stack(depth);
    std::vector<boost::default_color_type> colors(depth);
    std::size_t count = 0;
    auto observe = [&](phase event, auto, auto) -> result<bool> {
        if (event == phase::enter) {
            ++count;
        }
        return true;
    };
    auto ok = wi::visit_graph(chain, std::size_t{}, colors.data(), observe, std::span(stack));
    BOOST_TEST(ok && ok->peak == depth && ok->expansions == depth && ok->edges == depth - 1);
    for (auto const capacity : {std::size_t{}, depth - 1}) {
        count = 0;
        std::ranges::fill(colors, boost::white_color);
        auto const limited = wi::visit_graph(chain, std::size_t{}, colors.data(), observe,
                                             std::span(stack).first(capacity));
        BOOST_TEST(!limited && limited.error() == wi::error::insufficient_capacity);
        BOOST_TEST_EQ(count, capacity);
    }
    graph_type paths(24);
    for (std::size_t i = 1; i < 24; ++i) {
        add_edge(i - 1, i, paths);
        add_edge(i - 1, i, paths);
    }
    std::ranges::fill(colors, boost::white_color);
    count = 0;
    auto const limited = wi::visit_graph(paths, std::size_t{}, colors.data(), observe,
                                         std::span(stack), wi::visit_mode::occurrences,
                                         wi::visit_limits{.expansions = 50, .edges = 200});
    BOOST_TEST(!limited && limited.error() == wi::error::overflow);
    BOOST_TEST_EQ(count, 50U);
    std::ranges::fill(colors, boost::white_color);
    count = 0;
    auto const edges =
        wi::visit_graph(paths, std::size_t{}, colors.data(), observe, std::span(stack),
                        wi::visit_mode::identity, wi::visit_limits{.expansions = 50, .edges = 2});
    BOOST_TEST(!edges && edges.error() == wi::error::overflow);
    BOOST_TEST_EQ(count, 3U);
    std::ranges::fill(colors, boost::white_color);
    auto fail = [](phase, auto, auto) -> result<bool> { return wi::error::stale; };
    BOOST_TEST(
        wi::visit_graph(paths, std::size_t{}, colors.data(), fail, std::span(stack)).error() ==
        wi::error::stale);
    BOOST_TEST(!stack[0] && colors[0] == boost::white_color);
}

// TOP-DAG-003..004, TOP-DAG-007. Check precedence, not the order of independent vertices.
void reachability() {
    using graph = boost::adjacency_list<>;
    constexpr std::array<std::pair<std::size_t, std::size_t>, 7> links{
        {{0, 1}, {0, 2}, {0, 3}, {1, 3}, {1, 4}, {2, 3}, {2, 4}},
    };
    graph original(5);
    for (auto [from, to] : links) {
        add_edge(from, to, original);
    }
    boost::compressed_sparse_row_graph<> const compact(boost::edges_are_sorted, links.begin(),
                                                       links.end(), 5);
    auto const verify = [&](auto const& input) {
        std::vector<std::size_t> order;
        boost::topological_sort(input, std::back_inserter(order));
        BOOST_TEST_EQ(order.size(), 5U);
        for (auto [from, to] : links) {
            BOOST_TEST(std::ranges::find(order, from) > std::ranges::find(order, to));
        }
    };
    verify(original);
    verify(compact);
    graph closure;
    boost::transitive_closure(original, closure);
    std::vector<std::size_t> common;
    for (std::size_t i = 0; i < 5; ++i) {
        if (edge(i, 3, closure).second && edge(i, 4, closure).second) {
            common.push_back(i);
        }
    }
    std::vector<std::size_t> minimal;
    for (auto i : common) {
        if (std::ranges::none_of(common,
                                 [&](auto j) { return i != j && edge(i, j, closure).second; })) {
            minimal.push_back(i);
        }
    }
    BOOST_TEST((minimal == std::vector<std::size_t>{1, 2}));
    std::array<std::size_t, 5> mapping{};
    graph reduced;
    graph expanded;
    boost::transitive_reduction(original, reduced, mapping.data(),
                                get(boost::vertex_index, original));
    BOOST_TEST_EQ(num_edges(reduced), 6U);
    BOOST_TEST(!edge(mapping[0], mapping[3], reduced).second);
    boost::transitive_closure(reduced, expanded);
    for (std::size_t i = 0; i < 5; ++i) {
        for (std::size_t j = 0; j < 5; ++j) {
            BOOST_TEST(edge(i, j, closure).second == edge(mapping[i], mapping[j], expanded).second);
        }
    }
}

// TOP-DAG-008. Condensation resolves cycles before any topological sort.
void components() {
    boost::adjacency_list<> graph(4);
    boost::adjacency_list<> condensed;
    add_edge(0, 1, graph);
    add_edge(1, 0, graph);
    add_edge(2, 3, graph);
    add_edge(3, 2, graph);
    add_edge(0, 2, graph);
    add_edge(1, 3, graph);
    std::array<std::size_t, 4> labels{};
    if (!BOOST_TEST_EQ(boost::strong_components(graph, labels.data()), 2U)) {
        return;
    }
    std::array<std::vector<std::size_t>, 2> lists;
    for (std::size_t i = 0; i < 4; ++i) {
        lists[labels[i]].push_back(i);
    }
    boost::create_condensation_graph(graph, lists, labels.data(), condensed);
    BOOST_TEST_EQ(num_vertices(condensed), 2U);
    BOOST_TEST_EQ(num_edges(condensed), 1U);
    BOOST_TEST(edge(labels[0], labels[3], condensed).second);
    BOOST_TEST(labels[0] != labels[3]);
}

void run_tests() {
    occupied_workspace();
    diamond();
    aliases();
    limits();
    reachability();
    components();
}
}  // namespace

int main() {
    return webcpp::test::checked_main(run_tests);
}
