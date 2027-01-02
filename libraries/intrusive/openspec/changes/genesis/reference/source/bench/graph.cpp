// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/geometry.hpp>
#include <webcpp/intrusive/graph.hpp>

#include <boost/graph/adjacency_list.hpp>
#include <boost/graph/breadth_first_search.hpp>
#include <boost/property_map/property_map.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <span>
#include <string_view>
#include <vector>

namespace {
namespace wi = webcpp::intrusive;

// With initially white colors, BGL enqueues each descriptor at most once.
struct queue_buffer {
    std::span<std::size_t> data;
    std::size_t head = 0, tail = 0, peak = 0;

    void push(std::size_t id) {
        data[tail++] = id;
        peak = (std::max)(peak, tail - head);
    }

    void pop() { ++head; }

    [[nodiscard]] std::size_t top() const { return data[head]; }

    [[nodiscard]] bool empty() const { return head == tail; }
};

struct counts {
    std::uint64_t checksum = 0;
    std::size_t reached = 0, examined = 0;

    void add(std::size_t id) { checksum += static_cast<std::uint64_t>(id + 1) * (++reached); }

    bool operator==(counts const&) const = default;
};

struct observer : boost::default_bfs_visitor {
    counts& state;

    template <class Graph>
    void discover_vertex(std::size_t id, Graph const& /*graph*/) const {
        state.add(id);
    }

    template <class Edge, class Graph>
    void examine_edge(Edge /*edge*/, Graph const& /*graph*/) const {
        ++state.examined;
    }
};

template <class Graph>
bool measure(Graph const& graph, char const* name, wi::perfect_tree shape, std::size_t record_bytes,
             bool timed) {
    counts reference;
    // Independent level-by-level enumeration of in-order numbers.
    for (std::size_t scale = shape.leaf_count(); scale; scale /= 2) {
        for (std::size_t index = scale - 1; index < shape.size(); index += 2 * scale) {
            reference.add(index);
        }
    }
    reference.examined = shape.size() - 1;
    std::vector<std::size_t> slots(shape.size());
    std::vector<boost::default_color_type> colors(shape.size());
    std::array<long long, 21> times{};
    for (std::size_t trial = 0; trial < (timed ? times.size() + 2 : 1); ++trial) {
        std::ranges::fill(colors, boost::white_color);
        counts observed;
        queue_buffer queue{.data = slots};
        auto const color_map =
            boost::make_iterator_property_map(colors.begin(), boost::identity_property_map{});
        auto const start = std::chrono::steady_clock::now();
        boost::breadth_first_visit(graph, shape.root(), queue, observer{{}, observed}, color_map);
        auto const elapsed = std::chrono::steady_clock::now() - start;
        if (!(observed == reference) || queue.peak != shape.leaf_count()) {
            return false;
        }
        if (trial >= 2) {
            times[trial - 2] =
                std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count();
        }
    }
    if (timed) {
        std::ranges::sort(times);
        std::printf("%s,%zu,%zu,%zu,%zu,%zu,", name, shape.leaf_count(), shape.size(),
                    reference.examined,
                    (slots.size() * sizeof(slots[0])) + (colors.size() * sizeof(colors[0])),
                    shape.leaf_count());
        if (record_bytes == std::numeric_limits<std::size_t>::max()) {
            std::printf("NA,");
        } else {
            std::printf("%zu,", record_bytes);
        }
        std::printf("%lld,%lld,%lld,%lld,%llu\n", times[0], times[10], times[19], times[20],
                    static_cast<unsigned long long>(reference.checksum));
    }
    return true;
}

bool compare(std::size_t leaves, bool timed) {
    wi::perfect_tree const geometry(leaves);
    std::vector<wi::graph_vertex> vertices(geometry.size());
    std::vector<wi::graph_edge> edges(geometry.size() - 1);
    wi::linked_graph index;
    boost::adjacency_list<> adjacency(geometry.size());
    if (!index.bind(vertices)) {
        return false;
    }
    for (auto const parent : geometry.nodes()) {
        for (auto child : {geometry.left(parent), geometry.right(parent)}) {
            if (child) {
                add_edge(parent, *child, adjacency);
                if (!index.connect(parent, *child, edges[index.size()])) {
                    return false;
                }
            }
        }
    }
    return measure(wi::as_graph(geometry), "implicit", geometry, 0, timed) &&
           measure(index, "linked", geometry,
                   (vertices.size() * sizeof(vertices[0])) + (edges.size() * sizeof(edges[0])),
                   timed) &&
           measure(adjacency, "adjacency_list", geometry, std::numeric_limits<std::size_t>::max(),
                   timed);
}
}  // namespace

int main(int argc, char** argv) {
    bool const timed = argc == 2 && std::string_view(argv[1]) == "--measure";
    if (timed) {
        std::puts(
            "model,leaves,vertices,edges,workspace_bytes,queue_peak,record_bytes,min_ns,median_ns,"
            "p95_ns,max_ns,checksum");
    }
    for (auto const count : {1U, 4U, 256U, 16384U}) {
        if (!timed && count > 256) {
            continue;
        }
        if (!compare(count, timed)) {
            return 1;
        }
    }
    return 0;
}
