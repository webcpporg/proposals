// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Ordered local incidence traversal by argument-dependent lookup. */
#ifndef WEBCPP_INTRUSIVE_ALGORITHM_FOR_EACH_OUT_EDGE_HPP
#define WEBCPP_INTRUSIVE_ALGORITHM_FOR_EACH_OUT_EDGE_HPP
#include <webcpp/intrusive/config.hpp>

#include <boost/system/result.hpp>
#include <concepts>
#include <functional>
#include <type_traits>

namespace webcpp::intrusive {
/**
    Visit outgoing edges of one vertex in the order provided by the graph.

    The algorithm obtains a single iterator pair with `out_edges(vertex_id, graph_value)`. For each
    descriptor it calls the visitor with that descriptor and `target(edge_id, graph_value)`. Both
    graph operations use argument-dependent lookup. No vertex list, color map or traversal stack is
    needed.

    Each incidence, including each parallel edge and self-loop, produces one call unless the visitor
    reports an error. A vertex with no outgoing edges succeeds without invoking the visitor. Time is
    linear in the inspected incidences for constant-time iteration and target access, plus visitor
    cost. Auxiliary space is constant.

    @tparam Graph Type supporting infallible local incidence and target lookup.
    @tparam Vertex Descriptor accepted by the graph.
    @tparam Visitor Callable returning `boost::system::result<void>`.
    @param graph_value Graph borrowed for the duration of the visit.
    @param vertex_id Valid source descriptor in this graph.
    @param visit_edge Callback receiving the edge and its target. References to either argument are
        valid only during the call.
    @pre Keep the graph and incidence iterators valid and unchanged throughout the visit.
    @return Success or the first callback error. Earlier callback effects are retained.
*/
template <class Graph, class Vertex, class Visitor>
    requires requires(Graph const& graph_value, Vertex vertex_id, Visitor& visit_edge) {
        requires requires(decltype(out_edges(vertex_id, graph_value))& edge_pair,
                          std::remove_reference_t<decltype(*edge_pair.first)>& edge_id) {
            { edge_pair.first != edge_pair.second } -> std::convertible_to<bool>;
            ++edge_pair.first;
            {
                std::invoke(visit_edge, edge_id, target(edge_id, graph_value))
            } -> std::same_as<boost::system::result<void>>;
        };
    }
[[nodiscard]] boost::system::result<void> for_each_out_edge(Graph const& graph_value,
                                                            Vertex vertex_id,
                                                            Visitor&& visit_edge) {
    auto edge_pair = out_edges(vertex_id, graph_value);
    for (; edge_pair.first != edge_pair.second; ++edge_pair.first) {
        auto&& edge_id = *edge_pair.first;
        if (auto const visit_result =
                std::invoke(visit_edge, edge_id, target(edge_id, graph_value));
            !visit_result) {
            return visit_result.error();
        }
    }
    return {};
}
}  // namespace webcpp::intrusive
#endif
