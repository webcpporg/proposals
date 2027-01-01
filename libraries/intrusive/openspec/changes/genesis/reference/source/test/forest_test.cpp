// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/forest.hpp>

#include <boost/core/lightweight_test.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

#include <intrusive/examples/utreexo/forest.hpp>

namespace {
using namespace webcpp::intrusive::examples::utreexo;
using wi::error;

void positions() {
    for (unsigned rows = 0; rows < 8; ++rows)
        for (std::uint64_t label = 0; label < (2ULL << rows) - 1; ++label) {
            auto pos = wi::forest_decode(rows, label);
            if (!BOOST_TEST(pos.has_value()))
                return;
            BOOST_TEST(wi::forest_encode(rows, *pos) == label);
            auto large = wi::forest_encode(63, *pos);
            if (!BOOST_TEST(large.has_value()))
                return;
            BOOST_TEST(wi::forest_decode(63, *large) == *pos);
        }
    BOOST_TEST(!wi::forest_decode(64, 0));
    BOOST_TEST(!wi::forest_decode(63, UINT64_MAX));
    BOOST_TEST(wi::forest_decode(63, UINT64_MAX - 1) == (wi::forest_position{63, 0}));
    BOOST_TEST(!wi::forest_encode(3, {4, 0}));
    BOOST_TEST(!wi::forest_encode(3, {0, 8}));
    BOOST_TEST(!wi::forest_workspace(SIZE_MAX, 0, 0, 0, 0));
    BOOST_TEST(!wi::forest_workspace(1, SIZE_MAX, 0, 0, 0));
}

void prefixes() {
    stump current{};
    BOOST_TEST(current.roots().empty());
    for (std::uint8_t n = 1; n <= 15; ++n) {
        auto ready = leaf(n - 1);
        if (!BOOST_TEST(ready.has_value() &&
                        wi::append_forest(current, *ready, parent{}).has_value()))
            return;
        BOOST_TEST_EQ(current.allocated, n);
        BOOST_TEST_EQ(current.roots().size(), static_cast<std::size_t>(std::popcount(n)));
        if (n == 1)
            BOOST_TEST(current.roots()[0] == *ready);
        if (n == 2)
            BOOST_TEST(hex(*current.roots()[0]) ==
                       "02242b37d8e851f1e86f46790298c7097df06893d6226b7c1453c213e91717de");
        if (n == 7)
            BOOST_TEST_EQ(current.roots().size(), 3u);
        if (n == 8)
            BOOST_TEST(hex(*current.roots()[0]) ==
                       "b151a956139bb821d4effa34ea95c17560e0135d1e4661fc23cedc3af49dac42");
        auto remain = n;
        for (auto const& root : current.roots()) {
            auto const width = std::bit_floor(remain);
            std::array<digest, 16> values{};
            for (unsigned i = 0; i < width; ++i)
                values[i] = *leaf(n - remain + i);
            for (unsigned count = width; count > 1; count /= 2)
                for (unsigned j = 0; j < count; j += 2)
                    values[j / 2] = *parent{}(values[j], values[j + 1]);
            BOOST_TEST(root == values[0]);
            remain -= width;
        }
    }
    auto sha512 = webcpp::intrusive::examples::support::sha512({*leaf(0), *leaf(1)});
    auto sha512_256 = parent{}(*leaf(0), *leaf(1));
    if (!BOOST_TEST(sha512 && sha512_256))
        return;
    BOOST_TEST(!std::ranges::equal(*sha512_256, std::span(*sha512).first(32)));
    auto const before = current;
    auto failing = [](digest const&, digest const&) -> boost::system::result<digest> {
        return error::stale;
    };
    BOOST_TEST(wi::append_forest(current, digest{}, failing).error() == error::stale);
    BOOST_TEST(current == before);
    current.allocated = UINT64_MAX >> 1;
    BOOST_TEST(wi::append_forest(current, digest{}, parent{}).error() == error::overflow);
}

void witnesses() {
    stump original{};
    std::vector<cell> scratch(128);
    std::array<digest, 6> initial{};
    for (unsigned i = 0; i < initial.size(); ++i) {
        initial[i] = *leaf(i);
        BOOST_TEST(wi::append_forest(original, initial[i], parent{}).has_value());
    }
    std::array<claim, 3> targets{
        {{{0, 5}, initial[5]}, {{0, 1}, initial[1]}, {{0, 0}, initial[0]}}};
    std::array<digest, 3> path{};
    auto lookup = [&](wi::forest_position node) -> boost::system::result<digest> {
        if (node == wi::forest_position{0, 4})
            return initial[4];
        if (node == wi::forest_position{1, 1})
            return parent{}(initial[2], initial[3]);
        return error::missing_node;
    };
    auto generated = wi::make_forest_proof(original, targets, scratch, path, lookup, parent{});
    if (!BOOST_TEST(generated == 2u))
        return;
    auto aux = std::span(path).first(2);
    auto check = [&](witness data) {
        return wi::verify_forest_proof(original, data, scratch, parent{});
    };
    BOOST_TEST(check({}) == true);
    BOOST_TEST(check({targets, aux}) == true);
    BOOST_TEST(!check({targets, path}));
    BOOST_TEST(!check({targets, aux.first(1)}));
    std::swap(targets[0].value, targets[1].value);
    BOOST_TEST(check({targets, aux}) == false);
    std::swap(targets[0].value, targets[1].value);
    auto copy = targets;
    copy[1] = copy[0];
    BOOST_TEST(!check({copy, aux}));
    copy[1].at = {0, 6};
    BOOST_TEST(!check({copy, aux}));
    BOOST_TEST(!wi::verify_forest_proof(original, {targets, aux}, {}, parent{}));
    BOOST_TEST(!wi::make_forest_proof(original, targets, scratch, aux.first(1), lookup, parent{}));
    auto trusted = original;
    std::array<digest, 1> additions{*leaf(6)};
    path[0][0] ^= 1;
    BOOST_TEST(!wi::update_forest(original, {targets, aux}, additions, {}, {}, scratch, parent{}));
    BOOST_TEST(original == trusted);
    path[0][0] ^= 1;
    // TOP-FOR-010 and SHR-006. A survivor changes address without changing its value.
    std::array<claim, 1> keep{{{{0, 4}, initial[4]}}};
    std::array<digest, 1> old_proof{initial[5]};
    auto changed = wi::update_forest(original, {targets, aux}, additions, {keep, old_proof}, {},
                                     scratch, parent{});
    if (!BOOST_TEST(changed.has_value()))
        return;
    BOOST_TEST_EQ(changed->after.allocated, 7u);
    BOOST_TEST(changed->after.roots()[0] == path[1]);
    BOOST_TEST(changed->after.roots()[1] == initial[4]);
    BOOST_TEST(changed->after.roots()[2] == additions[0]);
    BOOST_TEST(original == trusted);
    std::vector<cell> saved(changed->cells.begin(), changed->cells.end());
    auto saved_state = changed->after;
    std::ranges::fill(scratch, cell{});
    auto promoted = std::ranges::find(saved, true, &cell::target);
    if (!BOOST_TEST(promoted != saved.end()))
        return;
    BOOST_TEST(promoted->origin == keep[0].at);
    BOOST_TEST(promoted->where == (wi::forest_position{1, 2}));
    BOOST_TEST(promoted->value == initial[4]);
    BOOST_TEST_EQ(std::ranges::count(saved, true, &cell::sibling), 0);
    keep[0].at = promoted->where;
    BOOST_TEST(wi::verify_forest_proof(saved_state, {keep, {}}, scratch, parent{}) == true);
    BOOST_TEST_EQ(std::ranges::count(saved, true, &cell::added), 1);
    BOOST_TEST_EQ(std::ranges::count(saved, true, &cell::deleted), 6);
    std::array<claim, 2> peak{{{{0, 4}, initial[4]}, {{0, 5}, initial[5]}}};
    auto gone = wi::update_forest(original, {peak, {}}, {}, {}, {}, scratch, parent{});
    if (!BOOST_TEST(gone.has_value()))
        return;
    BOOST_TEST_EQ(gone->after.allocated, 6u);
    BOOST_TEST(!gone->after.roots()[1]);
}
}  // namespace

int main() {
    positions();
    prefixes();
    witnesses();
    return boost::report_errors();
}
