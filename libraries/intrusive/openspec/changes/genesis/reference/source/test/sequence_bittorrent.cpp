// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/sequence.hpp>
#include "../example/intrusive/examples/torrent/fixture.hpp"

#include <array>
#include <bit>
#include <boost/core/lightweight_test.hpp>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include "support/checked_main.hpp"

namespace {
namespace bt = example::torrent;
namespace wi = webcpp::intrusive;
using bt::digest;

void check_chunk(unsigned n, unsigned p, unsigned chunk, std::array<digest, 9>& pieces,
                 std::optional<digest> const& expected) {
    auto got = bt::hash_file(n, p, chunk, pieces);
    if (!BOOST_TEST(got)) {
        return;
    }
    BOOST_TEST(got->root == expected);
    BOOST_TEST_EQ(got->published, n <= p ? 0u : (n + p - 1) / p);
    if (got->published != 0u) {
        auto r =
            bt::rebuild(std::span(pieces).first(got->published), std::bit_width(p / 16384) - 1);
        BOOST_TEST(r && expected == *r);
    }
}

void chunk_sizes(std::array<digest, 9>& pieces) {
    for (auto const n : {0u, 1u, 16383u, 16384u, 16385u, 32768u, 32769u, 65537u, 131073u}) {
        auto baseline = bt::hash_file(n, 32768, 16384, pieces);
        if (!BOOST_TEST(baseline)) {
            return;
        }
        BOOST_TEST(baseline->root.has_value() == (n != 0));
        for (auto const p : {16384u, 32768u, 65536u, 131072u}) {
            for (auto const chunk : {1u, 3u, 4095u, 16385u}) {
                check_chunk(n, p, chunk, pieces, baseline->root);
            }
        }
    }
}

void files() {
    std::array<digest, 9> pieces{};
    chunk_sizes(pieces);
    auto file = bt::hash_file(65537, 32768, 16384, pieces);
    if (!BOOST_TEST(file && file->root == bt::anchor() && file->published == 3)) {
        return;
    }
    BOOST_TEST(pieces[0] ==
               bt::from_hex("d9e13d0b676ad681164ef0b7b5910d1328ea83a047cad57e619d76bbe3a08525"));
    BOOST_TEST(pieces[1] ==
               bt::from_hex("e28097eaaa55956702cf8195d1a551dbabb63e3d679b294cf33d506a6b5ef479"));
    BOOST_TEST(pieces[2] ==
               bt::from_hex("8a7cb6fc2fcf2b65859480261bf31e6756a35052ece4872bb0a7748a581e2722"));
    for (auto const p : {0u, 1024u, 32767u}) {
        BOOST_TEST(bt::hash_file(65537, p, 10, pieces).error() == wi::error::invalid_parameters);
    }
    BOOST_TEST(bt::hash_file(65537, 32768, 0, pieces).error() == wi::error::invalid_parameters);
    BOOST_TEST(bt::hash_file(65537, 32768, 1, std::span(pieces).first(2)).error() ==
               wi::error::insufficient_capacity);
    std::array<std::uint8_t, 16384> zero_bytes{};
    auto block = webcpp::intrusive::examples::support::sha256({zero_bytes});
    auto z0 = bt::padding(0);
    auto z1 = bt::padding(1);
    auto z2 = bt::padding(2);
    if (!BOOST_TEST(block && z0 && z1 && z2)) {
        return;
    }
    BOOST_TEST(*z0 == digest{} && *block != *z0);
    BOOST_TEST(*z1 ==
               bt::from_hex("f5a5fd42d16a20302798ef6ed309979b43003d2320d9f0e8ea9831a92759fb4b"));
    auto next = bt::parent(1, *z1, *z1);
    BOOST_TEST(next && *z2 == *next);
}

void requests() {
    std::array<digest, 8> blocks{};
    auto file = bt::hash_file(65537, 16384, 16384, blocks);
    if (!BOOST_TEST(file && file->published == 5)) {
        return;
    }
    using request = wi::range_request;
    for (auto const req : {
             request{.base = 0, .index = 0, .length = 4, .proof_layers = 2},
             request{.base = 1, .index = 0, .length = 2, .proof_layers = 1},
         }) {
        std::array<digest, 6> out{};
        auto n = wi::make_range_proof(req, 3, bt::reader{blocks}, std::span(out));
        if (!BOOST_TEST(n && *n == req.length + 1)) {
            return;
        }
        auto const path = std::span(out).first(*n);
        auto ok = wi::verify_range_proof(bt::anchor(), 3, req, req, path, bt::parent);
        BOOST_TEST(ok && *ok);
        out[1][0] ^= 1u;
        auto changed = wi::verify_range_proof(bt::anchor(), 3, req, req, path, bt::parent);
        BOOST_TEST(changed && !*changed);
        auto mismatch = req;
        ++mismatch.base;
        BOOST_TEST(!wi::verify_range_proof(bt::anchor(), 3, req, mismatch, path, bt::parent));
        BOOST_TEST(
            !wi::verify_range_proof(bt::anchor(), 3, req, req, path.first(*n - 1), bt::parent));
        BOOST_TEST(!wi::verify_range_proof(bt::anchor(), 3, req, req, out, bt::parent));
    }
}
}  // namespace

namespace {
void run_tests() {
    files();
    requests();
}
}  // namespace

int main() {
    return webcpp::test::checked_main(run_tests);
}
