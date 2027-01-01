// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/algorithm/for_each_out_edge.hpp>
#include <webcpp/intrusive/algorithm/forest.hpp>
#include <webcpp/intrusive/algorithm/sparse.hpp>
#include <webcpp/intrusive/cursor.hpp>
#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/geometry.hpp>
#include <webcpp/intrusive/graph.hpp>
#include <webcpp/intrusive/linked_tree.hpp>

#include <boost/concept/assert.hpp>
#include <boost/core/lightweight_test.hpp>
#include <boost/graph/graph_concepts.hpp>
#include <boost/intrusive/bs_set_hook.hpp>
#include <boost/system/result.hpp>

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <optional>
#include <ranges>
#include <string>
#include <utility>

namespace {
namespace wi = webcpp::intrusive;
using boost::system::result;

struct row {
    unsigned bytes;
};

struct source {
    std::array<row, 3> data{{{17}, {23}, {2}}};
    std::size_t current{};
    std::array<unsigned, 3> reads{};
};

struct end_of_rows {};

struct input {
    using value_type = row;
    using difference_type = std::ptrdiff_t;
    source* stream;

    row const& operator*() const {
        ++stream->reads[stream->current];
        return stream->data[stream->current];
    }

    input& operator++() {
        ++stream->current;
        return *this;
    }

    void operator++(int) { ++*this; }

    bool operator==(end_of_rows) const { return stream->current == stream->data.size(); }
};

static_assert(std::input_iterator<input> && !std::forward_iterator<input>);
static_assert(std::sentinel_for<end_of_rows, input>);

void stream_copy() {
    source records{};
    auto values =
        std::ranges::subrange(input{&records}, end_of_rows{}) | std::views::transform(&row::bytes);
    std::array<unsigned, 5> out{8, 0, 0, 0, 9};
    auto progress = std::ranges::copy(values, out.begin() + 1);
    BOOST_TEST(progress.in == values.end() && progress.out == out.end() - 1);
    BOOST_TEST((out == std::array{8u, 17u, 23u, 2u, 9u}));
    BOOST_TEST((records.reads == std::array{1u, 1u, 1u}));
    BOOST_TEST(records.current == records.data.size());
}

struct record : boost::intrusive::bs_set_base_hook<> {};

void temporary_range() {
    using tree = wi::linked_tree<record>;
    auto any = [](auto const&) { return true; };
    auto first = std::ranges::find_if(tree{}, any);
    auto second = std::ranges::find_if(std::array{1, 2}, any);
    static_assert(std::same_as<decltype(first), std::ranges::dangling>);
    static_assert(std::same_as<decltype(second), std::ranges::dangling>);
    record item;
    tree index;
    if (!BOOST_TEST(index.link_root(item)))
        return;
    auto cursor = std::ranges::find_if(index.walk(wi::walk_order::preorder), any);
    BOOST_TEST(cursor != index.end() && &*cursor == &item);
}

template <class Graph>
concept local_visit = requires(Graph const& graph) {
    wi::for_each_out_edge(graph, std::size_t{}, [](auto, auto) -> result<void> { return {}; });
};

BOOST_CONCEPT_ASSERT((boost::IncidenceGraphConcept<wi::linked_graph>));

void indexed_edges() {
    constexpr std::array raw{std::pair{1u, 2u}, std::pair{0u, 2u}, std::pair{0u, 2u}};
    static_assert(!local_visit<decltype(raw)>);
    static_assert(local_visit<wi::linked_graph>);
    std::array<wi::graph_vertex, 3> vertices{};
    std::array<wi::graph_edge, 3> links{};
    wi::linked_graph index;
    if (!BOOST_TEST(index.bind(vertices)))
        return;
    for (std::size_t i = 0; i < raw.size(); ++i)
        if (!BOOST_TEST(index.connect(raw[i].first, raw[i].second, links[i])))
            return;
    std::array<unsigned, 3> visits{};
    for (std::size_t i = 0; i < vertices.size(); ++i) {
        auto each = wi::for_each_out_edge(index, i, [&](auto edge, auto target) -> result<void> {
            auto ordinal = static_cast<std::size_t>(edge - links.data());
            BOOST_TEST(raw[ordinal].first == i && raw[ordinal].second == target);
            ++visits[ordinal];
            return {};
        });
        BOOST_TEST(each);
    }
    BOOST_TEST((visits == std::array{1u, 1u, 1u}));
    BOOST_TEST(out_degree(0, index) == 2);
}

void position_limits() {
    constexpr auto bits = std::numeric_limits<std::size_t>::digits;
    constexpr auto max = std::numeric_limits<std::size_t>::max();
    constexpr std::size_t count = std::size_t{1} << (bits - 1);
    constexpr wi::perfect_tree shape(count);
    static_assert(shape.size() == max && shape.leaf(count - 1) == max - 1);
    static_assert(!shape.leaf(count) && !shape.right(max));
    BOOST_TEST(shape.path_steps(max - 1).size() == bits - 1);
    BOOST_TEST(shape.distance(0, max - 1) == 2 * (bits - 1));
    BOOST_TEST(wi::forest_encode(63, {63, 0}) == std::numeric_limits<std::uint64_t>::max() - 1);
    BOOST_TEST(wi::forest_encode(64, {64, 0}).error() == wi::error::invalid_parameters);
    BOOST_TEST(wi::forest_encode(63, {63, 1}).error() == wi::error::invalid_parameters);
    BOOST_TEST((wi::sparse_storage_size<7, std::uint8_t>(128) == 255u));
    BOOST_TEST((wi::sparse_storage_size<8, std::uint8_t>(129).error() == wi::error::overflow));
}

struct traversal {
    std::string links;
    unsigned bytes{};
    unsigned entries{};
    bool operator==(traversal const&) const = default;
};

traversal walk(bool wait, std::size_t budget) {
    std::array<wi::walk_frame<unsigned>, 3> frames{};
    wi::depth_first_cursor<unsigned> cursor(0, 12, frames, budget);
    traversal log{};
    unsigned calls = 0, requests = 0;
    auto next = [&](unsigned parent, std::size_t ordinal) -> result<std::optional<unsigned>> {
        ++calls;
        if (parent == 0 && ordinal < 2) {
            log.links += ordinal == 0 ? 'a' : 'b';
            return 1u;
        }
        if (parent == 1 && ordinal == 0) {
            if (wait && !requests)
                return wi::error::missing_node;
            log.links += 'c';
            return 2u;
        }
        return std::nullopt;
    };
    auto visit = [&](unsigned vertex, bool entering) -> result<wi::walk_control> {
        ++calls;
        if (entering) {
            ++log.entries;
            if (vertex == 2)
                log.bytes += 17;
        }
        return wi::walk_control::next;
    };
    for (unsigned i = 0; i < 32 && !cursor.terminal(); ++i) {
        auto before = calls;
        auto quota = 1u + i % 2;
        auto state = cursor.step(12, quota, next, visit);
        BOOST_TEST(calls - before <= quota);
        if (state == wi::walk_state::waiting) {
            BOOST_TEST(cursor.pending_parent() && *cursor.pending_parent() == 1 &&
                       cursor.pending_ordinal() == 0);
            ++requests;
            BOOST_TEST(cursor.resume(12, 1, 0));
        }
    }
    BOOST_TEST(cursor.terminal() && requests == static_cast<unsigned>(wait));
    auto before = calls;
    auto result = cursor.step(12, 100, next, visit);
    BOOST_TEST(calls == before);
    if (budget == 5)
        BOOST_TEST(result == wi::walk_state::complete);
    else
        BOOST_TEST(result.error() == wi::error::depth_exceeded);
    return log;
}

void resume_aliases() {
    auto complete = walk(false, 5);
    BOOST_TEST((complete == traversal{"acbc", 34, 5}));
    BOOST_TEST(walk(true, 5) == complete);
    BOOST_TEST((walk(true, 4) == traversal{"acbc", 17, 4}));
}
}  // namespace

int main() {
    stream_copy();
    temporary_range();
    indexed_edges();
    position_limits();
    resume_aliases();
    auto status = boost::report_errors();
    if (!status)
        for (auto id : {"TOP-STL-001", "TOP-STL-004", "TOP-BGL-010", "TOP-TRE-010", "TOP-APP-005",
                        "TOP-CUR-008"})
            std::printf("PASS %s\n", id);
    return status;
}
