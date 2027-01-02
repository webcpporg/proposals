// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/algorithm/consistency.hpp>
#include <webcpp/intrusive/algorithm/sequence.hpp>
#include <webcpp/intrusive/algorithm/visit_graph.hpp>
#include <webcpp/intrusive/cursor.hpp>
#include <webcpp/intrusive/dense.hpp>
#include <webcpp/intrusive/graph.hpp>
#include <webcpp/intrusive/mmr.hpp>
#include <webcpp/intrusive/snapshot.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/graph/properties.hpp>
#include <boost/system/result.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>

namespace {
namespace wi = webcpp::intrusive;
using boost::system::result;
using wi::error;

// Read the bounds at runtime so that the constexpr checks also produce runtime
// counters.
void limits() {
    std::size_t const volatile maximum = std::numeric_limits<std::size_t>::max();
    std::uint64_t const volatile generation = std::numeric_limits<std::uint64_t>::max();
    auto const last = maximum;
    auto const leaves = std::uint64_t{1} << 63u;
    BOOST_TEST(wi::detail::child_limit(last, 1, 2) == error::overflow);
    BOOST_TEST(wi::detail::connection_error(1, 0, 0, false, last / 2) == error::overflow);
    BOOST_TEST(wi::detail::reservation_error(64, 64, generation - 63) == error::overflow);
    BOOST_TEST(wi::detail::mmr_append_error(generation >> 1u, 0) == error::overflow);
    BOOST_TEST(wi::mmr_encode(leaves, {}, wi::mmr_base::zero).error() == error::invalid_parameters);
    BOOST_TEST(wi::mmr_encode(1, {.height = 63}, wi::mmr_base::zero).error() ==
               error::invalid_parameters);
    BOOST_TEST(wi::mmr_ancestor(1, {.offset = 1}, {}).error() == error::invalid_parameters);
    using reduction = wi::trees::reduction_traits<wi::postorder_layout>;
    auto const reject = [](std::uint64_t, unsigned, unsigned) -> result<unsigned> {
        return error::stale;
    };
    BOOST_TEST(reduction::parent<unsigned>(2, 1u, std::nullopt, reject).error() ==
               error::invalid_state);
}

void geometry() {
    std::size_t const volatile empty = 0;
    auto const zero = empty;
    wi::perfect_tree const invalid(zero);
    BOOST_TEST_EQ(invalid.size(), 0u);
    BOOST_TEST_EQ(invalid.root(), 0u);
    wi::perfect_tree const shape(zero + 4);
    auto const outside = shape.size();
    BOOST_TEST(!shape.left(outside));
    BOOST_TEST(!shape.right(outside));
    BOOST_TEST(!shape.parent(outside));
    BOOST_TEST(!shape.parent(shape.root()));
    BOOST_TEST(!shape.sibling(outside));
    BOOST_TEST(!shape.sibling(shape.root()));
    BOOST_TEST(!shape.distance(outside, 0));
    BOOST_TEST(!shape.distance(0, outside));
    BOOST_TEST_EQ(wi::inclusion_size(zero), 0u);
}

void witnesses() {
    auto const add = [](unsigned left, unsigned right) -> result<unsigned> { return left + right; };
    // Prefix of three leaves in a four-leaf log with leaf values 1 through 4.
    constexpr std::array path{3u, 4u, 3u};
    BOOST_TEST(wi::verify_consistency(6u, 3, 10u, 4, path, add) == true);
    BOOST_TEST(wi::verify_consistency(7u, 3, 10u, 4, path, add) == false);
    wi::range_request const request{.base = 0, .index = 0, .length = 4, .proof_layers = 0};
    BOOST_TEST(wi::range_proof_size(request, 1).error() == error::invalid_parameters);
    std::array<wi::dense_slot<unsigned>, 2> records{};
    auto old = wi::dense_tree<unsigned>::bind(1, std::span(records).first(1));
    auto fresh = wi::dense_tree<unsigned>::bind(1, std::span(records).last(1));
    if (!BOOST_TEST(old && fresh && fresh->update_leaf(0, 1u))) {
        return;
    }
    auto const reject = [](std::size_t, unsigned) -> result<void> { return error::stale; };
    BOOST_TEST(wi::diff(old->view(), fresh->view(), reject).error() == error::missing_node);
}

void interrupted_cursor() {
    std::array<wi::walk_frame<unsigned>, 1> slots{};
    wi::depth_first_cursor<unsigned> walk(7, 3, slots, 1);
    auto const missing = [](unsigned, std::size_t) -> result<std::optional<unsigned>> {
        return error::missing_node;
    };
    auto const visit = [](unsigned, bool) -> result<wi::walk_control> {
        return wi::walk_control::next;
    };
    BOOST_TEST(walk.step(3, 2, missing, visit) == wi::walk_state::waiting);
    BOOST_TEST(walk.resume(3, 7, 1).error() == error::conflict);
    BOOST_TEST(walk.pending_parent() && walk.pending_ordinal() == 0);
    walk.cancel();
    walk.cancel();
    BOOST_TEST(walk.step(3, 2, missing, visit) == wi::walk_state::cancelled);
    BOOST_TEST(!slots[0].vertex);
}

void cycle_error() {
    std::array<wi::graph_vertex, 1> vertices{};
    wi::graph_edge loop;
    wi::linked_graph graph;
    if (!BOOST_TEST(graph.bind(vertices))) {
        return;
    }
    BOOST_TEST(graph.connect(0, 1, loop).error() == error::invalid_parameters);
    BOOST_TEST(graph.connect(0, 0, loop));
    auto const observe = [](wi::visit_phase phase, std::size_t, auto) -> result<bool> {
        if (phase == wi::visit_phase::cycle) {
            return error::stale;
        }
        return true;
    };
    std::array<wi::graph_frame<wi::linked_graph, std::size_t>, 1> frames{};
    std::array<boost::default_color_type, 1> colors{boost::white_color};
    auto const visit =
        wi::visit_graph(graph, std::size_t{}, colors.data(), observe, std::span(frames));
    BOOST_TEST(!visit && visit.error() == error::stale);
    BOOST_TEST(!frames[0] && colors[0] == boost::white_color && graph.size() == 1);
}
}  // namespace

int main() {
    limits();
    geometry();
    witnesses();
    interrupted_cursor();
    cycle_error();
    return boost::report_errors();
}
