// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/frontier.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>

#include <array>
#include <atomic>
#include <cstddef>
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
namespace wi = webcpp::intrusive;

struct rules {
    using value_type = unsigned;

    static boost::system::result<unsigned> parent([[maybe_unused]] std::size_t height,
                                                  unsigned left, unsigned right) {
        if (right == 9) {
            return wi::error::conflict;
        }
        return left + right;
    }

    static boost::system::result<unsigned> unpaired([[maybe_unused]] std::size_t height,
                                                    unsigned v) {
        return v;
    }

    static boost::system::result<unsigned> empty_root() { return 0u; }
};

void measured() {
    using model = wi::frontier<unsigned, wi::frontier_traits<rules>>;
    void* (*volatile allocate)(std::size_t) = &::operator new;
    auto const before = counters().allocations.load();
    auto const prior_releases = counters().releases.load();
    ::operator delete(allocate(32));
    BOOST_TEST_EQ(counters().allocations.load(), before + 1);
    BOOST_TEST_EQ(counters().releases.load(), prior_releases + 1);
    auto const acquired = counters().allocations.load();
    auto const released = counters().releases.load();
    model::storage_for<2> slots{};
    model peaks(slots);
    bool const ok = peaks.root() == 0u && peaks.append(1u) &&
                    peaks.append(9u).error() == wi::error::conflict && peaks.append(2u) &&
                    peaks.assign_range(std::array{1u, 2u, 3u}) && peaks.root() == 6u &&
                    peaks.append(1u).error() == wi::error::insufficient_capacity;
    unsigned total = 0;
    for (auto const value : peaks.roots()) {
        total += value;
    }
    peaks.clear();
    auto const after_allocations = counters().allocations.load();
    auto const after_releases = counters().releases.load();
    BOOST_TEST(ok && total == 6);
    BOOST_TEST_EQ(after_allocations, acquired);
    BOOST_TEST_EQ(after_releases, released);
}
}  // namespace

int main() {
#ifdef WEBCPP_HAS_EXCEPTIONS
    try {
        measured();
    } catch (...) {
        BOOST_ERROR("unexpected exception while measuring frontier allocations");
    }
#else
    measured();
#endif
    return boost::report_errors();
}
