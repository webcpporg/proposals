// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Standalone native clients. These controls do not add entry points to the library.
#include <webcpp/intrusive/cache.hpp>
#include <webcpp/intrusive/config.hpp>
#include <webcpp/intrusive/fold.hpp>
#include <webcpp/intrusive/graph.hpp>
#include <webcpp/intrusive/graph_walk.hpp>
#include <webcpp/intrusive/radix.hpp>
#include <webcpp/intrusive/sparse.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/graph/breadth_first_search.hpp>
#include <boost/property_map/property_map.hpp>
#include <boost/system/result.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <optional>
#include <ranges>
#include <span>

#include <intrusive/examples/mssmt/tree.hpp>

namespace {
std::size_t allocations = 0;
}

// Count ordinary scalar and array C++ allocations in the measured regions.
void* operator new(std::size_t bytes) {
    if (auto* memory = std::malloc(bytes ? bytes : 1)) {
        ++allocations;
        return memory;
    }
    std::abort();
}

void operator delete(void* memory) noexcept {
    std::free(memory);
}

void operator delete(void* memory, std::size_t) noexcept {
    ::operator delete(memory);
}

void* operator new[](std::size_t bytes) {
    return ::operator new(bytes);
}

void operator delete[](void* memory) noexcept {
    ::operator delete(memory);
}

void operator delete[](void* memory, std::size_t) noexcept {
    ::operator delete(memory);
}

namespace {
namespace wi = webcpp::intrusive;
using boost::system::result;

// TOP-TRI-004. Interpret only the significant prefix bits of a live slot.
auto nibbles(wi::radix_key<3> const& prefix) {
    return std::views::iota(std::size_t{}, prefix.bits / 4) |
           std::views::transform([&prefix](std::size_t offset) {
               return (prefix.data[offset / 2] >> (offset % 2 ? 0 : 4)) & 15u;
           });
}

void odd_segments() {
    using slot = wi::radix_slot<unsigned, 3>;
    std::array<slot, 3> slots{};
    unsigned left = 23, right = 42;
    wi::radix_index<unsigned, 3> tree(slots);
    wi::radix_key<3> a{{0x01, 0x23, 0x45}, 24}, b{{0x01, 0x2b, 0xcf}, 24};
    if (!BOOST_TEST(tree.insert(a, left) && tree.insert(b, right)))
        return;
    auto table = std::span<slot const>(slots);
    auto branch = std::ranges::find(table, nullptr, &slot::record);
    if (!BOOST_TEST(branch != table.end() && tree.node_count() == 3))
        return;
    auto extension = nibbles(branch->prefix);
    BOOST_TEST(branch->prefix.bits == 12 && extension.size() % 2 == 1);
    BOOST_TEST(std::ranges::equal(extension, std::array{0u, 1u, 2u}));
    BOOST_TEST(!tree.find(branch->prefix) && tree.find(a) == &left && tree.find(b) == &right);
    for (unsigned side : {0u, 1u}) {
        auto index = branch->links[side];
        if (!BOOST_TEST(index < table.size()))
            return;
        auto const& leaf = table[index];
        auto suffix = nibbles(leaf.prefix) | std::views::drop(extension.size());
        BOOST_TEST(leaf.record == (side ? &right : &left));
        BOOST_TEST(suffix.size() % 2 == 1);
        BOOST_TEST(
            std::ranges::equal(suffix, side ? std::array{11u, 12u, 15u} : std::array{3u, 4u, 5u}));
    }
}

// TOP-TRI-009. The byte labels and opaque terminal belong to the application.
void wide_path() {
    std::array<wi::graph_vertex, 259> vertices;
    std::array<wi::graph_edge, 258> edges;
    std::array<std::uint8_t, 258> labels{};
    wi::linked_graph graph;
    if (!BOOST_TEST(graph.bind(vertices)))
        return;
    for (unsigned i = 0; i < 256; ++i) {
        labels[i] = static_cast<std::uint8_t>(i);
        if (!BOOST_TEST(graph.connect(0, i + 1, edges[i])))
            return;
    }
    labels[256] = 0;
    labels[257] = 193;
    if (!BOOST_TEST(graph.connect(256, 257, edges[256]) && graph.connect(257, 258, edges[257])))
        return;
    std::array<std::byte, 7> payload{};
    std::array<void const*, 259> terminal{};
    terminal[258] = &payload;
    std::array<std::size_t, 4> positions{};
    auto descend = [&](std::array<unsigned, 3> key) -> result<void> {
        for (std::size_t depth = 0; depth < key.size(); ++depth) {
            std::optional<std::size_t> next;
            auto select = [&](wi::graph_edge const* edge, std::size_t child) -> result<void> {
                if (labels[static_cast<std::size_t>(edge - edges.data())] == key[depth])
                    next = child;
                return {};
            };
            auto read = wi::for_each_out_edge(graph, positions[depth], select);
            if (!read)
                return read.error();
            if (!next)
                return wi::error::missing_node;
            positions[depth + 1] = *next;
        }
        return {};
    };
    auto before = allocations;
    auto hit = descend({255, 0, 193});
    auto miss = descend({255, 0, 194});
    auto calls = allocations - before;
    BOOST_TEST(hit && !miss && miss.error() == wi::error::missing_node);
    BOOST_TEST((positions == std::array<std::size_t, 4>{0, 256, 257, 258}));
    BOOST_TEST(terminal[positions.back()] == &payload);
    BOOST_TEST(graph.size() == 258 && out_degree(0, graph) == 256 && calls == 0);
}

// TOP-TRE-009. A directed tree requires more than the absence of back edges.
enum class diagnosis { tree, duplicate_root, multiple_parents, disconnected, cycle };

diagnosis inspect(wi::linked_graph const& graph) {
    std::array<boost::default_color_type, 4> colors{};
    std::array<wi::graph_frame<wi::linked_graph, std::size_t>, 4> stack{};
    auto color = boost::make_iterator_property_map(colors.begin(), boost::identity_property_map{});
    auto observe = [](auto, auto, auto) -> result<bool> { return true; };
    auto walk = wi::visit_graph(graph, std::size_t{0}, color, observe, std::span(stack));
    if (!walk)
        return diagnosis::cycle;
    std::size_t roots = 0;
    auto [first, last] = vertices(graph);
    for (; first != last; ++first) {
        auto degree = in_degree(*first, graph);
        if (degree > 1)
            return diagnosis::multiple_parents;
        roots += degree == 0;
    }
    if (roots > 1)
        return diagnosis::duplicate_root;
    return walk->expansions == num_vertices(graph) ? diagnosis::tree : diagnosis::disconnected;
}

void directed_tree() {
    std::array<wi::graph_vertex, 4> records;
    std::array<wi::graph_edge, 4> edges;
    wi::linked_graph graph;
    if (!BOOST_TEST(graph.bind(records) && graph.connect(0, 1, edges[0]) &&
                    graph.connect(0, 2, edges[1]) && graph.connect(1, 3, edges[2])))
        return;
    BOOST_TEST(inspect(graph) == diagnosis::tree);
    if (!BOOST_TEST(graph.connect(2, 3, edges[3])))
        return;
    BOOST_TEST(inspect(graph) == diagnosis::multiple_parents);
    if (!BOOST_TEST(graph.disconnect(edges[3]) && graph.disconnect(edges[2])))
        return;
    BOOST_TEST(inspect(graph) == diagnosis::duplicate_root);
    if (!BOOST_TEST(graph.connect(3, 3, edges[2])))
        return;
    BOOST_TEST(inspect(graph) == diagnosis::disconnected);
    if (!BOOST_TEST(graph.disconnect(edges[2]) && graph.connect(1, 3, edges[2]) &&
                    graph.connect(3, 0, edges[3])))
        return;
    BOOST_TEST(inspect(graph) == diagnosis::cycle);
}

// Boost's Buffer push returns void. The client records overflow before any write,
// stops at the next queue check and discards partial colors on failure.
struct bounded_queue {
    std::span<std::size_t> data;
    std::size_t head{}, count{}, peak{};
    bool failed{};

    void push(std::size_t id) {
        if (count == data.size()) {
            failed = true;
            return;
        }
        data[(head + count) % data.size()] = id;
        peak = std::max(peak, ++count);
    }

    bool empty() const { return failed || !count; }

    std::size_t top() const { return data[head]; }

    void pop() {
        --count;
        head = (head + 1) % data.size();
    }
};

// TOP-CUR-007 and TOP-CUR-010
void bounded_walks() {
    wi::perfect_tree shape(4);
    auto graph = wi::as_graph(shape);
    std::array<boost::default_color_type, 7> colors{};
    auto color = boost::make_iterator_property_map(colors.begin(), boost::identity_property_map{});
    auto before = allocations;
    void* (*volatile allocate)(std::size_t) = &::operator new;
    ::operator delete(allocate(16));
    BOOST_TEST_EQ(allocations - before, 1u);
    for (std::size_t limit : {0u, 3u, 4u}) {
        std::array<std::size_t, 6> queue_slots{};
        queue_slots.fill(91);
        bounded_queue queue{std::span(queue_slots).subspan(1, limit)};
        colors.fill(boost::white_color);
        auto run = [&]() -> result<void> {
            boost::breadth_first_visit(graph, shape.root(), queue, boost::default_bfs_visitor{},
                                       color);
            if (queue.failed)
                return wi::error::insufficient_capacity;
            return {};
        };
        before = allocations;
        auto visited = run();
        auto calls = allocations - before;
        if (limit == 4) {
            BOOST_TEST(visited && std::ranges::count(colors, boost::black_color) == 7);
        } else {
            BOOST_TEST(!visited && visited.error() == wi::error::insufficient_capacity);
        }
        BOOST_TEST(queue_slots.front() == 91 && queue_slots[limit + 1] == 91);
        BOOST_TEST(queue.peak == limit && calls == 0);
        std::printf("BFS capacity=%zu peak=%zu allocations=%zu outcome=%s\n", limit, queue.peak,
                    calls, visited ? "complete" : "insufficient_capacity");
    }
    using frame = wi::fold_frame<std::size_t, unsigned>;
    for (std::size_t limit : {0u, 2u, 3u}) {
        std::array<frame, 5> slots{};
        slots[0].emplace(88u, 99u, 100u);
        slots[limit + 1].emplace(89u, 99u, 100u);
        auto work = std::span(slots).subspan(1, limit);
        std::size_t peak = 0;
        auto child = [&](std::size_t id, std::size_t nth) -> result<std::optional<std::size_t>> {
            peak = std::max(peak, static_cast<std::size_t>(std::ranges::count_if(
                                      work, [](auto const& item) { return item.has_value(); })));
            if (nth >= 2)
                return std::nullopt;
            return nth ? shape.right(id) : shape.left(id);
        };
        auto start = [](std::size_t id) -> result<unsigned> { return unsigned(id % 2 == 0); };
        auto add = [](unsigned& count, unsigned value) -> result<void> {
            count += value;
            return {};
        };
        auto finish = [](auto, unsigned count) -> result<unsigned> { return count; };
        auto emit = [](auto, auto) -> result<void> { return {}; };
        before = allocations;
        auto folded = wi::fold_hashes(shape.root(), child, start, add, finish, emit, work);
        auto calls = allocations - before;
        if (limit == 3) {
            BOOST_TEST(folded && *folded == 4);
        } else {
            BOOST_TEST(!folded && folded.error() == wi::error::insufficient_capacity);
        }
        BOOST_TEST(slots[0] && slots[0]->position == 88);
        BOOST_TEST(slots[limit + 1] && slots[limit + 1]->position == 89);
        BOOST_TEST(std::ranges::none_of(work, [](auto const& item) { return item.has_value(); }));
        BOOST_TEST(peak == limit && calls == 0);
        std::printf("fold capacity=%zu peak=%zu allocations=%zu outcome=%s\n", limit, peak, calls,
                    folded ? "complete" : "insufficient_capacity");
    }
}

// BST-008. Exercise the two concrete Taproot Assets versions with separate cached roots.
void interleave() {
    using namespace webcpp::intrusive::examples::mssmt;
    empty_chain chain{};
    if (!BOOST_TEST(fill(chain)))
        return;
    std::array<wi::sparse_slot<sum>, 513> a{}, b{};
    wi::sparse_aos<sum> arena_a(a), arena_b(b);
    tree v0(arena_a, zero_table{&chain}, branch{&chain, false});
    tree v1(arena_b, zero_table{&chain}, branch{&chain, true});
    std::array<tree::frame_type, 257> scratch{};
    key left{}, right{};
    right.front() = 1;
    auto l = leaf("left", 3), r = leaf("right", 5), changed = leaf("right", 7);
    auto excessive = leaf("left", UINT64_MAX);
    if (!BOOST_TEST(l && r && changed && excessive && v0.status() && v1.status()))
        return;
    if (!BOOST_TEST(
            v0.insert_or_assign(left, *l, scratch) && v1.insert_or_assign(left, *l, scratch) &&
            v0.insert_or_assign(right, *r, scratch) && v1.insert_or_assign(right, *r, scratch)))
        return;
    auto prior_a = v0.root(), prior_b = v1.root();
    if (!BOOST_TEST(prior_a && prior_b && *prior_a != *prior_b))
        return;
    BOOST_TEST(hex(*prior_a) == "0b37c4a105f9d928c87dfbe9f1329b4e7d41746fe956dfdb33cedce26348dd42");
    BOOST_TEST(hex(*prior_b) == "c7901fd145288ed984460ce100ce23dfea0c00435f01e836b8b2766f964c9a6f");
    wi::cache_stamp a_key{1, 0, 1, 256, 0, 0}, b_key{1, 1, 1, 256, 0, 0};
    std::array<wi::cache_entry<sum>, 2> entries{};
    wi::hash_cache<sum> cache(entries);
    if (!BOOST_TEST(cache.insert(0, a_key, *prior_a) && cache.insert(1, b_key, *prior_b)))
        return;
    BOOST_TEST(cache.find(0, a_key) && cache.find(1, b_key));
    BOOST_TEST(!cache.find(0, b_key) && !cache.find(1, a_key));
    auto failed = v1.insert_or_assign(left, *excessive, scratch);
    BOOST_TEST(!failed && failed.error() == wi::error::overflow);
    BOOST_TEST(v0.root() == *prior_a && v1.at(left) == *l && v1.root() == *prior_b);
    if (!BOOST_TEST(v0.insert_or_assign(right, *changed, scratch)))
        return;
    auto updated = v0.root();
    if (!BOOST_TEST(updated && updated->total == 10 && *updated != *prior_a))
        return;
    auto stale_key = a_key;
    ++a_key.generation;
    BOOST_TEST(cache.insert_or_assign(0, a_key, *updated));
    BOOST_TEST(!cache.find(0, stale_key) && cache.find(0, a_key) && cache.find(1, b_key));
    BOOST_TEST(v1.root() == *prior_b && v1.at(right) == *r);
}
}  // namespace

int main() {
    odd_segments();
    wide_path();
    directed_tree();
    bounded_walks();
    interleave();
    return boost::report_errors();
}
