// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/geometry.hpp>
#include <webcpp/intrusive/graph.hpp>
#include <webcpp/intrusive/linked_tree.hpp>

#include <boost/graph/breadth_first_search.hpp>
#include <boost/intrusive/bs_set_hook.hpp>
#include <boost/intrusive/options.hpp>
#include <boost/pending/queue.hpp>
#include <boost/property_map/property_map.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <functional>
#include <ranges>

namespace intrusive = webcpp::intrusive;
namespace bi = boost::intrusive;

namespace {
// tag::record[]
// A blank leaf still occupies its in-order position in the public MLS tree.
struct public_node : bi::bs_set_base_hook<> {
    bi::bs_set_member_hook<> pending;
    std::size_t position;
    bool blank;

    public_node(std::size_t index, bool empty) : position(index), blank(empty) {}
};

using pending_links = bi::member_hook<public_node, bi::bs_set_member_hook<>, &public_node::pending>;
// end::record[]
}  // namespace

int main() {
    // tag::index[]
    public_node left(0, false);
    public_node parent(1, true);
    public_node right(2, true);
    intrusive::linked_tree<public_node> tree;
    intrusive::linked_tree<public_node, pending_links> pending;
    if (!tree.link_root(parent) || !tree.link(parent, intrusive::child_side::right, right) ||
        !tree.link(parent, intrusive::child_side::left, left) || !pending.link_root(right)) {
        return 1;
    }
    if (!pending.unlink_subtree(right) || !tree.contains(right)) {
        return 1;
    }
    for (auto const& node : tree.walk(intrusive::walk_order::inorder)) {
        std::printf("position %zu %s\n", node.position, node.blank ? "blank" : "occupied");
    }
    // end::index[]

    // tag::maps[]
    intrusive::perfect_tree const shape(2);
    for (auto const step : shape.path_steps(0)) {
        std::printf("parent %zu sibling %zu\n", step.parent, step.sibling);
    }
    std::array<boost::default_color_type, 3> colors{};
    auto color_map =
        boost::make_iterator_property_map(colors.begin(), boost::identity_property_map{});
    boost::queue<std::size_t> queue;
    boost::breadth_first_visit(intrusive::as_graph(shape), shape.root(), queue,
                               boost::default_bfs_visitor{}, color_map);
    auto visited = shape.nodes() | std::views::filter([&](std::size_t id) {
                       return get(color_map, id) == boost::black_color;
                   });
    if (!std::ranges::equal(visited, tree.walk(intrusive::walk_order::inorder),
                            std::ranges::equal_to{}, std::identity{}, &public_node::position)) {
        return 1;
    }
    std::printf("visited %zu\n", tree.size());
    // end::maps[]
}
