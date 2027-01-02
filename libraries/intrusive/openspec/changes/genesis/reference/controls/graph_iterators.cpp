// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// ELM-005. Compare the same valid forward operations on both header sets.
#include <webcpp/intrusive/graph.hpp>

#include <array>
#include <cstddef>
#include <cstdio>

namespace wi = webcpp::intrusive;
using graph = wi::linked_graph;

extern "C" std::size_t vertex_sum(graph const& view) {
    std::size_t total = 0;
    auto [first, last] = vertices(view);
    for (; first != last; ++first)
        total += *first;
    return total;
}

extern "C" std::size_t target_sum(graph const& view, std::size_t index) {
    std::size_t total = 0;
    auto [first, last] = out_edges(index, view);
    for (; first != last; ++first)
        total += target(*first, view);
    return total;
}

int main() {
    std::array<wi::graph_vertex, 4> nodes{};
    std::array<wi::graph_edge, 3> edges{};
    graph view;
    if (!view.bind(nodes) || !view.connect(1, 1, edges[0]) || !view.connect(1, 2, edges[1]) ||
        !view.connect(1, 2, edges[2]))
        return 1;
    if (vertex_sum(view) != 6 || target_sum(view, 1) != 5 || target_sum(view, 0) != 0)
        return 2;
    std::printf("vertex %zu outgoing %zu incoming %zu\n", sizeof(graph::vertex_iterator),
                sizeof(graph::out_edge_iterator), sizeof(graph::in_edge_iterator));
}
