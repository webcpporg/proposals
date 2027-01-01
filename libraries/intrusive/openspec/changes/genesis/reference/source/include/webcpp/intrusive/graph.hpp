// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Borrowed incidence models for Boost.Graph and local ADL traversal. */
#ifndef WEBCPP_INTRUSIVE_GRAPH_HPP
#define WEBCPP_INTRUSIVE_GRAPH_HPP

#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/algorithm/for_each_out_edge.hpp>
#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/geometry.hpp>
#include <webcpp/intrusive/linked_tree.hpp>

#include <boost/graph/graph_traits.hpp>
#include <boost/intrusive/list.hpp>
#include <boost/intrusive/list_hook.hpp>
#include <boost/intrusive/options.hpp>
#include <boost/iterator/counting_iterator.hpp>
#include <boost/iterator/transform_iterator.hpp>
#include <boost/system/result.hpp>

#include <array>
#include <concepts>
#include <cstddef>
#include <iterator>
#include <limits>
#include <memory>
#include <span>
#include <utility>

namespace webcpp::intrusive {

class linked_graph;

/**
    Provide both incidence hooks for one directed edge.

    Supply a separate record for each edge, including parallel edges with equal endpoints. The
    record address is the edge descriptor and can key an external property map. Keep it alive and
    immobile while connected. Disconnect the edge or clear the graph before destroying it.

    An edge can belong to only one graph at a time. Disconnecting releases both hooks so that the
    record can later represent a different connection.
*/
class graph_edge {
    friend class linked_graph;
    friend class graph_vertex;
    using hook_type = boost::intrusive::list_member_hook<>;
    hook_type outgoing_;
    hook_type incoming_;
    linked_graph const* owner_{};
    std::size_t from_{};
    std::size_t to_{};

public:
    /** Construct an edge with both incidence hooks available. */
    graph_edge() = default;
    /** Edge identity requires a stable address. */
    graph_edge(graph_edge const&) = delete;
    /** Assignment would invalidate the incidence lists. */
    graph_edge& operator=(graph_edge const&) = delete;

    /**
        Read the source index in constant time.

        @pre This edge is connected.
        @return The source vertex index within the current graph binding.
    */
    [[nodiscard]] std::size_t from() const noexcept { return from_; }

    /**
        Read the destination index in constant time.

        @pre This edge is connected.
        @return The target vertex index within the current graph binding.
    */
    [[nodiscard]] std::size_t to() const noexcept { return to_; }
};

/**
    Provide the outgoing and incoming list heads for one vertex.

    Place vertex records in contiguous storage and lend the entire span to `linked_graph::bind`. A
    vertex can belong to only one binding. The graph borrows each record until reset or destruction,
    including isolated vertices.
*/
class graph_vertex {
    friend class linked_graph;
    template <graph_edge::hook_type graph_edge::* Member>
    using incidence = boost::intrusive::list<
        graph_edge, boost::intrusive::member_hook<graph_edge, graph_edge::hook_type, Member>>;
    using outgoing = incidence<&graph_edge::outgoing_>;
    using incoming = incidence<&graph_edge::incoming_>;
    outgoing outgoing_;
    incoming incoming_;
    linked_graph const* owner_{};

public:
    /** Create an unused vertex. */
    graph_vertex() = default;
    /** A copied list head would duplicate membership. */
    graph_vertex(graph_vertex const&) = delete;
    /** Assignment would invalidate the incidence lists. */
    graph_vertex& operator=(graph_vertex const&) = delete;
};

namespace detail {
/** Return a stable descriptor without copying the edge or the hook. */
struct edge_address {
    /** Obtain the descriptor by taking the address of the connected record. */
    graph_edge const* operator()(graph_edge const& edge_value) const noexcept {
        return std::addressof(edge_value);
    }
};

/** Support local bidirectional incidence and global vertex enumeration. */
struct linked_traversal : boost::bidirectional_graph_tag, boost::vertex_list_graph_tag {};

/** Return the interval of record addresses of an external list. */
template <class List>
auto edge_range(List const& edge_list) {
    return std::pair{
        boost::make_transform_iterator(edge_list.begin(), edge_address{}),
        boost::make_transform_iterator(edge_list.end(), edge_address{}),
    };
}
}  // namespace detail

/**
    Maintain a directed graph over caller-owned vertex and edge records.

    Bind a contiguous span of vertices and connect separate edge records. Vertex descriptors are
    zero-based indices within that binding. Edge descriptors are record addresses, which distinguish
    parallel edges. A loop occupies one outgoing and one incoming hook on the same vertex.

    The graph provides the Boost.Graph bidirectional incidence and vertex list interfaces. Call
    `vertices`, `out_edges` and `in_edges` through argument-dependent lookup. Queries assume valid
    descriptors for this binding and take constant time to obtain counts or iterator pairs.
    Iteration takes time linear in the returned sequence. No global edge list is required.

    Keep all bound vertices and connected edges at stable addresses until released. Connecting an
    edge preserves existing descriptors and iterators. Disconnecting invalidates the removed edge
    descriptor and iterators pointing to it. Clearing keeps vertex descriptors valid. Resetting or
    destroying the graph invalidates all descriptors and iterators. No operation allocates or
    destroys records.
*/
class linked_graph {
    std::span<graph_vertex> vertices_;
    std::size_t count_{};
    bool bound_{};

public:
    /** Zero-based index in the currently bound vertex span. */
    using vertex_descriptor = std::size_t;
    /** Read-only pointer identifying a connected edge record. */
    using edge_descriptor = graph_edge const*;
    /** Bidirectional incidence on directed edges. */
    using directed_category = boost::bidirectional_tag;
    /** Distinct records can connect the same endpoints. */
    using edge_parallel_category = boost::allow_parallel_edge_tag;
    /** Boost.Graph traversal categories for vertex enumeration and both incidence directions. */
    using traversal_category = detail::linked_traversal;
    /** Counting iterator over consecutive indices of bound vertices. */
    using vertex_iterator = boost::counting_iterator<std::size_t>;
    /** Iterator yielding outgoing edge addresses in connection order. */
    using out_edge_iterator =
        boost::transform_iterator<detail::edge_address, graph_vertex::outgoing::const_iterator>;
    /** Iterator yielding incoming edge addresses in connection order. */
    using in_edge_iterator =
        boost::transform_iterator<detail::edge_address, graph_vertex::incoming::const_iterator>;
    /** The type of a vertex count. */
    using vertices_size_type = std::size_t;
    /** The type of an incidence count. */
    using degree_size_type = std::size_t;
    /** The type of the number of edges. */
    using size_type = std::size_t;

    /** Construct an unbound graph with no vertices or edges. */
    linked_graph() = default;
    /** A graph cannot duplicate ownership of list hooks. */
    linked_graph(linked_graph const&) = delete;
    /** Preserve the association between records and index. */
    linked_graph& operator=(linked_graph const&) = delete;

    /**
        Disconnect all edges and release the vertex binding.

        The records must remain alive until released. Destruction takes time linear in the number of
        vertices plus the number of edges.
    */
    ~linked_graph() { reset(); }

    /**
        Obtain the reserved invalid vertex descriptor.

        @return The largest representable vertex index, outside every valid binding.
    */
    [[nodiscard]] static constexpr vertex_descriptor null_vertex() noexcept {
        return std::numeric_limits<vertex_descriptor>::max();
    }

    /**
        Assign vertex indices to an exclusive span in linear time.

        The graph checks the entire span before claiming any record. An empty span is a valid
        binding and still requires `reset` before another bind.

        @param vertex_storage Contiguous vertex records that remain alive and immobile until reset
            or graph destruction.
        @return Success, `error::invalid_state` if already bound, or `error::already_linked` if a
            vertex is in use.
        @post Success binds the vertices in span order with no edges. A reported error changes
            neither the graph nor any vertex.
    */
    [[nodiscard]] boost::system::result<void> bind(std::span<graph_vertex> vertex_storage) {
        if (bound_) {
            return error::invalid_state;
        }
        for (auto const& vertex_item : vertex_storage) {
            if (vertex_item.owner_ != nullptr) {
                return error::already_linked;
            }
        }
        vertices_ = vertex_storage;
        bound_ = true;
        for (auto& vertex_item : vertices_) {
            vertex_item.owner_ = this;
        }
        return {};
    }

    /**
        Append one directed edge to both incidence lists in constant time.

        The two endpoints may coincide. Parallel edges require distinct records. Connecting
        preserves the order of previously linked edges.

        @param source_id Index of the originating vertex in the current binding.
        @param target_id Index of the destination vertex in the current binding.
        @param edge_value Edge record kept at its address until disconnection.
        @return Success, `error::invalid_parameters` for an endpoint outside the binding,
            `error::already_linked` for a record in use, or `error::overflow` if another edge could
            exceed the representable combined degree.
        @post On success the record address identifies the new edge. A reported error leaves both
            lists and the count unchanged.
    */
    [[nodiscard]] boost::system::result<void> connect(vertex_descriptor source_id,
                                                      vertex_descriptor target_id,
                                                      graph_edge& edge_value) {
        if (source_id >= vertices_.size() || target_id >= vertices_.size()) {
            return error::invalid_parameters;
        }
        if (edge_value.owner_ != nullptr) {
            return error::already_linked;
        }
        if (count_ == std::numeric_limits<size_type>::max() / 2) {
            return error::overflow;
        }
        edge_value.owner_ = this;
        edge_value.from_ = source_id;
        edge_value.to_ = target_id;
        vertices_[source_id].outgoing_.push_back(edge_value);
        vertices_[target_id].incoming_.push_back(edge_value);
        ++count_;
        return {};
    }

    /**
        Detach one specific edge from both incidence lists in constant time.

        Selecting the record by address leaves parallel edges intact. The removed record can be
        reused immediately. Its old descriptor and iterators pointing to it are invalidated.

        @param edge_value Live edge record to detach.
        @return Success, or `error::wrong_owner` without changes when the record is disconnected or
            belongs to another graph.
    */
    [[nodiscard]] boost::system::result<void> disconnect(graph_edge& edge_value) {
        if (edge_value.owner_ != this) {
            return error::wrong_owner;
        }
        auto& outgoing_list = vertices_[edge_value.from_].outgoing_;
        auto& incoming_list = vertices_[edge_value.to_].incoming_;
        outgoing_list.erase(outgoing_list.iterator_to(edge_value));
        incoming_list.erase(incoming_list.iterator_to(edge_value));
        edge_value.owner_ = nullptr;
        --count_;
        return {};
    }

    /**
        Count connected edge records in constant time.

        @return The number of directed edges, counting each loop once and each parallel edge
            separately.
    */
    [[nodiscard]] size_type size() const noexcept { return count_; }

    /**
        Test for the absence of edges in constant time.

        @return True when no edges are connected, even if vertices are bound.
    */
    [[nodiscard]] bool empty() const noexcept { return size() == 0; }

    /**
        Disconnect every edge while retaining the vertex binding.

        The graph visits all vertices and removes each edge once. All edge descriptors and iterators
        to edges are invalidated. Vertex indices remain valid for new connections.
    */
    void clear() {
        for (auto& vertex_item : vertices_) {
            while (!vertex_item.outgoing_.empty()) {
                (void)disconnect(vertex_item.outgoing_.front());
            }
        }
    }

    /**
        Release all edge and vertex records for reuse.

        This takes time linear in vertices plus edges and invalidates all descriptors and iterators.

        @post The graph is unbound and ready for `bind`.
    */
    void reset() {
        clear();
        for (auto& vertex_item : vertices_) {
            vertex_item.owner_ = nullptr;
        }
        vertices_ = {};
        bound_ = false;
    }

    /**
        Enumerate all bound vertices, including isolated ones.

        @param graph_index Graph whose current binding defines the indices.
        @return A half-open iterator pair over consecutive indices starting at zero, empty when
            unbound.
    */
    [[nodiscard]] friend auto vertices(linked_graph const& graph_index) {
        return std::pair{vertex_iterator(0), vertex_iterator(graph_index.vertices_.size())};
    }

    /**
        Count bound vertex records.

        @param graph_index Graph whose vertex span is queried.
        @return The span length, or zero if unbound.
    */
    [[nodiscard]] friend vertices_size_type num_vertices(linked_graph const& graph_index) {
        return graph_index.vertices_.size();
    }

    /**
        Enumerate outgoing edges in connection order.

        @param vertex_id Valid source index in this binding.
        @param graph_index Graph containing the source.
        @return A half-open pair of iterators yielding one descriptor per outgoing edge, including
            each loop once.
    */
    [[nodiscard]] friend auto out_edges(vertex_descriptor vertex_id,
                                        linked_graph const& graph_index) {
        return detail::edge_range(graph_index.outgoing(vertex_id));
    }

    /**
        Enumerate incoming edges in connection order.

        @param vertex_id Valid target index in this binding.
        @param graph_index Graph containing the target.
        @return A half-open pair of iterators yielding one descriptor per incoming edge, including
            each loop once.
    */
    [[nodiscard]] friend auto in_edges(vertex_descriptor vertex_id,
                                       linked_graph const& graph_index) {
        return detail::edge_range(graph_index.incoming(vertex_id));
    }

    /**
        Count edges originating at a vertex.

        @param vertex_id Valid source index in this binding.
        @param graph_index Graph containing the vertex.
        @return The number of outgoing incidences, including each loop once.
    */
    [[nodiscard]] friend degree_size_type out_degree(vertex_descriptor vertex_id,
                                                     linked_graph const& graph_index) {
        return graph_index.outgoing(vertex_id).size();
    }

    /**
        Count edges terminating at a vertex.

        @param vertex_id Valid target index in this binding.
        @param graph_index Graph containing the vertex.
        @return The number of incoming incidences, including each loop once.
    */
    [[nodiscard]] friend degree_size_type in_degree(vertex_descriptor vertex_id,
                                                    linked_graph const& graph_index) {
        return graph_index.incoming(vertex_id).size();
    }

    /**
        Count all incidences at a vertex.

        @param vertex_id Valid vertex index in this binding.
        @param graph_index Graph containing the vertex.
        @return The incoming degree plus the outgoing degree. A self-loop contributes two.
    */
    [[nodiscard]] friend degree_size_type degree(vertex_descriptor vertex_id,
                                                 linked_graph const& graph_index) {
        return out_degree(vertex_id, graph_index) + in_degree(vertex_id, graph_index);
    }

    /**
        Read the origin of a directed edge.

        @param edge_id Descriptor of a connected edge in the supplied graph.
        @return The source index within this binding.
    */
    [[nodiscard]] friend vertex_descriptor source(edge_descriptor edge_id,
                                                  linked_graph const& /*unused*/) {
        return edge_id->from();
    }

    /**
        Read the destination of a directed edge.

        @param edge_id Descriptor of a connected edge in the supplied graph.
        @return The target index within this binding.
    */
    [[nodiscard]] friend vertex_descriptor target(edge_descriptor edge_id,
                                                  linked_graph const& /*unused*/) {
        return edge_id->to();
    }

private:
    [[nodiscard]] graph_vertex::outgoing const& outgoing(vertex_descriptor vertex_id) const {
        return vertices_[vertex_id].outgoing_;
    }

    [[nodiscard]] graph_vertex::incoming const& incoming(vertex_descriptor vertex_id) const {
        return vertices_[vertex_id].incoming_;
    }
};

namespace detail {
/** A self-contained pair of edge descriptors, independent of view lifetime. */
template <class Vertex>
class binary_edges {
    using edge_type = std::pair<Vertex, Vertex>;
    std::array<edge_type, 2> edges_{};
    std::size_t offset_{};

public:
    /** Legacy iteration category. */
    using iterator_category = std::forward_iterator_tag;
    /** Signed distance between iterator positions. */
    using difference_type = std::ptrdiff_t;
    /** Value exposed by the iterator. */
    using value_type = edge_type;
    /** Edge descriptor returned by value on dereference. */
    using reference = edge_type;
    /** No pointer type is needed for a descriptor returned by value. */
    using pointer = void;
    /** Construct a singular incidence iterator. */
    binary_edges() = default;

    /** Store both possible edges and the initial cursor offset. */
    binary_edges(edge_type first_edge, edge_type second_edge, std::size_t edge_index)
        : edges_{first_edge, second_edge}, offset_(edge_index) {}

    /** Return the current edge descriptor by value. */
    edge_type operator*() const { return edges_[offset_]; }

    /** Move to the next outgoing edge or the range boundary. */
    binary_edges& operator++() {
        ++offset_;
        return *this;
    }

    /** Advance while preserving a copy of the previous position. */
    binary_edges operator++(int) {
        auto prior_pos = *this;
        ++*this;
        return prior_pos;
    }

    /** Compare iterator positions. */
    bool operator==(binary_edges const&) const = default;
};
}  // namespace detail

/**
    Expose a binary tree through the Boost.Graph incidence interface.

    A directed edge connects a parent to each existing child. The view borrows a tree and constructs
    at most two edge descriptors per query. It neither allocates storage nor modifies links. Use
    `as_graph` to deduce the tree and descriptor types.

    The source tree and any linked records must stay alive and structurally unchanged during
    traversal. Incidence iterators keep descriptors by value and can outlive the view while this
    condition holds. Queries and iterator operations take constant time.

    @tparam Tree Either `perfect_tree` or a resolved linked binary tree.
    @tparam Vertex In-order position for implicit geometry or read-only record pointer for a linked
        tree.
*/
template <class Tree, class Vertex>
class binary_graph_view {
    Tree const* tree_;

public:
    /** A position or a read-only record pointer. */
    using vertex_descriptor = Vertex;
    /** A parent and a child, in that order. */
    using edge_descriptor = std::pair<Vertex, Vertex>;
    /** Edges point from parent to child. */
    using directed_category = boost::directed_tag;
    /** Each child has one incoming edge at most. */
    using edge_parallel_category = boost::disallow_parallel_edge_tag;
    /** Boost.Graph category for enumerating edges from a given position. */
    using traversal_category = boost::incidence_graph_tag;
    /** A multipass cursor retaining descriptors by value. */
    using out_edge_iterator = detail::binary_edges<Vertex>;
    /** A count from zero to two. */
    using degree_size_type = std::size_t;

    /**
        Borrow a tree without copying its records or geometry.

        @param tree_value Source that must outlive the view and traversal.
    */
    explicit binary_graph_view(Tree const& tree_value) : tree_(std::addressof(tree_value)) {}

    /** A temporary tree cannot outlive the view. */
    binary_graph_view(Tree const&&) = delete;

    /**
        Obtain the sentinel for an absent vertex.

        @return The maximum index for implicit geometry or a null record pointer for a linked tree.
    */
    [[nodiscard]] static vertex_descriptor null_vertex() {
        if constexpr (std::same_as<Tree, perfect_tree>) {
            return std::numeric_limits<std::size_t>::max();
        } else {
            return {};
        }
    }

    /**
        Enumerate a position's occupied child slots from left to right.

        Vacant slots are skipped. An implicit shape exposes every logical child position regardless
        of payload occupancy.

        @param vertex_id Valid parent or leaf descriptor in the source tree.
        @param graph_view Borrowed view of that tree.
        @return An independent half-open pair of outgoing edge iterators. A leaf has an empty range.
    */
    [[nodiscard]] friend auto out_edges(Vertex vertex_id, binary_graph_view const& graph_view) {
        auto const& tree_value = *graph_view.tree_;
        std::array<edge_descriptor, 2> edge_slots{};
        std::size_t edge_count = 0;
        auto append_child = [&](auto child_id) {
            if (!child_id) {
                return;
            }
            if constexpr (std::same_as<Tree, perfect_tree>) {
                edge_slots[edge_count++] = {vertex_id, *child_id};
            } else {
                edge_slots[edge_count++] = {vertex_id, child_id};
            }
        };
        if constexpr (std::same_as<Tree, perfect_tree>) {
            append_child(tree_value.left(vertex_id));
            append_child(tree_value.right(vertex_id));
        } else {
            append_child(tree_value.child(*vertex_id, child_side::left));
            append_child(tree_value.child(*vertex_id, child_side::right));
        }
        return std::pair{
            out_edge_iterator(edge_slots[0], edge_slots[1], 0),
            out_edge_iterator(edge_slots[0], edge_slots[1], edge_count),
        };
    }

    /**
        Count the outgoing edges of a tree position.

        @param vertex_id Valid parent or leaf descriptor.
        @param graph_view Borrowed view of the source tree.
        @return The number of child descriptors in `out_edges`, from zero to two.
    */
    [[nodiscard]] friend degree_size_type out_degree(Vertex vertex_id,
                                                     binary_graph_view const& graph_view) {
        auto edge_pair = out_edges(vertex_id, graph_view);
        return static_cast<degree_size_type>(std::distance(edge_pair.first, edge_pair.second));
    }

    /**
        Read the parent endpoint of a tree edge.

        @param edge_id Valid incidence in the supplied tree view.
        @return The first descriptor of the pair.
    */
    [[nodiscard]] friend Vertex source(edge_descriptor const& edge_id,
                                       binary_graph_view const& /*unused*/) {
        return edge_id.first;
    }

    /**
        Read the child endpoint of a tree edge.

        @param edge_id Valid incidence in the supplied tree view.
        @return The second descriptor of the pair.
    */
    [[nodiscard]] friend Vertex target(edge_descriptor const& edge_id,
                                       binary_graph_view const& /*unused*/) {
        return edge_id.second;
    }
};

/**
    View implicit binary geometry as a directed graph in constant time.

    @param tree_value Geometry kept alive and unchanged during traversal.
    @return A borrowed incidence view whose vertex descriptors are in-order indices. Edges describe
        positions independently of any payloads.
*/
[[nodiscard]] inline auto as_graph(perfect_tree const& tree_value) {
    return binary_graph_view<perfect_tree, std::size_t>(tree_value);
}

/** Reject a temporary geometry. */
void as_graph(perfect_tree const&&) = delete;

/**
    View a linked binary tree as a directed graph in constant time.

    @tparam Traits Value traits that map hooks to record pointers.
    @tparam Size Tree count type.
    @param tree_value Index kept alive and structurally unchanged during traversal.
    @return A borrowed incidence view whose vertex descriptors are read-only pointers to the linked
        records.
*/
template <class Traits, class Size>
[[nodiscard]] auto as_graph(linked_tree_impl<Traits, Size> const& tree_value) {
    return binary_graph_view<linked_tree_impl<Traits, Size>, typename Traits::const_pointer>(
        tree_value);
}
/**
    Prevent an incidence view from borrowing a temporary linked tree.

    @tparam Traits Traits that convert tree links to records.
    @tparam Size Type of the tree count.
*/
template <class Traits, class Size>
void as_graph(linked_tree_impl<Traits, Size> const&&) = delete;
}  // namespace webcpp::intrusive
#endif
