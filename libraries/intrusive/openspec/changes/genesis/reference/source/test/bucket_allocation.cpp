// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/bucket_tree.hpp>

#include <boost/core/lightweight_test.hpp>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>

namespace {
// Observe ordinary scalar and array new/delete. The C allocator and over-aligned
// forms are outside this test. Snapshots exclude startup and test reporting.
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

void* operator new(std::size_t sz) {
    if (void* p = std::malloc(sz == 0 ? 1 : sz)) {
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

void operator delete(void* p, [[maybe_unused]] std::size_t sz) noexcept {
    ::operator delete(p);
}

void* operator new[](std::size_t sz) {
    return ::operator new(sz);
}

void operator delete[](void* p) noexcept {
    ::operator delete(p);
}

void operator delete[](void* p, [[maybe_unused]] std::size_t sz) noexcept {
    ::operator delete(p);
}

namespace {
// BKT-005. Force a split, failed duplicate, pruning, lookup and iteration.
namespace wi = webcpp::intrusive;

template <class Tree>
void test_allocation() {
    std::array<wi::bucket_node<std::uint32_t>, 4> nodes{};
    std::array<wi::bucket_entry<int>, 16> entries{};
    std::array<wi::bucket_entry<int>, 2> scratch{};
    std::array<std::uint32_t, 3> links{};
    std::array values{10, 20, 30};
    auto const allocations = counters().allocations.load();
    auto const releases = counters().releases.load();
    int sum = 0;
    bool okay = false;
    {
        Tree index({nodes, entries, links, scratch});
        okay = index.insert("a", values[0]) && index.insert("b", values[1]) &&
               index.insert("c", values[2]) && !index.insert("d", values[2]) &&
               !index.insert("a", values[2]) && index.find("a") == values.data() &&
               index.erase("b");
        for (auto const item : index.prefix_range("")) {
            sum += item;
        }
        index.clear();
    }
    auto const allocated = counters().allocations.load() - allocations;
    auto const released = counters().releases.load() - releases;
    BOOST_TEST(okay);
    BOOST_TEST_EQ(sum, 40);
    BOOST_TEST_EQ(allocated, 0u);
    BOOST_TEST_EQ(released, 0u);
}

}  // namespace

int main() {
    test_allocation<wi::basic_burst_trie<int, 2>>();
    test_allocation<wi::basic_hat_trie<int, 2>>();
    return boost::report_errors();
}
