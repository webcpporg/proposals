// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include "support/iterator_laws.hpp"

#include <webcpp/intrusive/forest.hpp>

#include <boost/core/lightweight_test.hpp>
#include "support/checked_main.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <utility>
#include <vector>

#include <intrusive/examples/utreexo/forest.hpp>

namespace {
using namespace webcpp::intrusive::examples::utreexo;
using wi::error;

// The root span borrows the occupied prefix, including any vacant peak.
void root_ranges() {
    using webcpp::test::check_iterator_laws;
    wi::forest_stump<unsigned> state{};
    auto const& view = state;
    check_iterator_laws(state.roots());
    check_iterator_laws(view.roots());
    state.allocated = 7;
    auto const entries = state.roots();
    BOOST_TEST_EQ(entries.size(), 3u);
    entries[0] = 12u;
    entries[2] = 0u;
    check_iterator_laws(entries);
    check_iterator_laws(view.roots());
    BOOST_TEST(view.roots().data() == entries.data());
    BOOST_TEST(view.roots()[0] == 12u && !view.roots()[1] && view.roots()[2] == 0u);
    auto copy = state;
    BOOST_TEST(copy == view);
    copy.roots()[1] = 0u;
    BOOST_TEST(copy != view);
    copy = state;
    copy.allocated = 3;
    BOOST_TEST(copy != view);
    constexpr wi::forest_position first{.height = 0, .offset = 0};
    constexpr wi::forest_position next{.height = 0, .offset = 1};
    static_assert(first < next);
    using claim = wi::forest_claim<unsigned>;
    constexpr claim left{.at = first, .value = 1};
    BOOST_TEST((left == claim{.at = first, .value = 1}));
    BOOST_TEST((left != claim{.at = next, .value = 1}));
    BOOST_TEST((left != claim{.at = first, .value = 2}));
}

void round_trip(unsigned rows, std::uint64_t label) {
    auto const pos = wi::forest_decode(rows, label);
    if (!BOOST_TEST(pos.has_value())) {
        return;
    }
    BOOST_TEST(wi::forest_encode(rows, *pos) == label);
    auto const large = wi::forest_encode(63, *pos);
    if (!BOOST_TEST(large.has_value())) {
        return;
    }
    BOOST_TEST(wi::forest_decode(63, *large) == *pos);
}

void positions() {
    for (unsigned rows = 0; rows < 8; ++rows) {
        for (std::uint64_t label = 0; label < (2ULL << rows) - 1; ++label) {
            round_trip(rows, label);
        }
    }
    constexpr wi::forest_position top{.height = 63, .offset = 0};
    BOOST_TEST(!wi::forest_decode(64, 0));
    BOOST_TEST(!wi::forest_decode(63, UINT64_MAX));
    BOOST_TEST(wi::forest_decode(63, UINT64_MAX - 1) == top);
    BOOST_TEST(!wi::forest_encode(3, {.height = 4, .offset = 0}));
    BOOST_TEST(!wi::forest_encode(3, {.height = 0, .offset = 8}));
    BOOST_TEST(!wi::forest_workspace(SIZE_MAX, 0, 0, 0, 0));
    BOOST_TEST(!wi::forest_workspace(1, SIZE_MAX, 0, 0, 0));
}

// Rebuild each peak independently using level-by-level reduction.
void rebuild_peaks(stump const& current, std::uint8_t n) {
    auto remain = n;
    for (auto const& root : current.roots()) {
        auto const width = std::bit_floor(remain);
        std::array<digest, 16> values{};
        for (unsigned i = 0; i < width; ++i) {
            auto const item = leaf(static_cast<std::uint8_t>(n - remain + i));
            if (!BOOST_TEST(item.has_value())) {
                return;
            }
            values[i] = *item;
        }
        for (unsigned count = width; count > 1; count /= 2) {
            for (unsigned j = 0; j < count; j += 2) {
                auto const pair = parent{}(values[j], values[j + 1]);
                if (!BOOST_TEST(pair.has_value())) {
                    return;
                }
                values[j / 2] = *pair;
            }
        }
        BOOST_TEST(root == values[0]);
        remain -= width;
    }
}

void check_prefix(stump const& current, std::uint8_t n, digest const& ready) {
    BOOST_TEST_EQ(current.allocated, n);
    if (!BOOST_TEST(current.roots().size() == static_cast<std::size_t>(std::popcount(n)))) {
        return;
    }
    auto const& first = current.roots().front();
    if (!first) {
        BOOST_ERROR("The largest peak is vacant");
        return;
    }
    if (n == 1) {
        BOOST_TEST(*first == ready);
    }
    if (n == 2) {
        BOOST_TEST(hex(*first) ==
                   "02242b37d8e851f1e86f46790298c7097df06893d6226b7c1453c213e91717de");
    }
    if (n == 7) {
        BOOST_TEST_EQ(current.roots().size(), 3u);
    }
    if (n == 8) {
        BOOST_TEST(hex(*first) ==
                   "b151a956139bb821d4effa34ea95c17560e0135d1e4661fc23cedc3af49dac42");
    }
}

void prefixes() {
    stump current{};
    BOOST_TEST(current.roots().empty());
    for (std::uint8_t n = 1; n <= 15; ++n) {
        auto const ready = leaf(n - 1);
        if (!BOOST_TEST(ready.has_value() &&
                        wi::append_forest(current, *ready, parent{}).has_value())) {
            return;
        }
        check_prefix(current, n, *ready);
        rebuild_peaks(current, n);
    }
    auto const left = leaf(0);
    auto const right = leaf(1);
    if (!BOOST_TEST(left && right)) {
        return;
    }
    auto const sha512 = webcpp::intrusive::examples::support::sha512({*left, *right});
    auto const sha512_256 = parent{}(*left, *right);
    if (!BOOST_TEST(sha512 && sha512_256)) {
        return;
    }
    BOOST_TEST(!std::ranges::equal(*sha512_256, std::span(*sha512).first(32)));
    auto const before = current;
    auto const failing = [](digest const&, digest const&) -> boost::system::result<digest> {
        return error::stale;
    };
    BOOST_TEST(wi::append_forest(current, digest{}, failing).error() == error::stale);
    BOOST_TEST(current == before);
    current.allocated = UINT64_MAX >> 1u;
    BOOST_TEST(wi::append_forest(current, digest{}, parent{}).error() == error::overflow);
}

void check_witnesses(stump const& original, std::array<claim, 3>& targets,
                     std::array<digest, 3> const& path, std::span<cell> scratch) {
    auto const aux = std::span(path).first(2);
    auto const check = [&](witness data) {
        return wi::verify_forest_proof(original, data, scratch, parent{});
    };
    BOOST_TEST(check({}) == true);
    BOOST_TEST(check({.targets = targets, .siblings = aux}) == true);
    BOOST_TEST(!check({.targets = targets, .siblings = path}));
    BOOST_TEST(!check({.targets = targets, .siblings = aux.first(1)}));
    std::swap(targets[0].value, targets[1].value);
    BOOST_TEST(check({.targets = targets, .siblings = aux}) == false);
    std::swap(targets[0].value, targets[1].value);
    auto copy = targets;
    copy[1] = copy[0];
    BOOST_TEST(!check({.targets = copy, .siblings = aux}));
    copy[1].at = {.height = 0, .offset = 6};
    BOOST_TEST(!check({.targets = copy, .siblings = aux}));
    BOOST_TEST(
        !wi::verify_forest_proof(original, {.targets = targets, .siblings = aux}, {}, parent{}));
}

void check_survivor(wi::forest_change<digest> const& changed, std::array<claim, 1>& keep,
                    std::span<cell> scratch) {
    std::vector<cell> saved(changed.cells.begin(), changed.cells.end());
    auto const saved_state = changed.after;
    std::ranges::fill(scratch, cell{});
    auto const promoted = std::ranges::find(saved, true, &cell::target);
    if (!BOOST_TEST(promoted != saved.end())) {
        return;
    }
    BOOST_TEST(promoted->origin == keep[0].at);
    BOOST_TEST(promoted->where == (wi::forest_position{.height = 1, .offset = 2}));
    BOOST_TEST(promoted->value == keep[0].value);
    BOOST_TEST_EQ(std::ranges::count(saved, true, &cell::sibling), 0);
    keep[0].at = promoted->where;
    BOOST_TEST(wi::verify_forest_proof(saved_state, {.targets = keep}, scratch, parent{}) == true);
    BOOST_TEST_EQ(std::ranges::count(saved, true, &cell::added), 1);
    BOOST_TEST_EQ(std::ranges::count(saved, true, &cell::deleted), 6);
}

bool seed_forest(stump& original, std::array<digest, 6>& initial) {
    for (unsigned i = 0; i < initial.size(); ++i) {
        auto const item = leaf(static_cast<std::uint8_t>(i));
        if (!BOOST_TEST(item.has_value())) {
            return false;
        }
        initial[i] = *item;
        if (!BOOST_TEST(wi::append_forest(original, initial[i], parent{}).has_value())) {
            return false;
        }
    }
    return true;
}

void witnesses() {
    stump original{};
    std::vector<cell> scratch(128);
    std::array<digest, 6> initial{};
    if (!seed_forest(original, initial)) {
        return;
    }
    auto const target = [&](std::size_t index) {
        return claim{.at = {.height = 0, .offset = index}, .value = initial[index]};
    };
    std::array targets{target(5), target(1), target(0)};
    std::array<digest, 3> path{};
    auto const lookup = [&](wi::forest_position node) -> boost::system::result<digest> {
        if (node == wi::forest_position{.height = 0, .offset = 4}) {
            return initial[4];
        }
        if (node == wi::forest_position{.height = 1, .offset = 1}) {
            return parent{}(initial[2], initial[3]);
        }
        return error::missing_node;
    };
    auto const generated =
        wi::make_forest_proof(original, targets, scratch, path, lookup, parent{});
    if (!BOOST_TEST(generated == 2u)) {
        return;
    }
    check_witnesses(original, targets, path, scratch);
    auto const aux = std::span(path).first(2);
    BOOST_TEST(!wi::make_forest_proof(original, targets, scratch, aux.first(1), lookup, parent{}));
    auto const trusted = original;
    auto const extra = leaf(6);
    if (!BOOST_TEST(extra.has_value())) {
        return;
    }
    std::array<digest, 1> const additions{*extra};
    witness const removals{.targets = targets, .siblings = aux};
    path[0][0] ^= 1u;
    BOOST_TEST(!wi::update_forest(original, removals, additions, {}, {}, scratch, parent{}));
    BOOST_TEST(original == trusted);
    path[0][0] ^= 1u;
    // TOP-FOR-010 and SHR-006. A survivor changes address without changing its value.
    std::array keep{target(4)};
    std::array<digest, 1> const old_proof{initial[5]};
    witness const retained{.targets = keep, .siblings = old_proof};
    auto const changed =
        wi::update_forest(original, removals, additions, retained, {}, scratch, parent{});
    if (!BOOST_TEST(changed.has_value())) {
        return;
    }
    BOOST_TEST_EQ(changed->after.allocated, 7u);
    BOOST_TEST(changed->after.roots()[0] == path[1]);
    BOOST_TEST(changed->after.roots()[1] == initial[4]);
    BOOST_TEST(changed->after.roots()[2] == additions[0]);
    BOOST_TEST(original == trusted);
    check_survivor(*changed, keep, scratch);
    std::array const peak{target(4), target(5)};
    witness const erase_peak{.targets = peak};
    witness const no_survivors{};
    auto const gone =
        wi::update_forest(original, erase_peak, {}, no_survivors, {}, scratch, parent{});
    if (!BOOST_TEST(gone.has_value())) {
        return;
    }
    BOOST_TEST_EQ(gone->after.allocated, 6u);
    BOOST_TEST(!gone->after.roots()[1]);
}
}  // namespace

namespace {
void run_tests() {
    root_ranges();
    positions();
    prefixes();
    witnesses();
}
}  // namespace

int main() {
    return webcpp::test::checked_main(run_tests);
}
