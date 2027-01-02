// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <array>
#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>
#include <cstddef>
#include <optional>
#include <span>
#include <webcpp/intrusive/cache.hpp>
#include <webcpp/intrusive/consistency.hpp>
#include <webcpp/intrusive/dense.hpp>
#include <webcpp/intrusive/frontier.hpp>
#include <webcpp/intrusive/geometry.hpp>
#include <webcpp/intrusive/sequence.hpp>

namespace {
namespace wi = webcpp::intrusive;
using boost::system::result;
using wi::error;

void sequence() {
    auto reject = [](std::size_t, unsigned, unsigned) -> result<unsigned> { return error::stale; };
    auto tail = [](std::size_t, unsigned value) -> result<unsigned> { return value; };
    auto empty = []() -> result<unsigned> { return 0u; };
    constexpr std::array leaves{1u, 2u};
    std::array<std::optional<unsigned>, 2> slots{};
    wi::frontier<unsigned> peaks(slots);
    BOOST_TEST(wi::compute_root(leaves, peaks, reject, tail, empty).error() == error::stale);
    BOOST_TEST(slots[0] == 1u && !slots[1]);

    auto missing = [](std::size_t, std::size_t) -> result<unsigned> { return error::missing_node; };
    std::array guard{77u};
    BOOST_TEST(wi::make_inclusion_proof(0, 2, missing, std::span<unsigned>{guard}).error() ==
               error::missing_node);
    BOOST_TEST_EQ(guard[0], 77u);

    unsigned calls = 0;
    auto external = [&](std::size_t level, unsigned left, unsigned right) -> result<unsigned> {
        ++calls;
        if (level != 0)
            return error::stale;
        return left + right;
    };
    constexpr std::array path{1u, 2u, 7u};
    constexpr wi::range_request malformed{0, 1, 2, 1};
    constexpr wi::range_request valid{0, 0, 2, 1};
    BOOST_TEST(wi::verify_range_proof(10u, 2, malformed, malformed, path, external).error() ==
               error::invalid_parameters);
    BOOST_TEST_EQ(calls, 0u);
    BOOST_TEST(wi::verify_range_proof(10u, 2, valid, valid, path, external).error() ==
               error::stale);
    BOOST_TEST_EQ(calls, 2u);

    calls = 0;
    auto prior = [&](unsigned left, unsigned right) -> result<unsigned> {
        if (++calls == 2) {
            BOOST_TEST_EQ(left, 3u);
            BOOST_TEST_EQ(right, 3u);
            return error::stale;
        }
        return left + right;
    };
    // With addition, the proof is leaf three, leaf four and the sum of the first pair.
    constexpr std::array prefix{3u, 4u, 3u};
    BOOST_TEST(wi::verify_consistency(6u, 3, 10u, 4, prefix, prior).error() == error::stale);
    BOOST_TEST_EQ(calls, 2u);
}

void empty_cache() {
    std::array<wi::cache_entry<unsigned>, 1> slots{};
    wi::hash_cache<unsigned> cache(slots);
    for (std::size_t slot = 0; slot <= slots.size(); ++slot) {
        BOOST_TEST(cache.state(slot, {}) == wi::cache_state::absent);
        BOOST_TEST(!cache.invalidate(slot));
        BOOST_TEST(!cache.erase(slot));
    }
    BOOST_TEST(!slots[0].value);
}

void dense() {
    using order = wi::inorder_layout;
    using access = wi::trees::storage_traits<wi::dense_aos<unsigned>>;
    using grow = wi::trees::growth_traits<wi::fixed_extent, order>;
    using reduce = wi::trees::reduction_traits<order>;
    using traversal = wi::trees::traversal_traits<wi::all_nodes, order>;
    wi::perfect_tree const singleton(1);
    std::array<wi::dense_slot<unsigned>, 1> external{};
    auto lookup = [&](std::size_t index) { return access::slot({external}, index); };
    auto sum = [](std::size_t, unsigned a, unsigned b) -> result<unsigned> { return a + b; };
    BOOST_TEST(!traversal::contains(singleton, 1, 1));
    BOOST_TEST(grow::assign(singleton, lookup, 1, 3u).error() == error::invalid_parameters);
    external[0].dirty = true;
    BOOST_TEST(reduce::recompute_dirty(singleton, lookup, sum).error() == error::missing_node);
    BOOST_TEST(external[0].dirty && !external[0].value);
    std::array<wi::dense_slot<unsigned>, 3> slots{};
    auto tree = wi::dense_tree<unsigned>::bind(2, slots);
    if (!BOOST_TEST(tree.has_value()))
        return;
    BOOST_TEST(tree->validate_hashes(sum).error() == error::missing_node);
    if (!BOOST_TEST(tree->update_leaf(0, 3u) && tree->update_leaf(1, 5u) &&
                    tree->recompute_dirty(sum)))
        return;
    auto reject = [](std::size_t, unsigned, unsigned) -> result<unsigned> { return error::stale; };
    BOOST_TEST(tree->validate_hashes(reject).error() == error::stale);
    BOOST_TEST(tree->validate_hashes(sum) == true);
}
}  // namespace

int main() {
    sequence();
    empty_cache();
    dense();
    return boost::report_errors();
}
