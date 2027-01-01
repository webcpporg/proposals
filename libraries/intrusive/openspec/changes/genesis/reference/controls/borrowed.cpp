// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// clang-format off
#include <webcpp/hash.hpp>
#include <webcpp/intrusive.hpp>
// clang-format on

#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>
#include <intrusive/examples/bitcoin/fixture.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <optional>
#include <span>
#include <type_traits>
#include <utility>

#if defined(EXPECT_EXCEPTIONS)
#if defined(__cpp_exceptions)
static_assert(EXPECT_EXCEPTIONS == 1);
#else
static_assert(EXPECT_EXCEPTIONS == 0);
#endif
#endif

namespace wi = webcpp::intrusive;
namespace btc = example::bitcoin;
using boost::system::result;
bool same_categories(boost::system::error_category const*, boost::system::error_category const*);

namespace {
std::size_t allocations;
}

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
using peak_type = wi::frontier<unsigned>;
using slot_type = wi::dense_slot<unsigned>;
using tree_type = wi::dense_tree<unsigned>;

struct peak_budget {
    std::span<std::optional<unsigned>> levels;
    std::size_t leaves;
};

struct dense_budget {
    std::span<slot_type const> view;
    std::size_t extent;
    std::size_t leaves;
    wi::layout order;
    std::uint64_t domain;
    std::span<slot_type> writer;
};

static_assert(sizeof(wi::perfect_tree) == sizeof(std::size_t));
static_assert(sizeof(peak_type) <= sizeof(peak_budget));
static_assert(sizeof(tree_type) <= sizeof(dense_budget));
static_assert(!std::is_copy_constructible_v<peak_type> && !std::is_move_constructible_v<peak_type>);

void guards_and_lifetime() {
    // A fixed three-slot array and a subspan of a larger allocation are both caller-owned.
    std::array<std::optional<unsigned>, 5> slots{900u, 1u, 1u, 1u, 901u};
    peak_type::storage_for<3> other{};
    auto combine = [](std::size_t, unsigned left, unsigned right) -> result<unsigned> {
        return 31 * left + right;
    };
    auto before = allocations;
    peak_type first(std::span{slots}.subspan<1, 3>());
    peak_type second(other);
    BOOST_TEST(first.empty() && std::ranges::equal(first.roots(), second.roots()));
    BOOST_TEST(!slots[1] && !slots[2] && !slots[3]);
    for (unsigned i = 1; i <= 7; ++i) {
        if (!BOOST_TEST(wi::append(first, i, combine)) ||
            !BOOST_TEST(wi::append(second, i, combine)))
            return;
        BOOST_TEST(std::ranges::equal(first.roots(), second.roots()));
    }
    auto saved = slots;
    BOOST_TEST(wi::append(first, 8u, combine).error() == wi::error::insufficient_capacity);
    BOOST_TEST(wi::append(second, 8u, combine).error() == wi::error::insufficient_capacity);
    BOOST_TEST(slots == saved && first.leaf_count() == 7 && second.leaf_count() == 7);
    auto live_view = first.roots();
    auto copied = live_view;
    auto moved = std::move(copied);
    if (!BOOST_TEST(slots[3] && moved.begin() != moved.end()))
        return;
    BOOST_TEST(&*moved.begin() == &*slots[3]);
    first.clear();
    // Reacquire iterators from the view. No old iterator survives clear or append.
    BOOST_TEST(live_view.empty() && moved.empty() && second.size() == 3);
    for (unsigned i = 1; i <= 7; ++i)
        BOOST_TEST(wi::append(first, i, combine));
    BOOST_TEST(std::ranges::equal(moved, second.roots()) && slots == saved);
    BOOST_TEST(slots.front() == 900 && slots.back() == 901);
    BOOST_TEST_EQ(before, allocations);
}

void implicit_relations() {
    std::array<slot_type, 129> guarded{};
    for (auto& item : guarded)
        item = {42u, true};
    auto before = allocations;
    for (std::size_t extent = 1; extent <= 64; extent *= 2) {
        auto size = extent * 2 - 1;
        auto body = std::span{guarded}.subspan(1, size);
        auto short_tree = tree_type::bind(extent, body.first(size - 1));
        BOOST_TEST(short_tree.error() == wi::error::insufficient_capacity);
        for (auto const& item : body)
            BOOST_TEST(item.value == 42u && item.dirty);
        {
            auto tree = tree_type::bind(extent, body, wi::layout::heap);
            if (!BOOST_TEST(tree))
                return;
            for (std::size_t pos = 0; pos < size; ++pos) {
                BOOST_TEST(!body[pos].value && !body[pos].dirty);
                auto offset = tree->index_of(pos);
                if (!BOOST_TEST(offset && *offset < size))
                    return;
                BOOST_TEST(tree->position_of(*offset) == pos);
            }
            BOOST_TEST(tree->capacity() == size && tree->shape().root() == extent - 1);
            BOOST_TEST(!tree->update_leaf(extent, 5u));
            BOOST_TEST(guarded.front().value == 42 && guarded[size + 1].value == 42);
            BOOST_TEST(guarded.front().dirty && guarded[size + 1].dirty);
        }
        std::ranges::fill(body, slot_type{42u, true});
    }
    BOOST_TEST_EQ(before, allocations);
}

void public_hash() {
    std::array<btc::commitment, 5> ids{};
    for (unsigned i = 0; i < ids.size(); ++i)
        ids[i].hash_value.front() = static_cast<std::uint8_t>(i + 1);
    wi::frontier<btc::commitment>::storage_for<3> slots{};
    wi::frontier<btc::commitment> state(slots);
    auto streamed = wi::compute_root(ids, state, btc::parent, btc::duplicate, btc::empty);
    if (!BOOST_TEST(streamed && !streamed->mutated && streamed->hash_value == btc::anchor()))
        return;
    // Independently group adjacent records level by level, including odd tails.
    for (std::size_t count = ids.size(); count > 1; count = (count + 1) / 2) {
        for (std::size_t i = 0; i < count; i += 2) {
            auto pair =
                btc::hash_pair(0, ids[i].hash_value, ids[std::min(i + 1, count - 1)].hash_value);
            if (!BOOST_TEST(pair))
                return;
            ids[i / 2].hash_value = *pair;
        }
    }
    BOOST_TEST(ids[0].hash_value == streamed->hash_value);
}
}  // namespace

int main() {
    BOOST_TEST(same_categories(&wi::category(), &webcpp::hash::category()));
    guards_and_lifetime();
    implicit_relations();
    public_hash();
    int errors = boost::report_errors();
    if (!errors)
        std::printf(
            "PASS GEN-020 GEN-021 TOP-MIG-004 INT-007 SHR-010 geometry=%zu frontier=%zu dense=%zu "
            "slot=%zu\n",
            sizeof(wi::perfect_tree), sizeof(peak_type), sizeof(tree_type), sizeof(slot_type));
    return errors;
}
