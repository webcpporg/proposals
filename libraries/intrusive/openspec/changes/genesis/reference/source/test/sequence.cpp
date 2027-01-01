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
#include <limits>
#include <span>

namespace {
namespace wi = webcpp::intrusive;
using boost::system::result;
auto pair_hash = [](std::size_t level, unsigned left, unsigned right) -> result<unsigned> {
    return (left * 7u + right * 31u) ^ unsigned(level);
};

struct reader {
    // A perfect tree whose leaves are 1 to 16.
    result<unsigned> operator()(std::size_t level, std::size_t index) const {
        if (level > 4 || index >= (16u >> level))
            return wi::error::missing_node;
        if (!level)
            return unsigned(index + 1);
        return pair_hash(level - 1, *(*this)(level - 1, index * 2),
                         *(*this)(level - 1, index * 2 + 1));
    }
};

void inclusion() {
    auto expected = *reader{}(4, 0);
    std::array<unsigned, 6> guarded{};
    guarded.front() = guarded.back() = 77;
    auto out = std::span(guarded).subspan(1, 4);
    for (std::size_t i = 0; i < 16; ++i) {
        auto n = wi::make_inclusion_proof(i, 16, reader{}, out);
        if (!BOOST_TEST(n && *n == 4))
            return;
        unsigned leaf = unsigned(i + 1);
        auto ok = wi::verify_inclusion(expected, leaf, i, 16, out, pair_hash);
        BOOST_TEST(ok && *ok);
        auto no = wi::verify_inclusion(expected + 1, leaf, i, 16, out, pair_hash);
        BOOST_TEST(no && !*no);
        BOOST_TEST(!wi::verify_inclusion(expected, leaf, i, 16, out.first(3), pair_hash));
        BOOST_TEST(!wi::verify_inclusion(expected, leaf, i, 16, guarded, pair_hash));
    }
    BOOST_TEST_EQ(guarded.front(), 77u);
    BOOST_TEST_EQ(guarded.back(), 77u);
    auto before = guarded;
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

void intervals() {
    std::array<unsigned, 16> response{};
    for (std::size_t level = 0; level < 4; ++level) {
        for (std::size_t len = 2; len <= (16u >> level); len *= 2) {
            for (std::size_t off = 0; off < (16u >> level); off += len) {
                for (std::size_t layers = 0; layers < 4 - level; ++layers) {
                    wi::range_request req{level, off, len, layers};
                    auto n = wi::make_range_proof(req, 4, reader{}, std::span(response));
                    std::size_t covered = std::bit_width(len) - 2;
                    auto extra = layers > covered ? layers - covered : 0;
                    if (!BOOST_TEST(n && *n == len + extra))
                        return;
                    auto h = level + std::bit_width(len) - 1 + extra;
                    auto anchor = *reader{}(h, off >> (h - level));
                    auto hashes = std::span(response).first(*n);
                    auto ok = wi::verify_range_proof(anchor, 4, req, req, hashes, pair_hash);
                    BOOST_TEST(ok && *ok);
                    ++hashes.front();
                    auto bad = wi::verify_range_proof(anchor, 4, req, req, hashes, pair_hash);
                    BOOST_TEST(bad && !*bad);
                    BOOST_TEST(!wi::verify_range_proof(anchor, 4, req, req, hashes.first(*n - 1),
                                                       pair_hash));
                }
            }
        }
    }
    wi::range_request request{0, 4, 4, 3};
    auto other = request;
    ++other.base;
    BOOST_TEST(!wi::verify_range_proof(1u, 4, request, other, response, pair_hash));
    BOOST_TEST(!wi::verify_range_proof(1u, 4, request, request, response, pair_hash));
    BOOST_TEST(!wi::make_range_proof(request, 4, reader{}, std::span(response).first(5)));
    using req = wi::range_request;
    int reads = 0;
    auto read = [&](auto h, auto i) {
        ++reads;
        return reader{}(h, i);
    };
    for (auto bad : {req{0, 0, 1, 3}, req{0, 0, 3, 3}, req{0, 1, 4, 3}, req{0, 16, 4, 3},
                     req{0, 0, 4, 4}, req{5, 0, 2, 0}})
        BOOST_TEST(!wi::make_range_proof(bad, 4, read, std::span(response)));
    BOOST_TEST_EQ(reads, 0);
    BOOST_TEST(wi::range_proof_size(req{0, 0, 1024, 9}, 10));
    BOOST_TEST(!wi::range_proof_size(request, std::numeric_limits<std::size_t>::digits));
    auto missing = [](auto, auto) -> result<unsigned> { return wi::error::missing_node; };
    BOOST_TEST(wi::make_range_proof(request, 4, missing, std::span(response)).error() ==
               wi::error::missing_node);
}
}  // namespace

int main() {
    inclusion();
    intervals();
    return boost::report_errors();
}
