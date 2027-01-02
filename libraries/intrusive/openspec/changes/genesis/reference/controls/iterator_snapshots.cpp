// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// ELM-006. Observe the saved result before touching a second iterator. A
// second dereference could otherwise restore shared scratch and hide a defect.
#include <webcpp/intrusive/graph.hpp>
#include <webcpp/intrusive/tree.hpp>

#include <array>
#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <tuple>

namespace {
namespace wi = webcpp::intrusive;

template <std::ranges::forward_range Range, class Snapshot>
void retain(Range&& sequence, Snapshot snapshot) {
    auto cursor = std::ranges::begin(sequence);
    auto const last = std::ranges::end(sequence);
    while (cursor != last) {
        auto const& saved = *cursor;
        auto const before = snapshot(saved);
        auto const old = cursor++;
        BOOST_TEST(snapshot(saved) == before);
        BOOST_TEST(snapshot(*old) == before);
        if constexpr (std::ranges::bidirectional_range<Range>) {
            auto retry = cursor;
            BOOST_TEST(snapshot(*--retry) == before);
        }
    }
}

void graph_indices() {
    std::array<wi::graph_vertex, 9> records{};
    wi::linked_graph graph;
    if (!BOOST_TEST(graph.bind(records))) {
        return;
    }
    auto const [first, last] = vertices(graph);
    retain(std::ranges::subrange(first, last), [](std::size_t index) { return index; });
}

void levels_and_peaks() {
    std::array<wi::dense_slot<unsigned>, 31> records{};
    std::array<std::optional<unsigned>, 31> slots{};
    wi::basic_mmr<unsigned> mountains(slots);
    for (unsigned n = 1; n <= 16; ++n) {
        auto dense = wi::basic_dense_tree<unsigned>::bind(n, records);
        if (!BOOST_TEST(dense)) {
            return;
        }
        retain(dense->levels(), [](auto row) {
            std::array<std::size_t, 17> positions{};
            for (auto id : row) {
                if (!BOOST_TEST(positions[0] < positions.size() - 1))
                    break;
                positions[++positions[0]] = id;
            }
            return positions;
        });
        auto add = [](std::uint64_t, unsigned a, unsigned b) -> boost::system::result<unsigned> {
            return a + b;
        };
        if (!BOOST_TEST(mountains.append(n, add))) {
            return;
        }
        retain(mountains.peaks(), [](auto const& peak) {
            return std::tuple{peak.at.height, peak.at.offset, peak.value, &peak.value};
        });
    }
}
}  // namespace

int main() {
    graph_indices();
    levels_and_peaks();
    return boost::report_errors();
}
