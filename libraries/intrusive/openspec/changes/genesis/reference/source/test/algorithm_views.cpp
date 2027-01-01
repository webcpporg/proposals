// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/algorithm/diff.hpp>
#include <webcpp/intrusive/algorithm/fold_hashes.hpp>
#include <webcpp/intrusive/algorithm/for_each_out_edge.hpp>
#include <webcpp/intrusive/algorithm/visit_graph.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/graph/properties.hpp>
#include <boost/system/result.hpp>

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <utility>

#if defined(WEBCPP_INTRUSIVE_DENSE_HPP) || defined(WEBCPP_INTRUSIVE_GRAPH_HPP) || \
    defined(WEBCPP_INTRUSIVE_LINKED_TREE_HPP)
#error "A free algorithm must not require a concrete tree or graph"
#endif

namespace {
namespace wi = webcpp::intrusive;
using boost::system::result;

struct mapped_index {
    using value_type = unsigned;
    std::map<std::size_t, unsigned> const& values;
    std::size_t extent;
    std::uint64_t context;

    [[nodiscard]] std::size_t leaf_count() const { return extent; }

    [[nodiscard]] std::uint64_t domain() const { return context; }

    [[nodiscard]] unsigned const* find(std::size_t index) const {
        auto const it = values.find(index);
        return it == values.end() ? nullptr : std::addressof(it->second);
    }
};

struct columns {
    using value_type = unsigned;
    std::array<unsigned, 7> values;
    std::array<bool, 7> dirty{};
    std::size_t extent = 4;
    std::uint64_t context = 9;
    mutable std::array<unsigned, 7> reads{};

    [[nodiscard]] std::size_t leaf_count() const { return extent; }

    [[nodiscard]] std::uint64_t domain() const { return context; }

    [[nodiscard]] unsigned const* find(std::size_t index) const {
        if (index >= values.size()) {
            return nullptr;
        }
        ++reads[index];
        return dirty[index] ? nullptr : &values[index];
    }
};

struct mutable_lookup {
    using value_type = unsigned;
    [[nodiscard]] std::size_t leaf_count() const;
    [[nodiscard]] unsigned domain() const;
    unsigned const* find(std::size_t&) const;
};

static_assert(!wi::commitment_view<mutable_lookup>);

void compare_views() {
    // Ordered pair function 10 * left + right. Leaf ordinal 2 changes from 3 to 9.
    std::map<std::size_t, unsigned> storage{
        {0, 1}, {1, 12}, {2, 2}, {3, 154}, {4, 3}, {5, 34}, {6, 4},
    };
    mapped_index old{.values = storage, .extent = 4, .context = 9};
    columns fresh{.values = {1, 12, 2, 214, 9, 94, 4}};
    unsigned calls = 0;
    auto const changed = [&](std::size_t ordinal, unsigned value) -> result<void> {
        ++calls;
        BOOST_TEST(ordinal == 2 && value == 9);
        return {};
    };
    auto const count = wi::diff(old, fresh, changed);
    BOOST_TEST(count == 5u && calls == 1);
    BOOST_TEST((fresh.reads == std::array<unsigned, 7>{0, 1, 0, 1, 1, 1, 1}));
    auto const fail = [](std::size_t, unsigned) -> result<void> { return wi::error::stale; };
    BOOST_TEST(wi::diff(fresh, old, fail).error() == wi::error::stale);
    BOOST_TEST(wi::diff(old, old, fail) == 1u);
    fresh.dirty[4] = true;
    BOOST_TEST(wi::diff(old, fresh, changed).error() == wi::error::missing_node);
    old.context = 10;
    BOOST_TEST(wi::diff(old, fresh, changed).error() == wi::error::conflict);
    old.context = 9;
    old.extent = 3;
    BOOST_TEST(wi::diff(old, fresh, changed).error() == wi::error::conflict);
    fresh.extent = 3;
    fresh.dirty[4] = false;
    fresh.values = {1, 12, 2, 155, 3, 35, 5};
    BOOST_TEST(wi::diff(old, fresh, changed).error() == wi::error::conflict);
    old.extent = 0;
    fresh.extent = 0;
    BOOST_TEST(wi::diff(old, fresh, changed).error() == wi::error::invalid_parameters);
    old.extent = std::numeric_limits<std::size_t>::max();
    fresh.extent = old.extent;
    BOOST_TEST(wi::diff(old, fresh, changed).error() == wi::error::overflow);
    BOOST_TEST_EQ(calls, 1u);
    old.extent = std::bit_floor(old.extent);
    storage.emplace(old.extent - 1, 1u);
    BOOST_TEST(wi::diff(old, old, fail) == 1u);
}

void ordered_prefix() {
    columns const before{.values = {1, 12, 2, 154, 3, 34, 4}};
    columns const after{.values = {1, 13, 3, 165, 3, 35, 5}};
    std::array<std::size_t, 2> visited{};
    std::size_t progress = 0;
    auto const stop = [&](std::size_t ordinal, unsigned) -> result<void> {
        if (progress == visited.size()) {
            return wi::error::overflow;
        }
        visited[progress++] = ordinal;
        if (progress == 2) {
            return wi::error::stale;
        }
        return {};
    };
    BOOST_TEST(wi::diff(before, after, stop).error() == wi::error::stale);
    BOOST_TEST((visited == std::array<std::size_t, 2>{1, 3}));
}

struct local_edges {
    std::array<unsigned, 2> targets{2, 1};
};

auto out_edges(unsigned vertex_id, local_edges const& graph) {
    auto const* end = graph.targets.data() + graph.targets.size();
    return std::pair{vertex_id == 0 ? graph.targets.data() : end, end};
}

unsigned target(unsigned edge_id, local_edges const& /*unused*/) {
    return edge_id;
}

// A readable incidence without increment cannot support a traversal.
struct fixed_edge {
    unsigned operator*() const;
    bool operator==(fixed_edge const&) const = default;
};

struct no_increment {};

[[maybe_unused]] std::pair<fixed_edge, fixed_edge> out_edges(unsigned /*unused*/,
                                                             no_increment const& /*unused*/) {
    return {};
}

[[maybe_unused]] unsigned target(unsigned edge_id, no_increment const& /*unused*/) {
    return edge_id;
}

template <class Graph>
concept can_walk = requires(Graph const& graph, result<void> (*visit)(unsigned, unsigned)) {
    wi::for_each_out_edge(graph, 0u, visit);
};
static_assert(can_walk<local_edges> && !can_walk<no_increment>);

using unsafe_lookup = result<std::optional<unsigned>> (*)(unsigned, std::size_t&);
static_assert(!wi::child_lookup<unsafe_lookup, unsigned>);

template <class Append, class Finish, class Emit>
concept can_fold = requires(result<std::optional<unsigned>> (*lookup)(unsigned, std::size_t),
                            result<unsigned> (*start)(unsigned), Append add, Finish finish,
                            Emit emit, std::span<wi::fold_frame<unsigned, unsigned>> frames) {
    wi::fold_hashes(0u, lookup, start, add, finish, emit, frames);
};
using action = result<void> (*)(unsigned, unsigned);
using reduce_value = result<unsigned> (*)(unsigned, unsigned);
using bad_action = void (*)(unsigned, unsigned);
static_assert(can_fold<action, reduce_value, action>);
static_assert(!can_fold<bad_action, reduce_value, action>);
static_assert(!can_fold<action, bad_action, action>);
static_assert(!can_fold<action, reduce_value, bad_action>);

void incidence() {
    local_edges graph;
    unsigned order = 0;
    auto const collect = [&](unsigned, unsigned child) -> result<void> {
        order = (order * 10) + child;
        return {};
    };
    BOOST_TEST(wi::for_each_out_edge(graph, 0u, collect));
    BOOST_TEST_EQ(order, 21u);
    order = 0;
    auto observer = [&](wi::visit_phase phase, unsigned vertex, unsigned const*) -> result<bool> {
        if (phase == wi::visit_phase::enter) {
            order = (10 * order) + vertex;
        }
        return true;
    };
    std::array<boost::default_color_type, 3> colors{};
    std::array<wi::graph_frame<local_edges, unsigned>, 2> stack{};
    auto visited = wi::visit_graph(graph, 0u, colors.data(), observer, std::span(stack));
    BOOST_TEST(visited && visited->expansions == 3 && visited->edges == 2 && order == 21);
    std::array<wi::fold_frame<unsigned, unsigned>, 2> frames{};
    auto const query = [&](unsigned vertex,
                           std::size_t ordinal) -> result<std::optional<unsigned>> {
        if (vertex == 0 && ordinal < graph.targets.size()) {
            return graph.targets[ordinal];
        }
        return std::nullopt;
    };
    auto start = [](unsigned vertex) -> result<unsigned> { return vertex; };
    auto const add = [](unsigned& state, unsigned child) -> result<void> {
        state = (10 * state) + child;
        return {};
    };
    auto const finish = [](unsigned, unsigned state) -> result<unsigned> { return state; };
    auto const emit = [](unsigned, unsigned) -> result<void> { return {}; };
    BOOST_TEST(wi::fold_hashes(0u, query, start, add, finish, emit, std::span(frames)) == 21u);
}

static_assert(wi::commitment_view<mapped_index> && wi::commitment_view<columns>);
static_assert(!wi::commitment_view<local_edges>);

template <class Sink>
concept accepts_sink = requires(mapped_index const& old, columns const& fresh, Sink& sink) {
    wi::diff(old, fresh, sink);
};

static_assert(accepts_sink<result<void> (*)(std::size_t, unsigned)>);
static_assert(!accepts_sink<void (*)(std::size_t, unsigned)>);

void run_tests() {
    compare_views();
    ordered_prefix();
    incidence();
}
}  // namespace

int main() {
#ifdef WEBCPP_HAS_EXCEPTIONS
    try {
        run_tests();
    } catch (...) {
        BOOST_ERROR("exception while testing external views");
    }
#else
    run_tests();
#endif
    return boost::report_errors();
}
