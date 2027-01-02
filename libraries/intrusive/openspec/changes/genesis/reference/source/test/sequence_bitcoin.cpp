// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/sequence.hpp>
#include "../example/intrusive/examples/bitcoin/fixture.hpp"

#include <boost/core/lightweight_test.hpp>
#include "support/checked_main.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <optional>
#include <span>

namespace {
namespace wi = webcpp::intrusive;
namespace btc = example::bitcoin;
using btc::commitment;
using btc::digest;

void vectors() {
    std::array<std::optional<commitment>, 4> slots{};
    wi::frontier<commitment> peaks(slots);
    auto const reduce = [&](auto... ids) {
        return wi::compute_root(std::array<commitment, sizeof...(ids)>{commitment{
                                    .hash_value = digest{static_cast<std::uint8_t>(ids)},
                                }...},
                                peaks, btc::parent, btc::duplicate, btc::empty);
    };
    auto z = reduce();
    BOOST_TEST(z && z->hash_value == digest{} && !z->mutated);
    auto one = reduce(1);
    BOOST_TEST(one && one->hash_value == digest{1} && !one->mutated);
    auto two = reduce(1, 2);
    BOOST_TEST(two && two->hash_value ==
                          btc::from_hex(
                              "4bb6dd7f695e21b2665306aa4af643b21aaed64ee28baf98fc0baac77a6e8fff"));
    auto reversed = reduce(2, 1);
    BOOST_TEST(
        reversed &&
        reversed->hash_value ==
            btc::from_hex("4b7afd3deb98202b9f4a17cb238c473491f83744b4724a5ac40a39a6bd6c023d"));
    auto three = reduce(1, 2, 3);
    auto four = reduce(1, 2, 3, 3);
    BOOST_TEST(three && four && !three->mutated && four->mutated &&
               three->hash_value == four->hash_value);
    BOOST_TEST(
        three &&
        three->hash_value ==
            btc::from_hex("6a0d809efdf8c4436bc8f524f88e2dbbeed17b2588bec857f14924c684b5ffe9"));
    auto adjacent = reduce(1, 2, 2, 3);
    auto parents = reduce(1, 2, 1, 2);
    BOOST_TEST(adjacent && !adjacent->mutated);
    BOOST_TEST(parents && parents->mutated);
    auto five = reduce(1, 2, 3, 4, 5);
    BOOST_TEST(five && !five->mutated && five->hash_value == btc::anchor());
    auto const display =
        btc::from_hex("4a5e1e4baab89f3a32518a88c31bc87f618f76673e2cc77ab2127b7afdeda33b");
    auto raw = display;
    std::ranges::reverse(raw);
    BOOST_TEST(raw ==
               btc::from_hex("3ba3edfd7a7b12b27ac72c3e67768f617fc81bc3888a51323a9fb8aa4b1e5e4a"));
    std::ranges::reverse(raw);
    BOOST_TEST(raw == display);
}

void compare_prefix(std::array<digest, 65> const& in, std::size_t count,
                    wi::frontier<commitment> const& f) {
    auto work = in;
    bool mutated = false;
    std::size_t width = count;
    while (width > 1) {
        for (std::size_t i = 0; i < width; i += 2) {
            auto const& l = work[i];
            auto const& r = work[std::min(i + 1, width - 1)];
            mutated |= (i + 1 < width && l == r);
            auto hashed = btc::hash_pair(0, l, r);
            if (!BOOST_TEST(hashed)) {
                return;
            }
            work[i / 2] = *hashed;
        }
        width = (width + 1) / 2;
    }
    auto now = wi::root(f, btc::parent, btc::duplicate, btc::empty);
    BOOST_TEST(now && now->hash_value == work[0] && now->mutated == mutated);
}

void prefix_reference() {
    for (bool const repeat : {false, true}) {
        std::array<digest, 65> in{};
        std::array<std::optional<commitment>, 7> space{};
        wi::frontier<commitment> f(space);
        for (std::size_t count = 1; count <= 65; ++count) {
            in[count - 1][0] =
                static_cast<std::uint8_t>(repeat && count % 6 == 0 ? count - 1 : count);
            if (!BOOST_TEST(wi::append(f, commitment{in[count - 1]}, btc::parent))) {
                return;
            }
            compare_prefix(in, count, f);
        }
    }
}

void altered_path(std::size_t i, std::array<digest, 5> const& ids, std::span<digest> path) {
    if (i == 0) {
        auto flipped = wi::verify_inclusion(btc::anchor(), ids[i], 1, 5, path, btc::hash_pair);
        auto changed = wi::verify_inclusion(btc::anchor(), digest{}, 0, 5, path, btc::hash_pair);
        BOOST_TEST(flipped && !*flipped && changed && !*changed);
    }
    if (i == 4) {
        BOOST_TEST(path[0] == ids[4]);
        path[0][0] ^= 1u;
        BOOST_TEST(!wi::verify_inclusion(btc::anchor(), ids[i], 4, 5, path, btc::hash_pair));
    }
}

void paths() {
    std::array<digest, 5> ids{digest{1}, digest{2}, digest{3}, digest{4}, digest{5}};
    std::array<digest, 4> proof{};
    auto const read = btc::level_reader{ids};
    auto const path = std::span(proof).first(3);
    for (std::size_t i = 0; i < ids.size(); ++i) {
        auto n = wi::make_inclusion_proof(i, 5, read, path);
        if (!BOOST_TEST(n && *n == 3)) {
            return;
        }
        auto ok = wi::verify_inclusion(btc::anchor(), ids[i], i, 5, path, btc::hash_pair);
        BOOST_TEST(ok && *ok);
        BOOST_TEST(
            !wi::verify_inclusion(btc::anchor(), ids[i], i, 5, path.first(2), btc::hash_pair));
        BOOST_TEST(!wi::verify_inclusion(btc::anchor(), ids[i], i, 5, proof, btc::hash_pair));
        BOOST_TEST(!wi::verify_inclusion(btc::anchor(), ids[i], 5, 5, path, btc::hash_pair));
        altered_path(i, ids, path);
    }
}
}  // namespace

namespace {
void run_tests() {
    vectors();
    prefix_reference();
    paths();
}
}  // namespace

int main() {
    return webcpp::test::checked_main(run_tests);
}
