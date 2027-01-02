// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <algorithm>
#include <array>
#include <boost/core/lightweight_test.hpp>
#include <boost/graph/properties.hpp>
#include <boost/system/errc.hpp>
#include <boost/system/result.hpp>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <webcpp/intrusive/algorithm/fold_hashes.hpp>
#include <webcpp/intrusive/algorithm/visit_graph.hpp>
#include <webcpp/intrusive/cursor.hpp>
#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/geometry.hpp>
#include <webcpp/intrusive/graph.hpp>

namespace {
namespace wi = webcpp::intrusive;
namespace errc = boost::system::errc;
using boost::system::result;
constexpr auto size_limit = std::numeric_limits<std::size_t>::max();

// WALK-01. The client's sum can overflow long before a child ordinal does.
void repeated_leaf() {
    using byte = std::uint8_t;
    std::array<wi::fold_frame<int, byte>, 2> frames{};
    auto const range_error = errc::make_error_code(errc::result_out_of_range);
    for (std::size_t const count : {256u, 255u}) {
        std::size_t leaves = 0;
        std::size_t roots = 0;
        auto children = [count](int node, std::size_t ordinal) -> result<std::optional<int>> {
            if (node == 0 && ordinal < count) {
                return 1;
            }
            return std::nullopt;
        };
        auto start = [](int node) -> result<byte> { return static_cast<byte>(node); };
        auto add = [&](byte& sum, byte child) -> result<void> {
            if (child > std::numeric_limits<byte>::max() - sum) {
                return range_error;
            }
            sum = static_cast<byte>(sum + child);
            return {};
        };
        auto finish = [](int, byte sum) -> result<byte> { return sum; };
        auto emit = [&](int node, byte value) -> result<void> {
            if (node == 0) {
                BOOST_TEST(leaves == count && value == count);
                ++roots;
            } else {
                BOOST_TEST(node == 1 && value == 1 && roots == 0);
                ++leaves;
            }
            return {};
        };
        auto const folded =
            wi::fold_hashes(0, children, start, add, finish, emit, std::span(frames));
        if (count == 256) {
            BOOST_TEST(!folded && folded.error() == range_error && roots == 0);
        } else {
            BOOST_TEST(folded && *folded == 255 && roots == 1);
        }
        BOOST_TEST(leaves == count && !frames[0] && !frames[1]);
    }
}

// WALK-02. Reject stale completions without attempting another lookup.
void pending_read() {
    std::array<wi::walk_frame<int>, 2> frames{};
    wi::depth_first_cursor<int> cursor(4, 17, frames, 2);
    auto const early = cursor.resume(17, 4, 0);
    BOOST_TEST(!early && early.error() == wi::error::invalid_state && !cursor.terminal());

    unsigned calls = 0;
    auto lookup = [&](int parent, std::size_t ordinal) -> result<std::optional<int>> {
        ++calls;
        BOOST_TEST(ordinal == 0);
        if (parent == 4) {
            return 5;
        }
        BOOST_TEST(parent == 5);
        return wi::error::missing_node;
    };
    auto visitor = [&](int node, bool entry) -> result<wi::walk_control> {
        ++calls;
        BOOST_TEST(entry && (node == 4 || node == 5));
        return wi::walk_control::next;
    };
    auto const stalled = cursor.step(17, 4, lookup, visitor);
    if (!BOOST_TEST(stalled == wi::walk_state::waiting && cursor.pending_parent() != nullptr)) {
        return;
    }
    BOOST_TEST(*cursor.pending_parent() == 5 && cursor.pending_ordinal() == 0);
    auto const rejected = cursor.resume(18, 5, 0);
    BOOST_TEST(!rejected && rejected.error() == wi::error::stale);
    BOOST_TEST(cursor.terminal() && !cursor.pending_parent() && cursor.pending_ordinal() == 0);
    BOOST_TEST(!frames[0].vertex && !frames[1].vertex);
    auto const later = cursor.step(17, size_limit, lookup, visitor);
    BOOST_TEST(!later && later.error() == wi::error::stale && calls == 4);
}

// WALK-03. Entry budget and callback quota are independent.
void entry_limit() {
    std::array<wi::walk_frame<int>, 2> frames{};
    wi::depth_first_cursor<int> cursor(0, 23, frames, 3);
    std::size_t requested = 0;
    auto lookup = [&](int parent, std::size_t ordinal) -> result<std::optional<int>> {
        if (parent == 0 && ordinal < 3) {
            BOOST_TEST(ordinal == requested);
            ++requested;
            return 1;
        }
        return std::nullopt;
    };
    unsigned entries = 0;
    unsigned exits = 0;
    auto visitor = [&](int node, bool entry) -> result<wi::walk_control> {
        if (entry) {
            ++entries;
        } else {
            BOOST_TEST(node == 1);
            ++exits;
        }
        return wi::walk_control::next;
    };
    auto const outcome = cursor.step(23, size_limit, lookup, visitor);
    BOOST_TEST(!outcome && outcome.error() == wi::error::depth_exceeded);
    BOOST_TEST(entries == 3 && exits == 2 && requested == 3);
    BOOST_TEST(cursor.terminal() && !frames[0].vertex && !frames[1].vertex);
}

// WALK-04. The largest tree has SIZE_MAX positions and needs no materialized array.
void endpoints() {
    constexpr auto height = std::numeric_limits<std::size_t>::digits - 1;
    wi::perfect_tree const tree(std::size_t{1} << height);
    auto const last = tree.size() - 1;
    BOOST_TEST(tree.size() == size_limit && tree.leaf(tree.leaf_count() - 1) == last);
    BOOST_TEST(!tree.sibling(tree.root()) && !tree.sibling(tree.size()));
    BOOST_TEST(tree.sibling(0) == 2 && tree.sibling(last) == last - 2);
    BOOST_TEST(!tree.distance(tree.size(), last) && !tree.distance(0, tree.size()));
    BOOST_TEST(tree.lca(0, last) == tree.root() && tree.lca(last, tree.root()) == tree.root());
    BOOST_TEST(tree.distance(0, last) == 2u * height && tree.distance(last, 0) == 2u * height);
    wi::perfect_tree const singleton(1);
    BOOST_TEST(!singleton.sibling(0) && singleton.distance(0, 0) == 0);
    wi::perfect_tree const invalid(3);
    BOOST_TEST(!invalid.sibling(0) && !invalid.distance(0, 0));
}

// WALK-05 and WALK-06. Compare the delivered prefix with a fixed two-child trace.
void graph_events() {
    using phase = wi::visit_phase;
    using graph_type = wi::linked_graph;
    using descriptor = graph_type::edge_descriptor;
    std::array<wi::graph_vertex, 3> vertices{};
    std::array<wi::graph_edge, 2> links{};
    graph_type graph;
    if (!BOOST_TEST(graph.bind(vertices).has_value()) ||
        !BOOST_TEST(graph.connect(0, 1, links[0]).has_value()) ||
        !BOOST_TEST(graph.connect(0, 2, links[1]).has_value())) {
        return;
    }
    std::array<wi::graph_frame<graph_type, std::size_t>, 2> frames{};
    std::array<boost::default_color_type, 3> colors{};
    colors.fill(boost::white_color);
    auto const white = colors;
    constexpr std::array phases{phase::enter,   phase::examine, phase::enter, phase::leave,
                                phase::examine, phase::enter,   phase::leave, phase::leave};
    constexpr std::array<std::size_t, 8> ids{0, 1, 1, 1, 2, 2, 2, 0};
    auto const edge_error = errc::make_error_code(errc::io_error);
    auto const exit_error = errc::make_error_code(errc::operation_canceled);
    std::optional<phase> fail_at;
    std::size_t calls = 0;
    auto observer = [&](phase event, std::size_t node, descriptor const* edge) -> result<bool> {
        if (!BOOST_TEST(calls < phases.size())) {
            return wi::error::invalid_state;
        }
        BOOST_TEST(phases[calls] == event && ids[calls] == node);
        ++calls;
        if (event == phase::examine) {
            BOOST_TEST(edge && node > 0 && node <= links.size() && *edge == &links[node - 1]);
        } else {
            BOOST_TEST(edge == nullptr);
        }
        if (node == 2 && fail_at == event) {
            return event == phase::examine ? edge_error : exit_error;
        }
        return true;
    };
    auto visit = [&](wi::visit_mode mode) {
        calls = 0;
        return wi::visit_graph(graph, std::size_t{}, colors.data(), observer, std::span(frames),
                               mode);
    };

    auto const unknown = visit(static_cast<wi::visit_mode>(2));
    BOOST_TEST(!unknown && unknown.error() == wi::error::invalid_parameters);
    BOOST_TEST(calls == 0 && colors == white && !frames[0] && !frames[1]);
    for (auto const fault : {phase::examine, phase::leave}) {
        colors = white;
        fail_at = fault;
        auto const stopped = visit(wi::visit_mode::identity);
        bool const examining = fault == phase::examine;
        BOOST_TEST(!stopped && stopped.error() == (examining ? edge_error : exit_error));
        BOOST_TEST(calls == (examining ? 5u : 7u) && !frames[0] && !frames[1]);
        BOOST_TEST(colors[0] == boost::white_color && colors[1] == boost::black_color &&
                   colors[2] == boost::white_color);
        BOOST_TEST(graph.size() == 2 && out_degree(0, graph) == 2);
    }
    fail_at.reset();
    colors = white;
    auto const done = visit(wi::visit_mode::identity);
    if (!BOOST_TEST(done && done->expansions == 3 && done->edges == 2 && done->peak == 2)) {
        return;
    }
    BOOST_TEST(calls == phases.size() && !frames[0] && !frames[1]);
    auto const completed = colors;
    BOOST_TEST(
        std::ranges::all_of(completed, [](auto color) { return color == boost::black_color; }));
    auto const duplicate = visit(wi::visit_mode::identity);
    BOOST_TEST(!duplicate && duplicate.error() == wi::error::invalid_state);
    BOOST_TEST(calls == 0 && colors == completed && !frames[0] && !frames[1]);
}

// WALK-07. A loop contributes to both incidence lists while occupying one edge record.
void loop_degree() {
    std::array<wi::graph_vertex, 1> vertices{};
    std::array<wi::graph_edge, 3> links{};
    wi::linked_graph graph;
    if (!BOOST_TEST(graph.bind(vertices).has_value())) {
        return;
    }
    for (auto& edge : links) {
        if (!BOOST_TEST(graph.connect(0, 0, edge).has_value())) {
            return;
        }
    }
    BOOST_TEST(graph.size() == 3 && degree(0, graph) == 6);
    if (!BOOST_TEST(graph.disconnect(links[1]).has_value())) {
        return;
    }
    BOOST_TEST(graph.size() == 2 && degree(0, graph) == 4);
    if (!BOOST_TEST(graph.connect(0, 0, links[1]).has_value())) {
        return;
    }
    auto const repeated = graph.connect(0, 0, links[1]);
    BOOST_TEST(!repeated && repeated.error() == wi::error::already_linked);
    BOOST_TEST(graph.size() == 3 && in_degree(0, graph) == 3 && out_degree(0, graph) == 3);
    std::array<wi::graph_edge const*, 3> const expected{&links[0], &links[2], &links[1]};
    auto const outgoing = out_edges(0, graph);
    auto const incoming = in_edges(0, graph);
    BOOST_TEST(std::equal(outgoing.first, outgoing.second, expected.begin(), expected.end()));
    BOOST_TEST(std::equal(incoming.first, incoming.second, expected.begin(), expected.end()));
}
}  // namespace

int main() {
    repeated_leaf();
    pending_read();
    entry_limit();
    endpoints();
    graph_events();
    loop_degree();
    return boost::report_errors();
}
