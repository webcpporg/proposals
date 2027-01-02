// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/forest.hpp>
#include <webcpp/intrusive/mmr.hpp>
#include <webcpp/intrusive/snapshot.hpp>
#include <webcpp/intrusive/sparse.hpp>

#include <boost/core/lightweight_test.hpp>
#include "support/checked_main.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdlib>
#include <memory>
#include <new>
#include <optional>

#include <intrusive/examples/mssmt/tree.hpp>
#include <intrusive/examples/utreexo/forest.hpp>

namespace forest_api = webcpp::intrusive::examples::utreexo;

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

// The measured types have ordinary alignment. Count C++ scalar and array
// forms in this executable without interposing the target's C runtime.
void* operator new(std::size_t size) {
    auto* block = std::malloc(size == 0 ? 1 : size);
    if (block == nullptr) {
        std::abort();
    }
    ++counters().allocations;
    return block;
}

void operator delete(void* block) noexcept {
    if (block != nullptr) {
        ++counters().releases;
    }
    std::free(block);
}

void operator delete(void* block, [[maybe_unused]] std::size_t bytes) noexcept {
    ::operator delete(block);
}

void* operator new[](std::size_t size) {
    return ::operator new(size);
}

void operator delete[](void* block) noexcept {
    ::operator delete(block);
}

void operator delete[](void* block, [[maybe_unused]] std::size_t bytes) noexcept {
    ::operator delete(block);
}

namespace {
namespace wi = webcpp::intrusive;

struct buffers {
    webcpp::intrusive::examples::mssmt::empty_chain table{};
    std::array<wi::sparse_slot<webcpp::intrusive::examples::mssmt::sum>, 513> slots{};
    std::array<webcpp::intrusive::examples::mssmt::tree::frame_type, 257> scratch{};
    webcpp::intrusive::examples::mssmt::proof path{};
    std::array<forest_api::cell, 128> cells{};
    std::array<std::optional<forest_api::digest>, 7> materialized{};
    std::array<wi::snapshot_slot<forest_api::digest>, 7> versions{};
};

bool exercise(buffers& data) {
    using namespace webcpp::intrusive::examples::mssmt;
    if (!fill(data.table)) {
        return false;
    }
    branch const v0{.values = &data.table, .version_one = false};
    zero_table const empty{&data.table};
    wi::sparse_aos<sum> store{data.slots};
    tree model{store, empty, v0};
    auto first = leaf("left", 3);
    auto second = leaf("right", 5);
    auto too_big = leaf("left", UINT64_MAX);
    if (!first || !second || !too_big) {
        return false;
    }
    if (!model.insert_or_assign(key{}, *first, data.scratch) ||
        !model.insert_or_assign(key{1}, *second, data.scratch) ||
        !(model.prove(key{}, data.path) == true)) {
        return false;
    }
    auto anchor = model.root();
    if (!anchor || !(wi::verify_sparse_inclusion<256>(*anchor, key{}, *first, data.path,
                                                      wi::lsb_path<256>{}, empty, v0) == true)) {
        return false;
    }
    if (model.insert_or_assign(key{}, *too_big, data.scratch).error() != wi::error::overflow ||
        model.erase(key{}, {}).error() != wi::error::insufficient_capacity ||
        !(model.root() == *anchor) || !model.erase(key{}, data.scratch)) {
        return false;
    }
    wi::mmr<forest_api::digest> range{data.materialized};
    auto const positioned = [](std::uint64_t, auto const& left, auto const& right) {
        return forest_api::parent{}(left, right);
    };
    if (!range.append(first->digest, positioned) || !range.append(second->digest, positioned)) {
        return false;
    }
    forest_api::stump forest{};
    if (!wi::append_forest(forest, first->digest, forest_api::parent{}) ||
        !wi::append_forest(forest, second->digest, forest_api::parent{})) {
        return false;
    }
    std::array<forest_api::claim, 1> removed{
        {{.at = {.height = 0, .offset = 1}, .value = second->digest}},
    };
    std::array<forest_api::digest, 1> proof_nodes{first->digest};
    if (!wi::update_forest(forest, {.targets = removed, .siblings = proof_nodes}, {}, {}, {},
                           data.cells, forest_api::parent{})) {
        return false;
    }
    wi::snapshot_pool<forest_api::digest> snapshots{data.versions};
    auto left = snapshots.leaf(first->digest);
    auto right = snapshots.leaf(second->digest);
    if (!left || !right) {
        return false;
    }
    auto root = snapshots.join(*left, *right, forest_api::parent{});
    if (!root) {
        return false;
    }
    std::array<std::optional<forest_api::digest>, 2> scratch{};
    auto changed = snapshots.replace(*root, 0, second->digest, scratch, forest_api::parent{});
    return changed && snapshots.collect(std::array{*changed}) == 2u;
}

void run_tests() {
    auto storage = std::make_unique<buffers>();
    auto baseline = counters().allocations.load();
    auto previous = counters().releases.load();
    void* (*volatile control)(std::size_t) = &::operator new;
    ::operator delete(control(32));
    BOOST_TEST_EQ(counters().allocations.load(), baseline + 1);
    BOOST_TEST_EQ(counters().releases.load(), previous + 1);
    baseline = counters().allocations.load();
    previous = counters().releases.load();
    auto const passed = exercise(*storage);
    auto const calls = counters().allocations.load() - baseline;
    auto const freed = counters().releases.load() - previous;
    BOOST_TEST(passed);
    BOOST_TEST_EQ(calls, 0u);
    BOOST_TEST_EQ(freed, 0u);
}
}  // namespace

int main() {
    return webcpp::test::checked_main(run_tests);
}
