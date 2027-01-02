// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/sequence.hpp>

#include <array>
#include <bit>
#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>
#include <cstddef>
#include <initializer_list>
#include <limits>
#include <span>
#include "support/checked_main.hpp"

namespace {
namespace wi = webcpp::intrusive;
using boost::system::result;
constexpr wi::range_request original{.base = 0, .index = 0, .length = 4, .proof_layers = 2};
constexpr wi::range_request other_base{.base = 1, .index = 0, .length = 4, .proof_layers = 2};
constexpr wi::range_request other_index{.base = 0, .index = 4, .length = 4, .proof_layers = 2};
constexpr wi::range_request other_length{.base = 0, .index = 0, .length = 8, .proof_layers = 2};
constexpr wi::range_request other_layers{.base = 0, .index = 0, .length = 4, .proof_layers = 3};
static_assert(original == wi::range_request{.base = 0, .index = 0, .length = 4, .proof_layers = 2});
static_assert(original != other_base);
static_assert(original != other_index);
static_assert(original != other_length);
static_assert(original != other_layers);
constexpr auto pair_hash = [](std::size_t level, unsigned left,
                              unsigned right) -> result<unsigned> {
    return ((left * 7u) + (right * 31u)) ^ static_cast<unsigned>(level);
};

struct reader {
    // A perfect tree whose leaves are 1 to 16.
    result<unsigned> operator()(std::size_t level, std::size_t index) const {
        if (level > 4 || index >= (16u >> level)) {
            return wi::error::missing_node;
        }
        std::array<unsigned, 16> row{};
        auto const width = std::size_t{1} << level;
        for (std::size_t i = 0; i < width; ++i) {
            row[i] = static_cast<unsigned>((index * width) + i + 1);
        }
        for (std::size_t h = 0; h < level; ++h) {
            for (std::size_t i = 0; i < (width >> h); i += 2) {
                row[i / 2] = *pair_hash(h, row[i], row[i + 1]);
            }
        }
        return row.front();
    }
};

void check_paths(unsigned expected, std::array<unsigned, 6>& guarded, std::span<unsigned> out) {
    for (std::size_t i = 0; i < 16; ++i) {
        auto n = wi::make_inclusion_proof(i, 16, reader{}, out);
        if (!BOOST_TEST(n && *n == 4)) {
            return;
        }
        auto const leaf = static_cast<unsigned>(i + 1);
        auto ok = wi::verify_inclusion(expected, leaf, i, 16, out, pair_hash);
        BOOST_TEST(ok && *ok);
        auto no = wi::verify_inclusion(expected + 1, leaf, i, 16, out, pair_hash);
        BOOST_TEST(no && !*no);
        BOOST_TEST(!wi::verify_inclusion(expected, leaf, i, 16, out.first(3), pair_hash));
        BOOST_TEST(!wi::verify_inclusion(expected, leaf, i, 16, guarded, pair_hash));
    }
}

void inclusion() {
    auto const expected = *reader{}(4, 0);
    std::array<unsigned, 6> guarded{};
    guarded.front() = guarded.back() = 77;
    auto const out = std::span(guarded).subspan(1, 4);
    check_paths(expected, guarded, out);
    BOOST_TEST_EQ(guarded.front(), 77u);
    BOOST_TEST_EQ(guarded.back(), 77u);
    auto const before = guarded;
    BOOST_TEST(wi::make_inclusion_proof(0, 16, reader{}, out.first(3)).error() ==
               wi::error::insufficient_capacity);
    BOOST_TEST(guarded == before);
    BOOST_TEST(!wi::make_inclusion_proof(16, 16, reader{}, out));
    BOOST_TEST(!wi::make_inclusion_proof(0, 0, reader{}, out));
    auto failed = [](std::size_t, unsigned, unsigned) -> result<unsigned> {
        return wi::error::conflict;
    };
    BOOST_TEST(wi::verify_inclusion(expected, 1u, 0, 16, out, failed).error() ==
               wi::error::conflict);
    BOOST_TEST(!wi::verify_inclusion(expected, 1u, 16, 16, out, pair_hash));
    BOOST_TEST(!wi::verify_inclusion(expected, 1u, 0, 0, {}, pair_hash));
    auto one = wi::verify_inclusion(1u, 1u, 0, 1, {}, pair_hash);
    BOOST_TEST(one && *one);
    BOOST_TEST(wi::inclusion_size(std::numeric_limits<std::size_t>::max()) ==
               std::numeric_limits<std::size_t>::digits);
}

void check_response(std::size_t level, std::size_t len, std::size_t off, std::size_t layers,
                    std::array<unsigned, 16>& response) {
    wi::range_request const req{.base = level, .index = off, .length = len, .proof_layers = layers};
    auto n = wi::make_range_proof(req, 4, reader{}, std::span(response));
    std::size_t const covered = std::bit_width(len) - 2;
    auto const extra = layers > covered ? layers - covered : 0;
    if (!BOOST_TEST(n && *n == len + extra)) {
        return;
    }
    auto const h = level + std::bit_width(len) - 1 + extra;
    auto const anchor = *reader{}(h, off >> (h - level));
    auto const hashes = std::span(response).first(*n);
    auto ok = wi::verify_range_proof(anchor, 4, req, req, hashes, pair_hash);
    BOOST_TEST(ok && *ok);
    ++hashes.front();
    auto bad = wi::verify_range_proof(anchor, 4, req, req, hashes, pair_hash);
    BOOST_TEST(bad && !*bad);
    BOOST_TEST(!wi::verify_range_proof(anchor, 4, req, req, hashes.first(*n - 1), pair_hash));
}

void intervals() {
    std::array<unsigned, 16> response{};
    for (std::size_t level = 0; level < 4; ++level) {
        for (std::size_t len = 2; len <= (16u >> level); len *= 2) {
            for (std::size_t off = 0; off < (16u >> level); off += len) {
                for (std::size_t layers = 0; layers < 4 - level; ++layers) {
                    check_response(level, len, off, layers, response);
                }
            }
        }
    }
    wi::range_request const request{.base = 0, .index = 4, .length = 4, .proof_layers = 3};
    auto other = request;
    ++other.base;
    BOOST_TEST(!wi::verify_range_proof(1u, 4, request, other, response, pair_hash));
    BOOST_TEST(!wi::verify_range_proof(1u, 4, request, request, response, pair_hash));
    BOOST_TEST(!wi::make_range_proof(request, 4, reader{}, std::span(response).first(5)));
    using req = wi::range_request;
    int reads = 0;
    auto const read = [&](auto h, auto i) {
        ++reads;
        return reader{}(h, i);
    };
    for (auto const bad : {
             req{.base = 0, .index = 0, .length = 1, .proof_layers = 3},
             req{.base = 0, .index = 0, .length = 3, .proof_layers = 3},
             req{.base = 0, .index = 1, .length = 4, .proof_layers = 3},
             req{.base = 0, .index = 16, .length = 4, .proof_layers = 3},
             req{.base = 0, .index = 0, .length = 4, .proof_layers = 4},
             req{.base = 5, .index = 0, .length = 2, .proof_layers = 0},
         }) {
        BOOST_TEST(!wi::make_range_proof(bad, 4, read, std::span(response)));
    }
    BOOST_TEST_EQ(reads, 0);
    BOOST_TEST(wi::range_proof_size(req{0, 0, 1024, 9}, 10));
    BOOST_TEST(!wi::range_proof_size(request, std::numeric_limits<std::size_t>::digits));
    auto const missing = [](auto, auto) -> result<unsigned> { return wi::error::missing_node; };
    BOOST_TEST(wi::make_range_proof(request, 4, missing, std::span(response)).error() ==
               wi::error::missing_node);
}
}  // namespace

namespace {
void run_tests() {
    for (auto const received : {other_base, other_index, other_length, other_layers}) {
        BOOST_TEST(original != received);
    }
    inclusion();
    intervals();
}
}  // namespace

int main() {
    return webcpp::test::checked_main(run_tests);
}
