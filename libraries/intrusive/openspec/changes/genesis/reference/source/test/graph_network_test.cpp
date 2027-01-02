// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/graph.hpp>
#include <webcpp/intrusive/graph_walk.hpp>
#include <webcpp/intrusive/linked_tree.hpp>

#include <boost/array.hpp>
#include <boost/core/lightweight_test.hpp>
#include <boost/graph/adjacency_list.hpp>
#include <boost/graph/connected_components.hpp>
#include <boost/graph/erdos_renyi_generator.hpp>
#include <boost/graph/filtered_graph.hpp>
#include <boost/graph/grid_graph.hpp>
#include <boost/graph/topological_sort.hpp>
#include <boost/intrusive/bs_set_hook.hpp>
#include <boost/random/mersenne_twister.hpp>
#include <boost/system/result.hpp>
#include "support/checked_main.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <ranges>
#include <set>
#include <span>
#include <utility>
#include <vector>

namespace {
namespace wi = webcpp::intrusive;
using boost::system::result;
using undirected = boost::adjacency_list<boost::vecS, boost::vecS, boost::undirectedS>;
using directed = boost::adjacency_list<boost::vecS, boost::vecS, boost::bidirectionalS,
                                       boost::no_property, std::size_t>;

// TOP-NET-001..002 and TOP-APP-001..002. Output vertices 2 and 3 stand for P:0 and P:1.
void dependencies() {
    directed bipartite(4);
    auto const link = [&](std::size_t from, std::size_t to, std::size_t ordinal) {
        if ((from < 2) == (to < 2)) {
            return false;
        }
        return add_edge(from, to, ordinal, bipartite).second;
    };
    BOOST_TEST(link(0, 2, 0));
    BOOST_TEST(link(0, 3, 1));
    BOOST_TEST(link(3, 1, 0));
    BOOST_TEST(link(2, 1, 1));
    BOOST_TEST(!link(0, 1, 2));
    BOOST_TEST_EQ(num_edges(bipartite), 4U);
    using io = std::pair<std::size_t, std::size_t>;
    using projection = boost::adjacency_list<boost::vecS, boost::vecS, boost::bidirectionalS,
                                             boost::no_property, io>;
    projection graph(3);
    std::set<std::size_t> producers;
    auto const projected =
        wi::for_each_out_edge(bipartite, 0, [&](auto output, auto outpoint) -> result<void> {
            auto producer = source(output, bipartite);
            return wi::for_each_out_edge(
                bipartite, outpoint, [&](auto input, auto consumer) -> result<void> {
                    add_edge(producer, consumer, io{bipartite[input], bipartite[output]}, graph);
                    producers.insert(producer);
                    return {};
                });
        });
    BOOST_TEST(projected);
    BOOST_TEST_EQ(num_edges(graph), 2U);
    BOOST_TEST_EQ(producers.size(), 1U);
    std::vector<io> ordered;
    auto const collected =
        wi::for_each_out_edge(graph, 0, [&](auto link_id, auto to) -> result<void> {
            BOOST_TEST_EQ(to, 1U);
            ordered.push_back(graph[link_id]);
            return {};
        });
    BOOST_TEST(collected);
    std::ranges::sort(ordered);
    BOOST_TEST((ordered == std::vector<io>{{0, 1}, {1, 0}}));

    const std::array<std::size_t, 3> serialized{0, 2, 1};
    auto const first = serialized;
    auto second = serialized;
    std::swap(second[0], second[1]);
    for (auto const& order : {first, second}) {
        BOOST_TEST(std::ranges::find(order, 0) < std::ranges::find(order, 1));
    }
    BOOST_TEST((first != second && serialized == std::array<std::size_t, 3>{0, 2, 1}));

    // The incidence vertex stores the hyperedge identity. Parallel roles are legal.
    directed participants(4);
    std::vector<io> const roles{{0, 4}, {1, 4}, {1, 5}, {2, 5}};
    for (auto [participant, role] : roles) {
        add_edge(3, participant, role, participants);
    }
    std::vector<io> restored;
    auto const read =
        wi::for_each_out_edge(participants, 3, [&](auto id, auto target_id) -> result<void> {
            BOOST_TEST_EQ(source(id, participants), 3U);
            restored.emplace_back(target_id, participants[id]);
            return {};
        });
    BOOST_TEST(read && restored == roles);
}

// TOP-NET-003..005 and TOP-CON-007.
void shapes() {
    constexpr std::size_t n = 7;
    undirected path(n);
    undirected ring(n);
    undirected star(n);
    undirected complete(n);
    for (std::size_t i = 0; i < n; ++i) {
        if (i != 0u) {
            add_edge(i - 1, i, path);
            add_edge(0, i, star);
        }
        add_edge(i, (i + 1) % n, ring);
        for (std::size_t j = 0; j < i; ++j) {
            add_edge(j, i, complete);
        }
    }
    BOOST_TEST_EQ(num_edges(path), n - 1);
    BOOST_TEST_EQ(num_edges(ring), n);
    BOOST_TEST_EQ(num_edges(star), n - 1);
    BOOST_TEST_EQ(num_edges(complete), n * (n - 1) / 2);
    for (std::size_t i = 0; i < n; ++i) {
        BOOST_TEST_EQ(degree(i, path), i == 0 || i == n - 1 ? 1U : 2U);
        BOOST_TEST_EQ(degree(i, ring), 2U);
        BOOST_TEST_EQ(degree(i, star), i == 0 ? n - 1 : 1U);
        BOOST_TEST_EQ(degree(i, complete), n - 1);
    }
    // Check the supplied two-coloring directly. Boost 1.93 is_bipartite uses throw/catch.
    auto const alternating = [](undirected const& candidate) {
        auto const pair = edges(candidate);
        return std::all_of(pair.first, pair.second, [&](auto link) {
            return (source(link, candidate) % 2) != (target(link, candidate) % 2);
        });
    };
    BOOST_TEST(alternating(path));
    BOOST_TEST(!alternating(ring));
    boost::adjacency_list<boost::setS, boost::vecS, boost::bidirectionalS> simple(2);
    BOOST_TEST(add_edge(0, 1, simple).second);
    BOOST_TEST(!add_edge(0, 1, simple).second && num_edges(simple) == 1);
    boost::array<std::size_t, 2> const dimensions{{3, 4}};
    boost::grid_graph<2> const grid(dimensions);
    BOOST_TEST_EQ(num_vertices(grid), 12U);
    // The Boost grid enumerates both directions of each undirected adjacency.
    auto const grid_edges = edges(grid);
    std::set<std::pair<std::size_t, std::size_t>> unique;
    for (auto i = grid_edges.first; i != grid_edges.second; ++i) {
        auto const a = source(*i, grid);
        auto const b = target(*i, grid);
        auto const dx = (std::max)(a[0], b[0]) - (std::min)(a[0], b[0]);
        auto const dy = (std::max)(a[1], b[1]) - (std::min)(a[1], b[1]);
        BOOST_TEST_EQ(dx + dy, 1U);
        std::size_t const left = a[0] + (3 * a[1]);
        std::size_t const right = b[0] + (3 * b[1]);
        unique.emplace((std::min)(left, right), (std::max)(left, right));
    }
    BOOST_TEST_EQ(unique.size(), 17U);
    auto const sample = [] {
        boost::random::mt19937 generator(142857);
        using stream = boost::erdos_renyi_iterator<boost::random::mt19937, undirected>;
        std::vector<std::pair<std::size_t, std::size_t>> pairs;
        for (stream i(generator, 16, std::size_t{40}, false), end; i != end; ++i) {
            auto [from, to] = *i;
            BOOST_TEST(from < 16 && to < 16 && from != to);
            pairs.emplace_back(from, to);
        }
        return pairs;
    };
    auto const generated = sample();
    BOOST_TEST_EQ(generated.size(), 40U);
    BOOST_TEST(generated == sample());
}

// TOP-NET-006..007 and TOP-TRI-010. A four-bit ring and an independent XOR ordering.
void overlays() {
    constexpr std::array<std::size_t, 5> peers{1, 4, 6, 9, 12};
    auto const successor = [&](std::size_t id) {
        auto const* const last = peers.data() + peers.size();
        auto const* const found = std::ranges::lower_bound(peers.data(), last, id);
        return found == last ? peers.front() : *found;
    };
    BOOST_TEST_EQ(successor(13), 1U);
    std::array<std::size_t, 4> fingers{};
    for (std::size_t i = 0; i < 4; ++i) {
        fingers[i] = successor((12 + (std::size_t{1} << i)) % 16);
    }
    BOOST_TEST((fingers == std::array<std::size_t, 4>{1, 1, 1, 4}));
    std::array<std::size_t, 2> nearest{};
    for (std::size_t key = 0; key < 16; ++key) {
        auto const rank = [&](auto value) { return value ^ key; };
        std::ranges::partial_sort_copy(peers, nearest, std::ranges::less{}, rank, rank);
        auto expected = peers;
        std::ranges::sort(expected, {}, rank);
        BOOST_TEST(nearest[0] == expected[0] && nearest[1] == expected[1]);
    }
    undirected swarm(5);
    add_edge(0, 1, swarm);
    add_edge(1, 2, swarm);
    add_edge(3, 4, swarm);
    auto snapshot = swarm;
    clear_vertex(1, snapshot);
    remove_vertex(1, snapshot);
    std::array<std::size_t, 5> labels{};
    BOOST_TEST_EQ(boost::connected_components(swarm, labels.data()), 2U);
    BOOST_TEST_EQ(boost::connected_components(snapshot, labels.data()), 3U);
    BOOST_TEST_EQ(num_edges(swarm), 3U);
    BOOST_TEST_EQ(num_edges(snapshot), 1U);
}

bool fire(directed const& net, std::array<std::size_t, 3>& marking) {
    auto next = marking;
    auto const pair = edges(net);
    for (auto it = pair.first; it != pair.second; ++it) {
        auto const from = source(*it, net);
        auto const to = target(*it, net);
        auto const weight = net[*it];
        if (to == 1) {
            if (next[from] < weight) {
                return false;
            }
            next[from] -= weight;
        } else {
            if (next[to] > SIZE_MAX - weight) {
                return false;
            }
            next[to] += weight;
        }
    }
    marking = next;
    return true;
}

// TOP-NET-008..010. Different labels, bounded cycles and pending relations.
void automata() {
    directed machine(2);
    add_edge(0, 1, 7, machine);
    add_edge(0, 1, 8, machine);
    add_edge(1, 0, 8, machine);

    struct event_filter {
        directed const* transitions{};

        bool operator()(directed::edge_descriptor link) const { return (*transitions)[link] == 8; }
    };

    auto const view = boost::make_filtered_graph(machine, event_filter{&machine});
    BOOST_TEST_EQ(out_degree(0, view), 1U);
    BOOST_TEST_EQ(machine[*out_edges(0, view).first], 8U);
    std::array<wi::graph_frame<directed, std::size_t>, 2> slots{};
    std::array<boost::default_color_type, 2> colors{};
    std::size_t observed = 0;
    auto const cycle = wi::visit_graph(
        machine, std::size_t{}, colors.data(),
        [&](auto event, auto, auto) -> result<bool> {
            if (event == wi::visit_phase::examine) {
                ++observed;
            }
            return true;
        },
        std::span(slots), wi::visit_mode::identity, wi::visit_limits{.expansions = 2, .edges = 2});
    BOOST_TEST(!cycle && cycle.error() == wi::error::cycle && observed == 2);

    // Two places and one transition, with the marking outside the graph.
    directed net(3);
    add_edge(0, 1, 2, net);
    add_edge(1, 2, 1, net);
    std::array<std::size_t, 3> marking{3, 0, 0};
    BOOST_TEST(fire(net, marking));
    auto const saved = marking;
    BOOST_TEST((saved == std::array<std::size_t, 3>{1, 0, 1}));
    BOOST_TEST(!fire(net, marking) && marking == saved);

    directed peers(3);
    add_edge(0, 1, peers);
    add_edge(0, 2, peers);
    std::array<bool, 3> resident{true, true, false};
    std::vector<std::size_t> local;
    std::vector<std::size_t> pending;
    auto const projected = wi::for_each_out_edge(peers, 0, [&](auto, auto id) -> result<void> {
        (resident[id] ? local : pending).push_back(id);
        return {};
    });
    BOOST_TEST(projected && local == std::vector<std::size_t>{1} &&
               pending == std::vector<std::size_t>{2});
}

// TOP-APP-008..009. Consumer-selected parent identity and union of key paths.
void history() {
    struct state {
        std::size_t epoch;
        std::size_t parent;
    };

    std::array<state, 4> states{
        {
            {.epoch = 6, .parent = 0},
            {.epoch = 6, .parent = 1},
            {.epoch = 7, .parent = 0},
            {.epoch = 7, .parent = 1},
        },
    };
    directed candidates(4);
    auto const validate = [&](std::size_t parent, std::size_t child) {
        if (states[child].parent != parent || states[child].epoch != states[parent].epoch + 1) {
            return false;
        }
        return add_edge(parent, child, candidates).second;
    };
    BOOST_TEST(validate(0, 2));
    BOOST_TEST(validate(1, 3));
    BOOST_TEST(!validate(1, 2));
    BOOST_TEST(!validate(0, 3));
    BOOST_TEST_EQ(num_edges(candidates), 2U);
    BOOST_TEST(!edge(2, 3, candidates).second);
    wi::perfect_tree const shape(8);
    std::set<std::size_t> affected;
    for (auto const id : {0U, 4U}) {
        for (auto const step : shape.path_steps(id)) {
            affected.insert(step.parent);
        }
    }
    BOOST_TEST((affected == std::set<std::size_t>{1, 3, 5, 7}));
}

void run_tests() {
    dependencies();
    shapes();
    overlays();
    automata();
    history();
}
}  // namespace

int main() {
    return webcpp::test::checked_main(run_tests);
}
