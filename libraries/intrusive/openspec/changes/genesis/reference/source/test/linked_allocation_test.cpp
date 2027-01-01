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
#include <cstddef>
#include <cstdlib>
#include <new>

namespace {
std::size_t allocation_calls = 0;
std::size_t release_calls = 0;
}  // namespace

void* operator new(std::size_t bytes) {
    if (void* p = std::malloc(bytes == 0 ? 1 : bytes)) {
        ++allocation_calls;
        return p;
    }
    std::abort();
}

void operator delete(void* p) noexcept {
    if (p != nullptr)
        ++release_calls;
    std::free(p);
}

void operator delete(void* p, std::size_t) noexcept {
    ::operator delete(p);
}

void* operator new[](std::size_t bytes) {
    return ::operator new(bytes);
}

void operator delete[](void* p) noexcept {
    ::operator delete(p);
}

void operator delete[](void* p, std::size_t) noexcept {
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
    auto before = allocation_calls;
    auto freed = release_calls;
    void* (*volatile allocate)(std::size_t) = &::operator new;
    ::operator delete(allocate(32));
    BOOST_TEST_EQ(allocation_calls, before + 1);
    BOOST_TEST_EQ(release_calls, freed + 1);
    std::size_t live_count = 0;
    {
        payload parent(live_count), child(live_count);
        std::array<wi::graph_vertex, 2> entries;
        wi::graph_edge edge;
        bool good = false;
        before = allocation_calls;
        freed = release_calls;
        {
            wi::linked_tree<payload> tree;
            wi::linked_graph graph;
            good = tree.link_root(parent) && tree.link(parent, wi::child_side::right, child) &&
                   !tree.link(child, wi::child_side::left, parent) && tree.unlink_subtree(child) &&
                   graph.bind(entries) && graph.connect(0, 1, edge) && !graph.connect(0, 1, edge) &&
                   graph.disconnect(edge) && graph.connect(1, 1, edge);
        }
        auto acquired = allocation_calls - before;
        auto released = release_calls - freed;
        BOOST_TEST(good);
        BOOST_TEST_EQ(acquired, 0U);
        BOOST_TEST_EQ(released, 0U);
        BOOST_TEST_EQ(live_count, 2U);
        BOOST_TEST(!parent.is_linked() && !child.is_linked());
    }
    BOOST_TEST_EQ(live_count, 0U);
}
}  // namespace

int main() {
    measured();
    return boost::report_errors();
}
