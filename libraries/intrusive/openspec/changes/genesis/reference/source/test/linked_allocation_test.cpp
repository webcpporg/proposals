// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/graph.hpp>
#include <webcpp/intrusive/linked_tree.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/intrusive/bs_set_hook.hpp>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdlib>
#include <new>

namespace {
struct totals {
    std::atomic<std::size_t> allocations{};
    std::atomic<std::size_t> releases{};
};

static_assert(std::atomic<std::size_t>::is_always_lock_free);

totals& counters() noexcept {
    static constinit totals counts{};
    return counts;
}
}  // namespace

void* operator new(std::size_t bytes) {
    if (void* p = std::malloc(bytes == 0 ? 1 : bytes)) {
        ++counters().allocations;
        return p;
    }
    std::abort();
}

void operator delete(void* p) noexcept {
    if (p != nullptr) {
        ++counters().releases;
    }
    std::free(p);
}

void operator delete(void* p, [[maybe_unused]] std::size_t bytes) noexcept {
    ::operator delete(p);
}

void* operator new[](std::size_t bytes) {
    return ::operator new(bytes);
}

void operator delete[](void* p) noexcept {
    ::operator delete(p);
}

void operator delete[](void* p, [[maybe_unused]] std::size_t bytes) noexcept {
    ::operator delete(p);
}

namespace {
namespace wi = webcpp::intrusive;

struct payload : boost::intrusive::bs_set_base_hook<> {
    std::size_t& live_count;

    explicit payload(std::size_t& count) : live_count(count) { ++live_count; }

    payload(payload const&) = delete;
    payload& operator=(payload const&) = delete;

    ~payload() { --live_count; }
};

// LNK-009..010. Only ordinary scalar and array C++ new/delete calls are counted.
void measured() {
    auto before = counters().allocations.load();
    auto freed = counters().releases.load();
    void* (*volatile allocate)(std::size_t) = &::operator new;
    ::operator delete(allocate(32));
    BOOST_TEST_EQ(counters().allocations.load(), before + 1);
    BOOST_TEST_EQ(counters().releases.load(), freed + 1);
    std::size_t live_count = 0;
    {
        payload root(live_count);
        payload leaf(live_count);
        std::array<wi::graph_vertex, 2> entries;
        wi::graph_edge edge;
        bool good = false;
        before = counters().allocations.load();
        freed = counters().releases.load();
        {
            wi::linked_tree<payload> tree;
            wi::linked_graph graph;
            // Linking the root below its own leaf must fail.
            good = tree.link_root(root) && tree.link(root, wi::child_side::right, leaf) &&
                   !tree.link(leaf, wi::child_side::left, root) && tree.unlink_subtree(leaf) &&
                   graph.bind(entries) && graph.connect(0, 1, edge) && !graph.connect(0, 1, edge) &&
                   graph.disconnect(edge) && graph.connect(1, 1, edge);
        }
        auto const acquired = counters().allocations.load() - before;
        auto const released = counters().releases.load() - freed;
        BOOST_TEST(good);
        BOOST_TEST_EQ(acquired, 0U);
        BOOST_TEST_EQ(released, 0U);
        BOOST_TEST_EQ(live_count, 2U);
        BOOST_TEST(!root.is_linked() && !leaf.is_linked());
    }
    BOOST_TEST_EQ(live_count, 0U);
}
}  // namespace

int main() {
    measured();
    return boost::report_errors();
}
