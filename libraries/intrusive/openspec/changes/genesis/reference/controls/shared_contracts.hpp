// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_TEST_SHARED_CONTRACTS_HPP
#define WEBCPP_TEST_SHARED_CONTRACTS_HPP

#include <webcpp/intrusive/algorithm/append.hpp>
#include <webcpp/intrusive/algorithm/compute_root.hpp>
#include <webcpp/intrusive/algorithm/fold_hashes.hpp>
#include <webcpp/intrusive/algorithm/forest.hpp>
#include <webcpp/intrusive/algorithm/multiproof.hpp>
#include <webcpp/intrusive/algorithm/root.hpp>
#include <webcpp/intrusive/algorithm/sparse.hpp>
#include <webcpp/intrusive/cache.hpp>
#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/frontier_traits.hpp>
#include <webcpp/intrusive/geometry.hpp>

#include <algorithm>
#include <array>
#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <utility>

namespace webcpp::test::shared {
namespace wi = webcpp::intrusive;
using boost::system::result;

inline result<unsigned> ordered(std::size_t, unsigned left, unsigned right) {
    return left * 10u + right;
}

struct dense_contract {
    template <class Tree>
    void operator()(Tree& tree) const {
        for (unsigned i = 0; i < 4; ++i) {
            if (!BOOST_TEST(tree.update_leaf(i, i + 1)))
                return;
        }
        std::array<std::size_t, 5> visits{};
        std::size_t calls = 0;
        auto parent = [&](std::size_t pos, unsigned left, unsigned right) -> result<unsigned> {
            if (calls == visits.size())
                return wi::error::overflow;
            visits[calls++] = pos;
            return ordered(pos, left, right);
        };
        if (!BOOST_TEST(tree.recompute_dirty(parent)))
            return;
        BOOST_TEST(tree.root() && *tree.root() == 154u && calls == 3);
        if (!BOOST_TEST(tree.update_leaf(1, 9u)))
            return;
        BOOST_TEST(!tree.root());
        if (!BOOST_TEST(tree.recompute_dirty(parent)))
            return;
        BOOST_TEST(calls == 5 && tree.root() && *tree.root() == 224u);
        BOOST_TEST(tree.recompute_dirty(parent) && calls == 5);
        BOOST_TEST((visits == std::array<std::size_t, 5>{1, 5, 3, 1, 3}));
        constexpr std::array expected{1u, 19u, 9u, 224u, 3u, 34u, 4u};
        for (std::size_t i = 0; i < expected.size(); ++i)
            BOOST_TEST(tree.find(i) && *tree.find(i) == expected[i]);
    }
};

struct sum {
    unsigned code;
    std::uint64_t amount;
    bool operator==(sum const&) const = default;
};

struct zero {
    result<sum> operator()(std::size_t) const { return sum{}; }
};

struct branch {
    result<sum> operator()(std::size_t, sum left, sum right) const {
        if (right.amount > std::numeric_limits<std::uint64_t>::max() - left.amount)
            return wi::error::overflow;
        return sum{10 * left.code + right.code, left.amount + right.amount};
    }
};

struct sparse_contract {
    template <class Tree>
    void operator()(Tree& tree) const {
        std::array<typename Tree::frame_type, 3> work{};
        typename Tree::key_type a{}, b{1};
        if (!BOOST_TEST(tree.insert_or_assign(a, sum{1, 3}, work)) ||
            !BOOST_TEST(tree.insert_or_assign(b, sum{2, 5}, work)))
            return;
        BOOST_TEST((tree.root() == sum{120, 8}));
        std::array<sum, 2> path{};
        BOOST_TEST(tree.prove(a, path) == true);
        BOOST_TEST((path == std::array{sum{}, sum{20, 5}}));
        BOOST_TEST(wi::verify_sparse_inclusion<2>(sum{120, 8}, a, sum{1, 3}, path,
                                                  wi::lsb_path<2>{}, zero{}, branch{}) == true);
        if (!BOOST_TEST(tree.insert_or_assign(a, sum{4, 7}, work)))
            return;
        BOOST_TEST((tree.root() == sum{420, 12}));
        BOOST_TEST(tree.insert_or_assign(a, sum{4, std::numeric_limits<std::uint64_t>::max()}, work)
                       .error() == wi::error::overflow);
        BOOST_TEST((tree.root() == sum{420, 12}));
        if (!BOOST_TEST(tree.erase(b, work)))
            return;
        BOOST_TEST((tree.root() == sum{400, 7} && tree.leaf_count() == 1));
        BOOST_TEST(tree.prove(b, path) == false);
        BOOST_TEST((path == std::array{sum{}, sum{40, 7}}));
        BOOST_TEST(wi::verify_sparse_absence<2>(sum{400, 7}, b, path, wi::lsb_path<2>{}, zero{},
                                                branch{}) == true);
        BOOST_TEST(wi::verify_sparse_absence<2>(sum{400, 8}, b, path, wi::lsb_path<2>{}, zero{},
                                                branch{}) == false);
    }
};

inline constexpr std::array leaves{1u, 2u, 3u, 4u, 5u};

inline result<unsigned> promote(std::size_t, unsigned value) {
    return value;
}

inline result<unsigned> empty_root() {
    return 0u;
}

template <wi::readable_frontier State>
void check_prefix(State const& state, std::size_t n) {
    constexpr unsigned peaks[][4] = {{}, {1}, {0, 12}, {3, 12}, {0, 0, 154}, {5, 0, 154}};
    constexpr unsigned roots[] = {0, 1, 12, 123, 154, 1545};
    auto const& table = wi::frontier_access<State>::access(state);
    for (unsigned repeat = 0; repeat < 2; ++repeat) {
        BOOST_TEST(wi::root(state, ordered, promote, empty_root) == roots[n]);
        BOOST_TEST(table.leaf_count() == n);
        for (std::size_t h = 0; h < 4; ++h) {
            auto ptr = table.peak(h);
            if (peaks[n][h])
                BOOST_TEST(ptr && *ptr == peaks[n][h]);
            else
                BOOST_TEST(!ptr);
        }
    }
}

struct partition_contract {
    template <wi::resettable_frontier State>
    void operator()(State& state) const {
        auto inputs = std::span(leaves);
        for (std::size_t split = 0; split <= inputs.size(); ++split) {
            wi::frontier_access<State>::access(state).clear();
            if (!BOOST_TEST(wi::append_range(state, inputs.first(split), ordered)))
                return;
            check_prefix(state, split);
            if (!BOOST_TEST(wi::append_range(state, inputs.subspan(split), ordered)))
                return;
            check_prefix(state, 5);
        }
    }
};

struct cache_contract {
    template <class Cache>
    void operator()(Cache& cache) const {
        wi::cache_stamp key{1, 2, 3, 4, 5, 6};
        if (!BOOST_TEST(cache.insert(1, key, 0u)) || !BOOST_TEST(cache.insert(2, key, 9u)))
            return;
        for (auto field :
             {&wi::cache_stamp::tree, &wi::cache_stamp::version, &wi::cache_stamp::topology,
              &wi::cache_stamp::extent, &wi::cache_stamp::generation, &wi::cache_stamp::context}) {
            auto changed = key;
            ++(changed.*field);
            BOOST_TEST(!cache.find(1, changed) &&
                       cache.state(1, changed) == wi::cache_state::stale);
            BOOST_TEST(cache.find(1, key) && *cache.find(1, key) == 0u);
        }
        BOOST_TEST(cache.invalidate(1));
        BOOST_TEST(!cache.find(1, key) && cache.state(1, key) == wi::cache_state::dirty);
        ++key.version;
        BOOST_TEST(cache.insert_or_assign(1, key, 7u));
        BOOST_TEST(cache.find(1, key) && *cache.find(1, key) == 7u);
        --key.version;
        BOOST_TEST(!cache.find(1, key));
        BOOST_TEST(cache.find(2, key) && *cache.find(2, key) == 9u);
    }
};

using node = wi::proof_node<unsigned>;

struct proof_contract {
    template <class Reader, class Slots>
    void operator()(Reader read, Slots& slots) const {
        constexpr wi::proof_context context{wi::perfect_tree(4), 22, 4};
        constexpr std::array<std::size_t, 1> first{0}, last{6};
        auto left = wi::make_multiproof(context, first, read, slots[0]);
        auto right = wi::make_multiproof(context, last, read, slots[1]);
        if (!BOOST_TEST(left && right))
            return;
        auto combined = wi::merge_proofs(154u, context, *left, *right, ordered, slots[2]);
        if (!BOOST_TEST(combined))
            return;
        constexpr std::array targets{node{0, 1}, node{6, 4}};
        constexpr std::array siblings{node{2, 2}, node{4, 3}};
        BOOST_TEST(std::ranges::equal(combined->targets, targets));
        BOOST_TEST(std::ranges::equal(combined->siblings, siblings));
        auto duplicates = std::array{targets[1], targets[0], targets[0]};
        wi::multiproof_view<unsigned> raw{context, duplicates, combined->siblings};
        auto normalized = wi::normalize_proof(context, raw, slots[3]);
        if (!BOOST_TEST(normalized))
            return;
        BOOST_TEST(std::ranges::equal(normalized->targets, targets));
        BOOST_TEST(std::ranges::equal(normalized->siblings, siblings));
        BOOST_TEST(wi::verify_multiproof(154u, context, *normalized, ordered) == true);
        BOOST_TEST(wi::verify_multiproof(155u, context, *normalized, ordered) == false);
        auto part = wi::extract_proof(154u, context, *normalized, first, ordered, slots[4]);
        if (!BOOST_TEST(part))
            return;
        BOOST_TEST(std::ranges::equal(part->targets, left->targets));
        BOOST_TEST(std::ranges::equal(part->siblings, left->siblings));
        BOOST_TEST(wi::verify_multiproof(154u, context, *part, ordered) == true);
        ++duplicates.back().value;
        BOOST_TEST(wi::normalize_proof(context, raw, slots[4]).error() == wi::error::conflict);
    }
};

template <class T>
concept temporary_roots = requires { T{}.roots(); };

struct snapshot_contract {
    template <class Stump, class Buffer>
    void operator()(Stump const& original, Buffer work) const {
        static_assert(!temporary_roots<Stump>);
        auto parent = [](unsigned left, unsigned right) { return ordered(0, left, right); };

        struct addition {
            wi::forest_position position;
            unsigned commitment;
            bool operator==(addition const&) const = default;
        };

        std::array<addition, 3> saved{};
        Stump snapshot{};
        {
            auto first = wi::update_forest(original, {}, std::array{1u, 2u}, {}, {}, work, parent);
            if (!BOOST_TEST(first && first->cells.size() == saved.size()))
                return;
            static_assert(
                std::same_as<decltype(first->cells), std::span<wi::forest_cell<unsigned> const>>);
            static_assert(std::same_as<decltype(first->after), Stump>);
            BOOST_TEST(first->cells.data() == work.data());
            snapshot = first->after;
            for (std::size_t i = 0; i < saved.size(); ++i) {
                auto const& cell = first->cells[i];
                if (!BOOST_TEST(cell.added && cell.value))
                    return;
                saved[i] = {cell.where, *cell.value};
            }
        }
        auto second = wi::update_forest(original, {}, std::array{7u, 8u}, {}, {}, work, parent);
        if (!BOOST_TEST(second && second->cells.size() == saved.size()))
            return;
        BOOST_TEST(
            second->cells.data() == work.data() &&
            std::ranges::any_of(second->cells, [](auto const& cell) { return cell.value == 7u; }));
        BOOST_TEST(second->after.allocated == 2 && second->after.roots()[0] == 78u);
        BOOST_TEST(original.allocated == 0 && original.roots().empty());
        BOOST_TEST(snapshot.allocated == 2 && snapshot.roots()[0] == 12u);
        // Change sets need no particular array order.
        constexpr std::array expected{addition{{0, 0}, 1}, addition{{0, 1}, 2},
                                      addition{{1, 0}, 12}};
        BOOST_TEST(std::ranges::is_permutation(saved, expected));
    }
};

struct fold_contract {
    template <class Position, class Children, class Index>
    void operator()(Position start, Children children, Index index) const {
        std::array<wi::fold_frame<Position, int>, 3> frames{};
        std::array<int, 7> order{};
        std::size_t n = 0;
        auto answer = wi::fold_hashes(
            start, children,
            [&](Position p) -> result<int> {
                constexpr int labels[] = {0, 0, 0, 1, 2, 3, 4};
                return labels[index(p)];
            },
            [](int& value, int&& child) -> result<void> {
                value = value * 10 + child;
                return {};
            },
            [](Position, int&& value) -> result<int> { return value; },
            [&](Position p, int const& value) -> result<void> {
                if (n >= order.size())
                    return wi::error::overflow;
                constexpr int values[] = {154, 12, 34, 1, 2, 3, 4};
                BOOST_TEST(value == values[index(p)]);
                order[n++] = index(p);
                return {};
            },
            std::span(frames));
        BOOST_TEST(answer == 154 && n == order.size());
        BOOST_TEST((order == std::array{3, 4, 1, 5, 6, 2, 0}));
        for (auto const& frame : frames)
            BOOST_TEST(!frame);
    }
};

struct event {
    std::size_t height;
    unsigned left, right;
    bool operator==(event const&) const = default;
};

struct recorder {
    std::array<event, 4> history{};
    std::size_t calls{};
    std::size_t fail_at{};

    result<unsigned> operator()(std::size_t level, unsigned left, unsigned right) {
        if (calls == history.size())
            return wi::error::overflow;
        history[calls++] = {level, left, right};
        if (calls == fail_at)
            return wi::error::stale;
        return ordered(level, left, right);
    }
};

struct trace_contract {
    template <wi::resettable_frontier State>
    void operator()(State& state) const {
        recorder direct{};
        for (auto leaf : leaves)
            if (!BOOST_TEST(wi::append(state, leaf, direct)))
                return;
        BOOST_TEST(wi::root(state, direct, promote, empty_root) == 1545u);
        constexpr std::array expected{event{0, 1, 2}, event{0, 3, 4}, event{1, 12, 34},
                                      event{2, 154, 5}};
        BOOST_TEST(direct.calls == 4 && direct.history == expected);
        wi::frontier_access<State>::access(state).clear();
        recorder delegated{};
        if constexpr (requires {
                          state.carry(1u, delegated);
                          state.finish(delegated, promote, empty_root);
                      }) {
            for (auto leaf : leaves)
                if (!BOOST_TEST(state.carry(leaf, delegated)))
                    return;
            BOOST_TEST(state.finish(delegated, promote, empty_root) == 1545u);
        } else {
            if (!BOOST_TEST(wi::append_range(state, leaves, delegated)))
                return;
            BOOST_TEST(wi::root(state, delegated, promote, empty_root) == 1545u);
        }
        BOOST_TEST(delegated.calls == 4 && delegated.history == direct.history);
        recorder complete{};
        BOOST_TEST(wi::compute_root(leaves, state, complete, promote, empty_root) == 1545u);
        BOOST_TEST(complete.calls == 4 && complete.history == expected);
    }
};

struct failure_contract {
    template <wi::resettable_frontier State>
    void operator()(State& state) const {
        recorder fault{.fail_at = 3};
        unsigned reads = 0;
        auto project = [&](unsigned leaf) {
            ++reads;
            return leaf;
        };
        auto rejected = wi::append_range(state, leaves, fault, project);
        BOOST_TEST(!rejected && rejected.error() == wi::error::stale);
        BOOST_TEST((reads == 4 && fault.calls == 3 && fault.history[2] == event{1, 12, 34}));
        check_prefix(state, 3);
        if (!BOOST_TEST(wi::append_range(state, std::span(leaves).subspan(3), ordered)))
            return;
        check_prefix(state, 5);
    }
};
}  // namespace webcpp::test::shared
#endif
