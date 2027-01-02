// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Iterative directed traversal with a caller-owned stack and independent work limits. */
#ifndef WEBCPP_INTRUSIVE_ALGORITHM_VISIT_GRAPH_HPP
#define WEBCPP_INTRUSIVE_ALGORITHM_VISIT_GRAPH_HPP

#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/error.hpp>

#include <boost/assert.hpp>
#include <boost/graph/properties.hpp>
#include <boost/property_map/property_map.hpp>
#include <boost/system/result.hpp>

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <utility>

namespace webcpp::intrusive {
/**
    Choose how a depth-first walk handles a vertex reached along multiple paths.

    Both modes detect edges to active ancestors. They differ when an edge reaches a vertex whose
    earlier visit has already completed.
*/
enum class visit_mode {
    /** Examine each encountered edge but enter each reachable vertex at most once. */
    identity,
    /** Re-enter completed vertices for each path, repeating their descendants. */
    occurrences,
};

/**
    Identify a synchronous observer event during directed traversal.

    Entry and leave events refer to the current vertex. Examination and cycle events report the
    target of the edge.
*/
enum class visit_phase {
    /** The vertex is active and the observer may prune its outgoing edges. */
    enter,
    /** An outgoing edge is being examined, including one to a completed vertex. */
    examine,
    /** The examined edge reaches a vertex already on the active path. */
    cycle,
    /** The vertex is about to finish, including after a pruned entry. */
    leave,
};

/**
    Limit the total work of a graph traversal independently of its stack depth.

    Each limit defaults to the largest representable count. Reaching either bound is allowed.
    Attempting the next operation of that kind reports `error::overflow` before its notification.
*/
struct visit_limits {
    /** Maximum number of vertex entries, counting the starting vertex. */
    std::size_t expansions = std::numeric_limits<std::size_t>::max();
    /** Maximum number of outgoing edges examined across all entries. */
    std::size_t edges = std::numeric_limits<std::size_t>::max();
};

/**
    Measure a successful traversal including repeated occurrences.

    Use `peak` to size the frame span for another visit with the same traversal order, pruning and
    starting vertex.
*/
struct visit_counts {
    /** Vertices entered, counting repeated visits. */
    std::size_t expansions{};
    /** Outgoing edges examined, including parallel edges. */
    std::size_t edges{};
    /** Maximum number of frames occupied at once. */
    std::size_t peak{};
};

namespace detail {
/** A vertex with its remaining incidence pair. */
template <class Graph, class Vertex>
struct active_vertex {
    /** The current vertex descriptor. */
    Vertex vertex;
    /** Multipass iterators supplied by ADL. */
    decltype(out_edges(std::declval<Vertex>(), std::declval<Graph const&>())) links;
};

/** The value carried by an outgoing incidence cursor. */
template <class Graph, class Vertex>
using incidence_value =
    std::iter_value_t<decltype(std::declval<active_vertex<Graph, Vertex>>().links.first)>;
}  // namespace detail

/**
    Reserve one active vertex and its remaining outgoing edges for a depth-first visit.

    Default construction gives an empty slot. Provide a contiguous span of slots for the maximum
    active path, including its first vertex. The algorithm manages their lifetimes during the visit.

    @tparam Graph Directed graph providing an iterator pair through `out_edges`.
    @tparam Vertex Descriptor type stored by value in the frame.
*/
template <class Graph, class Vertex>
using graph_frame = std::optional<detail::active_vertex<Graph, Vertex>>;

namespace detail {
/** Keep active frames and the shared color map synchronized on every exit. */
template <class Graph, class Vertex, class ColorMap, std::size_t Extent>
struct visit_stack {
    /** External storage for active vertex occurrences. */
    std::span<graph_frame<Graph, Vertex>, Extent> slots;
    /** Client map tracking active and completed vertices. */
    ColorMap& colors;
    /** Length of the active path. */
    std::size_t count = 0;
    /** Accumulated counts for this traversal. */
    visit_counts totals{};

    /** Update the color and disengage the current frame. */
    void pop_frame(boost::default_color_type final_color) {
        using boost::put;
        auto& current_slot = slots[--count];
        if (current_slot) {
            put(colors, current_slot->vertex, final_color);
            current_slot.reset();
        }
    }

    /** Restore unfinished vertices to their unvisited state. */
    ~visit_stack() {
        while (count != 0) {
            pop_frame(boost::white_color);
        }
    }

    /** Finish an exhausted vertex or reserve one examination at the active top. */
    template <class Observer>
    [[nodiscard]] boost::system::result<bool> prepare_edge(Observer& on_event,
                                                           std::size_t edge_limit) {
        using edge_type = incidence_value<Graph, Vertex>;
        auto const& current = slots[count - 1];
        if (!current.has_value()) {
            return error::invalid_state;
        }
        if (current->links.first == current->links.second) {
            auto const finish_result = std::invoke(on_event, visit_phase::leave, current->vertex,
                                                   static_cast<edge_type const*>(nullptr));
            if (!finish_result) {
                return finish_result.error();
            }
            pop_frame(boost::black_color);
            return false;
        }
        if (totals.edges == edge_limit) {
            return error::overflow;
        }
        ++totals.edges;
        return true;
    }

    /** Mark a vertex active before the entry event and honor a pruning decision. */
    template <class Observer>
    [[nodiscard]] boost::system::result<void> push_vertex(Graph const& graph_value,
                                                          Vertex const& vertex_id,
                                                          Observer& on_event,
                                                          std::size_t expansion_limit) {
        using boost::put;
        using edge_type = incidence_value<Graph, Vertex>;
        if (totals.expansions == expansion_limit) {
            return error::overflow;
        }
        if (count == slots.size()) {
            return error::insufficient_capacity;
        }
        auto& next_slot = slots[count];
        if (next_slot) {
            return error::invalid_state;
        }
        next_slot.emplace(vertex_id, out_edges(vertex_id, graph_value));
        ++count;
        ++totals.expansions;
        totals.peak = std::max(count, totals.peak);
        put(colors, vertex_id, boost::gray_color);
        auto permit_descent = std::invoke(on_event, visit_phase::enter, vertex_id,
                                          static_cast<edge_type const*>(nullptr));
        if (!permit_descent) {
            return permit_descent.error();
        }
        if (!*permit_descent) {
            next_slot->links.first = next_slot->links.second;
        }
        return {};
    }
};
}  // namespace detail

/**
    Visit a directed graph in depth-first order with independent depth and work bounds.

    Each vertex receives `enter` and, on successful completion, `leave`. Returning false at entry
    skips all outgoing edges and still delivers the leave event. Other successful Boolean results
    are ignored. An observer error stops the visit immediately.

    For each outgoing edge the observer first receives `examine` with the target vertex. Reaching an
    active vertex also emits `cycle` and ends the visit. An already completed target is skipped in
    `identity` mode and entered again in `occurrences` mode. The latter can expand exponentially
    many paths in a directed acyclic graph. Use `work_limits` to bound this work separately from
    stack capacity.

    Vertices turn gray on entry and black after a successful leave. A failure restores currently
    active vertices to white and releases active frames. Other completed vertices stay black and
    delivered events remain observable. Reinitialize the map for a fresh traversal.

    The walk needs one frame per active vertex, including the start. With constant-time graph and
    map operations, time is linear in expansions plus examined edges, in addition to observer costs.
    The algorithm uses no recursion or internal allocation.

    @tparam Graph Directed graph with infallible multipass `out_edges` and `target` found by
        argument-dependent lookup.
    @tparam Vertex Vertex descriptor stored by value in each active frame.
    @tparam ColorMap Readable and writable Boost property map of `boost::default_color_type` whose
        copies share storage.
    @tparam Observer Callable returning `boost::system::result<bool>`.
    @tparam Extent Static frame span extent or `std::dynamic_extent`.
    @param graph_value Graph borrowed throughout the walk.
    @param start_id Valid vertex from which to start.
    @param color_map Colors initialized to white for all reachable vertices.
    @param on_event Callback receiving a phase, a vertex and a pointer to an edge descriptor. The
        pointer is null on enter and leave, and valid only during the call on examine and cycle.
    @param work_space Exclusive frame storage. An occupied slot is rejected when needed
        and left intact. Unused slots are never examined.
    @param visit_kind Whether to expand each vertex once or every occurrence.
    @param work_limits Inclusive bounds on entries and edge examinations.
    @pre Neither the caller nor the observer may change the graph, colors or frames during
        traversal. Map updates during cleanup must not throw.
    @return Visit counts on success or the first observer error. A back edge reports `error::cycle`
        unless its observer fails. Exhausting frames reports `error::insufficient_capacity` and
        exceeding a work limit reports `error::overflow`. An invalid mode reports
        `error::invalid_parameters`. A nonwhite start or inconsistent stack reports
        `error::invalid_state`.
*/
template <class Graph, class Vertex, class ColorMap, class Observer, std::size_t Extent>
    requires std::same_as<std::invoke_result_t<Observer&, visit_phase, Vertex const&,
                                               detail::incidence_value<Graph, Vertex> const*>,
                          boost::system::result<bool>>
[[nodiscard]] boost::system::result<visit_counts> visit_graph(
    Graph const& graph_value, Vertex start_id, ColorMap color_map, Observer&& on_event,
    std::span<graph_frame<Graph, Vertex>, Extent> work_space,
    visit_mode visit_kind = visit_mode::identity, visit_limits work_limits = {}) {
    using boost::get;
    using edge_type = detail::incidence_value<Graph, Vertex>;
    switch (visit_kind) {
        case visit_mode::identity:
        case visit_mode::occurrences: break;
        default: return error::invalid_parameters;
    }
    if (get(color_map, start_id) != boost::white_color) {
        return error::invalid_state;
    }

    detail::visit_stack<Graph, Vertex, ColorMap, Extent> vertex_stack{work_space, color_map};
    if (auto const push_result =
            vertex_stack.push_vertex(graph_value, start_id, on_event, work_limits.expansions);
        !push_result) {
        return push_result.error();
    }
    while (vertex_stack.count != 0) {
        auto const ready = vertex_stack.prepare_edge(on_event, work_limits.edges);
        if (!ready) {
            return ready.error();
        }
        if (!*ready) {
            continue;
        }
        auto& current_slot = work_space[vertex_stack.count - 1];
        BOOST_ASSERT(current_slot.has_value());
        auto& edge_pair = current_slot->links;
        edge_type const edge_id = *edge_pair.first;
        ++edge_pair.first;
        Vertex const next_id = target(edge_id, graph_value);
        auto const edge_result =
            std::invoke(on_event, visit_phase::examine, next_id, std::addressof(edge_id));
        if (!edge_result) {
            return edge_result.error();
        }
        auto const next_color = get(color_map, next_id);
        if (next_color == boost::gray_color) {
            auto const cycle_result =
                std::invoke(on_event, visit_phase::cycle, next_id, std::addressof(edge_id));
            return cycle_result ? make_error_code(error::cycle) : cycle_result.error();
        }
        if (next_color == boost::black_color && visit_kind == visit_mode::identity) {
            continue;
        }
        if (auto const push_result =
                vertex_stack.push_vertex(graph_value, next_id, on_event, work_limits.expansions);
            !push_result) {
            return push_result.error();
        }
    }
    return vertex_stack.totals;
}
}  // namespace webcpp::intrusive
#endif
