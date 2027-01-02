// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Independent sparse path and snapshot regression checks. See sparse-outcomes.md.
#include <webcpp/intrusive/algorithm/sparse.hpp>
#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/snapshot.hpp>
#include <webcpp/intrusive/sparse.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace {
namespace wi = webcpp::intrusive;
using boost::system::result;
using wi::error;

struct empty_provider {
    std::optional<std::size_t> const* failed_height;

    result<unsigned> operator()(std::size_t height) const {
        if (*failed_height == height)
            return error::conflict;
        return 0u;
    }
};

struct parent {
    unsigned* calls;

    result<unsigned> operator()(std::size_t, unsigned left, unsigned right) const {
        ++*calls;
        return 2 * left + right;
    }
};

using bits = wi::lsb_path<3>;
constexpr bits::key_type key{5};
constexpr std::array siblings{2u, 0u, 5u};

// SPO-001 and SPO-002. Check both anchors independently and count reductions.
void verify_paths() {
    unsigned calls = 0;
    parent const combine{&calls};
    std::optional<std::size_t> fault;
    empty_provider const empty_at{&fault};
    auto const short_path = std::span(siblings).first(2);

    BOOST_TEST(
        wi::verify_sparse_update<3>(24u, 26u, key, 3u, 4u, short_path, bits{}, combine).error() ==
        error::invalid_parameters);
    BOOST_TEST(
        wi::verify_sparse_inclusion<3>(18u, key, 0u, siblings, bits{}, empty_at, combine).error() ==
        error::invalid_parameters);
    fault = 0;
    BOOST_TEST(
        wi::verify_sparse_absence<3>(18u, key, short_path, bits{}, empty_at, combine).error() ==
        error::invalid_parameters);
    BOOST_TEST(
        wi::verify_sparse_inclusion<3>(24u, key, 3u, siblings, bits{}, empty_at, combine).error() ==
        error::conflict);
    BOOST_TEST(
        wi::verify_sparse_absence<3>(18u, key, siblings, bits{}, empty_at, combine).error() ==
        error::conflict);
    BOOST_TEST_EQ(calls, 0u);

    fault.reset();
    BOOST_TEST(wi::verify_sparse_update<3>(23u, 26u, key, 3u, 4u, siblings, bits{}, combine) ==
               false);
    BOOST_TEST_EQ(calls, 3u);
    calls = 0;
    BOOST_TEST(wi::verify_sparse_update<3>(24u, 26u, key, 3u, 4u, siblings, bits{}, combine) ==
               true);
    BOOST_TEST_EQ(calls, 6u);
    BOOST_TEST(wi::verify_sparse_update<3>(24u, 27u, key, 3u, 4u, siblings, bits{}, combine) ==
               false);
    BOOST_TEST_EQ(calls, 12u);
    BOOST_TEST(wi::verify_sparse_inclusion<3>(24u, key, 3u, siblings, bits{}, empty_at, combine) ==
               true);
    BOOST_TEST(wi::verify_sparse_absence<3>(18u, key, siblings, bits{}, empty_at, combine) == true);
}

// SPO-003. The only implicit sibling has height one. Check guards outside the supplied spans.
void path_codec() {
    std::optional<std::size_t> fault;
    empty_provider const empty_at{&fault};
    std::array<unsigned, 2> packed{99u, 99u};
    std::array<std::uint8_t, 1> bitmap{};
    BOOST_TEST((wi::compress_sparse_proof<3, unsigned>(std::span(siblings).first(2), packed, bitmap,
                                                       empty_at)
                    .error() == error::invalid_parameters));
    BOOST_TEST((wi::compress_sparse_proof<3, unsigned>(siblings, packed, {}, empty_at).error() ==
                error::invalid_parameters));
    BOOST_TEST((wi::compress_sparse_proof<3, unsigned>(siblings, std::span(packed).first(1), bitmap,
                                                       empty_at)
                    .error() == error::insufficient_capacity));
    BOOST_TEST_EQ(packed.back(), 99u);
    fault = 1;
    BOOST_TEST(
        (wi::compress_sparse_proof<3, unsigned>(siblings, packed, bitmap, empty_at).error() ==
         error::conflict));
    fault.reset();
    auto const count = wi::compress_sparse_proof<3, unsigned>(siblings, packed, bitmap, empty_at);
    if (!BOOST_TEST(count == 2u) || !BOOST_TEST(bitmap.front() == 2u) ||
        !BOOST_TEST((packed == std::array{2u, 5u})))
        return;

    std::array<unsigned, 3> restored{99u, 99u, 99u};
    std::array<unsigned, 4> too_long{};
    std::array const surplus{2u, 5u, 9u, 11u};
    BOOST_TEST((
        wi::expand_sparse_proof<3, unsigned>(packed, bitmap, std::span(restored).first(2), empty_at)
            .error() == error::insufficient_capacity));
    BOOST_TEST_EQ(restored.back(), 99u);
    BOOST_TEST((wi::expand_sparse_proof<3, unsigned>(packed, bitmap, too_long, empty_at).error() ==
                error::invalid_parameters));
    BOOST_TEST((wi::expand_sparse_proof<3, unsigned>(packed, {}, restored, empty_at).error() ==
                error::invalid_parameters));
    BOOST_TEST((wi::expand_sparse_proof<3, unsigned>(surplus, bitmap, restored, empty_at).error() ==
                error::invalid_parameters));
    BOOST_TEST((wi::expand_sparse_proof<3, unsigned>(std::span(surplus).first(3), bitmap, restored,
                                                     empty_at)
                    .error() == error::invalid_parameters));
    fault = 1;
    BOOST_TEST((wi::expand_sparse_proof<3, unsigned>(packed, bitmap, restored, empty_at).error() ==
                error::conflict));
    fault.reset();
    auto const expanded = wi::expand_sparse_proof<3, unsigned>(packed, bitmap, restored, empty_at);
    if (BOOST_TEST(expanded.has_value()))
        BOOST_TEST(restored == siblings);
}

template <class Store>
using tree = wi::sparse_tree<unsigned, wi::sparse_depth<3>, wi::sparse_storage<Store>,
                             wi::sparse_empty<empty_provider>, wi::sparse_parent<parent>>;

// SPO-004. Validation happens when the tree claims a caller-owned arena.
void storage_claims() {
    std::optional<std::size_t> const fault;
    unsigned calls = 0;
    std::array<std::optional<unsigned>, 4> values{};
    std::array<std::array<std::size_t, 2>, 3> links{};
    wi::sparse_soa<unsigned> columns{values, links};
    using split_tree = tree<decltype(columns)>;
    split_tree rejected{columns, {&fault}, {&calls}};
    std::array<split_tree::frame_type, split_tree::workspace_size> scratch{};
    std::array<unsigned, 3> proof{};
    BOOST_TEST(rejected.status().error() == error::invalid_parameters);
    BOOST_TEST(rejected.insert_or_assign(key, 3u, scratch).error() == error::invalid_parameters);
    BOOST_TEST(rejected.at(key).error() == error::invalid_parameters);
    BOOST_TEST(rejected.prove(key, proof).error() == error::invalid_parameters);

    std::array<wi::sparse_slot<unsigned>, 4> slots{};
    wi::sparse_aos<unsigned> rows{slots};
    slots.back().value.emplace(7u);
    {
        tree<decltype(rows)> const occupied{rows, {&fault}, {&calls}};
        BOOST_TEST(occupied.status().error() == error::invalid_state);
    }
    BOOST_TEST(slots.back().value == 7u);
    BOOST_TEST_EQ(calls, 0u);
}

// SPO-005. A failed replacement must leave the previously published leaf and path intact.
void staged_edits() {
    std::array<wi::sparse_slot<unsigned>, 4> slots{};
    wi::sparse_aos<unsigned> rows{slots};
    using model = tree<decltype(rows)>;
    std::optional<std::size_t> fault;
    unsigned calls = 0;
    model index{rows, {&fault}, {&calls}};
    std::array<model::frame_type, model::workspace_size> scratch{};
    std::array<unsigned, 3> proof{};
    if (!BOOST_TEST(index.status().has_value()) ||
        !BOOST_TEST(index.insert_or_assign(key, 3u, scratch).has_value()))
        return;
    auto const unchanged = [&] {
        BOOST_TEST(index.root() == 6u && index.at(key) == 3u);
        BOOST_TEST(index.size() == 4u && index.leaf_count() == 1u);
    };
    unchanged();
    calls = 0;
    fault = 0;
    BOOST_TEST(index.erase({4}, scratch).has_value());
    BOOST_TEST(index.erase(key, scratch).error() == error::conflict);
    BOOST_TEST_EQ(calls, 0u);
    unchanged();
    fault = 1;
    BOOST_TEST(index.insert_or_assign(key, 4u, scratch).error() == error::conflict);
    BOOST_TEST_EQ(calls, 1u);
    BOOST_TEST(index.prove(key, proof).error() == error::conflict);
    unchanged();
    fault.reset();
    if (BOOST_TEST(index.prove(key, proof) == true))
        BOOST_TEST((proof == std::array{0u, 0u, 0u}));
    BOOST_TEST(index.insert_or_assign(key, 4u, scratch).has_value());
    BOOST_TEST(index.root() == 8u && index.at(key) == 4u);
}

using pool = wi::snapshot_pool<unsigned>;

bool matches(pool const& versions, pool::id_type id, unsigned expected) {
    auto const actual = versions.at(id);
    return actual && *actual == expected;
}

// SPO-006. Reclaim a real slot and reuse it before trying its old identity.
void snapshot_identities() {
    std::array<wi::snapshot_slot<unsigned>, 4> slots{};
    pool versions{slots};
    auto const prior = versions.leaf(7u);
    if (!BOOST_TEST(prior.has_value()) || !BOOST_TEST(versions.collect({}) == 1u))
        return;
    auto const left = versions.leaf(2u);
    auto const right = versions.leaf(3u);
    if (!BOOST_TEST(left && right))
        return;
    auto const combine = [](unsigned first, unsigned second) -> result<unsigned> {
        return 10 * first + second;
    };
    std::array<std::optional<unsigned>, 2> scratch{};
    BOOST_TEST(versions.children(*prior).error() == error::stale);
    BOOST_TEST(versions.children(*left).error() == error::missing_node);
    BOOST_TEST(versions.join(*prior, *right, combine).error() == error::stale);
    BOOST_TEST(versions.join(*left, *prior, combine).error() == error::stale);
    BOOST_TEST(versions.replace(*prior, 0, 9u, scratch, combine).error() == error::stale);
    auto const first_root = versions.join(*left, *right, combine);
    auto const second_root = versions.join(*right, *left, combine);
    if (!BOOST_TEST(first_root && second_root))
        return;

    unsigned visits = 0;
    auto const stop = [&](std::uint64_t offset, unsigned before, unsigned after) -> result<void> {
        ++visits;
        BOOST_TEST(offset == 0 && before == 2 && after == 3);
        return error::conflict;
    };
    BOOST_TEST(versions.diff(*prior, *second_root, stop).error() == error::stale);
    BOOST_TEST(versions.diff(*first_root, *prior, stop).error() == error::stale);
    BOOST_TEST(versions.diff(*first_root, *left, stop).error() == error::invalid_parameters);
    BOOST_TEST_EQ(visits, 0u);
    BOOST_TEST(versions.diff(*first_root, *second_root, stop).error() == error::conflict);
    BOOST_TEST_EQ(visits, 1u);
    BOOST_TEST(matches(versions, *first_root, 23u) && matches(versions, *second_root, 32u));
}

// SPO-007. The documented join guard rejects a nested collection request before marking.
void snapshot_publication() {
    std::array<wi::snapshot_slot<unsigned>, 3> slots{};
    pool versions{slots};
    auto const left = versions.leaf(2u);
    auto const right = versions.leaf(3u);
    if (!BOOST_TEST(left && right))
        return;
    std::array const retained{*left, *right};
    auto const reject = [&](unsigned, unsigned) -> result<unsigned> {
        BOOST_TEST(versions.collect(retained).error() == error::invalid_state);
        return error::conflict;
    };
    BOOST_TEST(versions.join(*left, *right, reject).error() == error::conflict);
    BOOST_TEST_EQ(versions.size(), 2u);

    unsigned calls = 0;
    auto const combine = [&](unsigned first, unsigned second) -> result<unsigned> {
        ++calls;
        return first + second;
    };
    auto const root = versions.join(*left, *right, combine);
    if (!BOOST_TEST(root.has_value()))
        return;
    std::array<std::optional<unsigned>, 2> scratch{};
    BOOST_TEST(versions.join(*left, *right, combine).error() == error::insufficient_capacity);
    BOOST_TEST(versions.replace(*root, 1, 4u, scratch, combine).error() ==
               error::insufficient_capacity);
    BOOST_TEST_EQ(calls, 1u);
    BOOST_TEST(versions.size() == 3u && matches(versions, *root, 5u));
}

// SPO-008. Share children at each level and leave capacity for the rejected join.
void snapshot_height() {
    std::array<wi::snapshot_slot<unsigned>, 65> slots{};
    pool versions{slots};
    auto const leaf = versions.leaf(1u);
    if (!BOOST_TEST(leaf.has_value()))
        return;
    unsigned calls = 0;
    auto const combine = [&](unsigned first, unsigned second) -> result<unsigned> {
        ++calls;
        return first | second;
    };
    auto root = *leaf;
    for (unsigned level = 0; level < 63; ++level) {
        auto const next = versions.join(root, root, combine);
        if (!BOOST_TEST(next.has_value()))
            return;
        root = *next;
    }
    BOOST_TEST(versions.join(root, root, combine).error() == error::depth_exceeded);
    BOOST_TEST_EQ(calls, 63u);
    BOOST_TEST_EQ(versions.size(), 64u);
    BOOST_TEST(matches(versions, root, 1u));
}
}  // namespace

int main() {
    verify_paths();
    path_codec();
    storage_claims();
    staged_edits();
    snapshot_identities();
    snapshot_publication();
    snapshot_height();
    return boost::report_errors();
}
