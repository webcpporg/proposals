// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/algorithm/forest.hpp>
#include <webcpp/intrusive/cache.hpp>
#include <webcpp/intrusive/dense.hpp>
#include <webcpp/intrusive/mmr.hpp>
#include <webcpp/intrusive/snapshot.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>
#include "support/checked_main.hpp"

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace {
namespace wi = webcpp::intrusive;

// The client interprets an occupied zero differently from a structural slot.
// A local observer makes the in-order case sensitive to a second read.
struct commitment {
    unsigned number{};
    unsigned const* completed{};

    bool operator==(commitment const& other) const { return number == other.number; }
};

static_assert(std::regular<commitment>);

[[maybe_unused]] bool operator!(std::optional<commitment> const& value) noexcept {
    return !value.has_value() ||
           (value->number == 0 && (value->completed == nullptr || *value->completed > 0));
}

using stump = wi::forest_stump<commitment>;
using claim = wi::forest_claim<commitment>;
using workspace = std::array<wi::forest_cell<commitment>, 32>;
using witness = wi::forest_witness<commitment>;
constexpr witness no_claims{};
constexpr std::span<std::size_t const> no_indices{};
using result = boost::system::result<commitment>;
bool operator!(result const&) = delete;

stump root_at(std::size_t count, unsigned number) {
    stump state{};
    state.allocated = count;
    state.peaks.front().emplace(commitment{.number = number});
    return state;
}

void witness_and_carry(unsigned left, unsigned right) {
    unsigned calls = 0;
    auto const parent = [&](commitment first, commitment second) -> result {
        ++calls;
        return commitment{.number = (100 * first.number) + second.number + 1};
    };
    auto const expected = root_at(2, (100 * left) + right + 1);
    std::array const targets{claim{.at = {.height = 0, .offset = 0}, .value = {.number = left}}};
    std::array const siblings{commitment{.number = right}};
    workspace scratch{};
    witness const proof{.targets = targets, .siblings = siblings};
    auto const verified = wi::verify_forest_proof(expected, proof, scratch, parent);
    BOOST_TEST(verified && *verified && calls == 1);
    calls = 0;
    auto const initial = root_at(1, left);
    auto const update =
        wi::update_forest(initial, no_claims, siblings, no_claims, no_indices, scratch, parent);
    BOOST_TEST(update && update->after == expected && calls == 1);
    auto const& peak = initial.peaks.front();
    BOOST_TEST(peak.has_value() && peak->number == left);
}

void contraction() {
    auto const initial = root_at(8, 2178);
    std::array const targets{claim{.at = {.height = 0, .offset = 0}, .value = {.number = 1}}};
    constexpr commitment survivor{.number = 2};
    std::array const path{survivor, commitment{.number = 34}, commitment{.number = 638}};
    workspace scratch{};
    // Contracting (1,2) promotes 2. The next combine produces an occupied zero.
    auto const reduce = [](commitment left, commitment right) -> result {
        auto const number =
            left.number == 2 && right.number == 34 ? 0u : (10 * left.number) + right.number;
        return commitment{.number = number};
    };
    witness const removals{.targets = targets, .siblings = path};
    constexpr std::span<commitment const> no_leaves{};
    auto const change =
        wi::update_forest(initial, removals, no_leaves, no_claims, no_indices, scratch, reduce);
    if (BOOST_TEST(change.has_value())) {
        auto const& peak = change->after.peaks.front();
        BOOST_TEST(peak.has_value() && peak->number == 638);
    }
}

void compare_roots() {
    auto const zero = root_at(1, 0);
    auto const two = root_at(1, 2);
    BOOST_TEST(zero != two && two != zero);
    stump vacant{};
    vacant.allocated = 1;
    BOOST_TEST(vacant != zero && zero != vacant);
    BOOST_TEST(vacant == vacant && zero == zero);
}

void dense_reads() {
    using slot = wi::dense_slot<commitment>;
    std::array<slot, 1> one{};
    auto tree = wi::dense_tree<commitment>::bind(1, one);
    BOOST_TEST(tree && tree->update_leaf(0, commitment{.number = 0}) && tree->root() != nullptr);
    unsigned calls = 0;
    std::array<slot, 7> data{};
    auto dense = wi::dense_tree<commitment>::bind(4, data, wi::layout::inorder);
    if (!BOOST_TEST(dense.has_value())) {
        return;
    }
    constexpr std::array values{1u, 0u, 1u, 1u, 2u, 1u, 3u};
    for (std::size_t i = 0; i < data.size(); ++i) {
        data[i].value.emplace(commitment{.number = values[i], .completed = &calls});
    }
    auto const parent = [&](std::size_t, commitment left, commitment right) -> result {
        ++calls;
        return commitment{.number = left.number ^ right.number};
    };
    auto const valid = dense->validate_hashes(parent);
    BOOST_TEST(valid && *valid && calls == 3);
}

void independent_storage() {
    constexpr commitment zero{};
    std::array<wi::cache_entry<commitment>, 2> entries{};
    wi::hash_cache<commitment> cache(entries);
    constexpr wi::cache_stamp stamp{};
    BOOST_TEST(cache.insert(0, stamp, zero));
    BOOST_TEST(cache.find(0, stamp) != nullptr);
    BOOST_TEST(cache.invalidate(0));
    BOOST_TEST(cache.erase(0));
    std::array<wi::snapshot_slot<commitment>, 2> pool_data{};
    wi::snapshot_pool<commitment> pool(pool_data);
    auto const leaf = pool.leaf(zero);
    if (!BOOST_TEST(leaf.has_value())) {
        return;
    }
    auto const freed = pool.collect({});
    BOOST_TEST(freed && *freed == 1 && !pool.at(*leaf).has_value());
    std::array<std::optional<commitment>, 3> nodes{};
    wi::mmr<commitment> history(nodes);
    auto const parent = [](std::uint64_t, commitment left, commitment right) -> result {
        return commitment{.number = left.number + right.number};
    };
    BOOST_TEST(history.append(zero, parent));
    BOOST_TEST(history.append(zero, parent));
    BOOST_TEST(history.size() == 3);
}
}  // namespace

namespace {
void run_tests() {
    witness_and_carry(0, 2);
    witness_and_carry(2, 0);
    contraction();
    compare_roots();
    dense_reads();
    independent_storage();
}
}  // namespace

int main() {
    return webcpp::test::checked_main(run_tests);
}
