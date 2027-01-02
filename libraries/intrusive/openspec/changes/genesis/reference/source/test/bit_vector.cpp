// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/bit_vector.hpp>

#include <array>
#include <boost/core/lightweight_test.hpp>
#include <cstddef>
#include <cstdint>
#include <ranges>
#include <span>

namespace {
namespace wi = webcpp::intrusive;
using bits = wi::bit_vector_view;
constexpr std::array<std::uint64_t, 2> words{1u, 5u};
constexpr bits mask{words, 65};
static_assert(mask.valid() && mask.size() == 65);
static_assert(mask.test(0) && mask.test(64) && !mask.test(66));
static_assert(mask.find_first_set() == 0 && mask.find_next_set(0) == 64);
static_assert(mask.rank1(65) == 2 && mask.rank0(65) == 63);
static_assert(mask.select1(1) == 64 && mask.select0(62) == 63);
static_assert(bits::word_count(bits::npos) == (bits::npos / 64) + 1);
static_assert(bits::sample_count(256) == 1 && bits::sample_count(257) == 2);
static_assert(std::ranges::size(mask) == 65);
static_assert(bits::word_count(0) == 0 && bits::sample_count(0) == 0);
static_assert(bits::word_count(64) == 1 && bits::word_count(65) == 2);
static_assert(bits::sample_count(bits::npos) == (bits::npos / 256) + 1);

// BIT-001, BIT-002. Compare against individual bits and a forward counter.
void check(bits view, std::span<std::uint64_t const> data) {
    std::size_t ones = 0;
    std::size_t previous = bits::npos;
    for (std::size_t i = 0; i < view.size(); ++i) {
        bool const value = (data[i / 64] & (std::uint64_t{1} << (i % 64))) != 0;
        BOOST_TEST_EQ(view.test(i), value);
        BOOST_TEST_EQ(view.rank1(i), ones);
        BOOST_TEST_EQ(view.rank0(i), i - ones);
        if (value) {
            BOOST_TEST_EQ(view.select1(ones), i);
            BOOST_TEST_EQ(
                previous == bits::npos ? view.find_first_set() : view.find_next_set(previous), i);
            previous = i;
            ++ones;
        } else {
            BOOST_TEST_EQ(view.select0(i - ones), i);
        }
    }
    BOOST_TEST_EQ(view.rank1(view.size()), ones);
    BOOST_TEST_EQ(view.rank0(view.size()), view.size() - ones);
    BOOST_TEST_EQ(view.select1(ones), bits::npos);
    BOOST_TEST_EQ(view.select0(view.size() - ones), bits::npos);
    BOOST_TEST_EQ(previous == bits::npos ? view.find_first_set() : view.find_next_set(previous),
                  bits::npos);
    BOOST_TEST_EQ(view.rank1(view.size() + 1), bits::npos);
    BOOST_TEST_EQ(view.rank0(bits::npos), bits::npos);
    BOOST_TEST_EQ(view.find_next_set(bits::npos), bits::npos);
    BOOST_TEST_EQ(view.select1(bits::npos), bits::npos);
    BOOST_TEST(!view.test(view.size()));
}

// BIT-003. Ranks and samples remain optional even at word and sample boundaries.
void directory() {
    std::array<std::uint64_t, 18> data{};
    std::array<std::size_t, 19> ranks{};
    std::array<std::size_t, 6> set{};
    std::array<std::size_t, 6> clear{};
    for (unsigned mode = 0; mode < 3; ++mode) {
        if (mode < 2) {
            data.fill(mode == 0 ? 0 : ~std::uint64_t{});
        } else {
            for (std::size_t j = 0; j < data.size(); ++j) {
                data[j] = 0x47162ef7482dfb91ULL * (j + 1);
            }
        }
        for (auto const n :
             {0u, 1u, 63u, 64u, 65u, 127u, 128u, 129u, 255u, 256u, 257u, 513u, 1151u, 1152u}) {
            bits const view{data, n};
            check(view, data);
            auto directory = view.indexed(ranks);
            if (!BOOST_TEST(directory.has_value())) {
                return;
            }
            check(*directory, data);
            auto sampled = view.indexed(ranks, set, clear);
            if (!BOOST_TEST(sampled.has_value())) {
                return;
            }
            check(*sampled, data);
            BOOST_TEST_EQ(ranks.back(), 0u);
            BOOST_TEST_EQ(set.back(), 0u);
            BOOST_TEST_EQ(clear.back(), 0u);
        }
    }
}

// For alternating bits both directories cross a sample boundary in the ninth word.
void directory_contents() {
    std::array<std::uint64_t, 9> data{};
    data.fill(0x5555555555555555ULL);
    bits const view{data, 514};
    std::array<std::size_t, 10> ranks{};
    std::array<std::size_t, 3> ones{};
    std::array<std::size_t, 3> zeros{};
    ranks.fill(bits::npos);
    ones.fill(bits::npos);
    zeros.fill(bits::npos);
    auto sampled = view.indexed(ranks, ones, zeros);
    if (!BOOST_TEST(sampled.has_value())) {
        return;
    }
    BOOST_TEST(sampled->valid() && sampled->size() == view.size());
    for (std::size_t i = 0; i < data.size(); ++i) {
        BOOST_TEST_EQ(ranks[i], i * 32);
    }
    BOOST_TEST_EQ(ranks.back(), bits::npos);
    BOOST_TEST((ones == std::array<std::size_t, 3>{0, 512, bits::npos}));
    BOOST_TEST((zeros == std::array<std::size_t, 3>{1, 513, bits::npos}));
    check(*sampled, data);
    BOOST_TEST_EQ(sampled->select0(512), bits::npos);
    BOOST_TEST_EQ(sampled->select1(512), bits::npos);
}

void short_output() {
    std::array<std::uint64_t, 18> data{};
    std::array<std::size_t, 19> ranks{};
    std::array<std::size_t, 6> set{};
    std::array<std::size_t, 6> clear{};
    data.fill(~std::uint64_t{});
    ranks.fill(24);
    set.fill(24);
    bits const full{data, 1152};
    BOOST_TEST(full.indexed(std::span{ranks}.first(17)).error() ==
               wi::error::insufficient_capacity);
    BOOST_TEST(!full.indexed(ranks, std::span{set}.first(4)));
    BOOST_TEST_EQ(ranks[0], 24u);
    BOOST_TEST_EQ(set[0], 24u);
    data.fill(0);
    bits const blank{data, 1152};
    BOOST_TEST(!blank.indexed(ranks, {}, std::span{clear}.first(4)));
    BOOST_TEST_EQ(ranks[0], 24u);
    data[0] = 1;
    data.back() = std::uint64_t{1} << 63u;
    bits const sparse{data, 1152};
    BOOST_TEST_EQ(sparse.find_next_set(0), 1151u);
    BOOST_TEST_EQ(sparse.find_next_set(1151), bits::npos);
    auto sampled_zero = sparse.indexed(ranks, {}, clear);
    if (!BOOST_TEST(sampled_zero.has_value())) {
        return;
    }
    check(*sampled_zero, data);
    BOOST_TEST_EQ(sampled_zero->select0(bits::npos), bits::npos);
    auto sampled_one = sparse.indexed(ranks, set, {});
    if (!BOOST_TEST(sampled_one.has_value())) {
        return;
    }
    check(*sampled_one, data);
}

// BIT-004. A short span must not be read, even by a malformed query.
void invalid() {
    std::array<std::size_t, 3> ranks{};
    for (auto const& view : {bits{words, 129}, bits{words, bits::npos}}) {
        BOOST_TEST(!view.valid());
        BOOST_TEST(!view.test(0));
        BOOST_TEST_EQ(view.rank1(0), bits::npos);
        BOOST_TEST_EQ(view.rank0(0), bits::npos);
        BOOST_TEST_EQ(view.select0(0), bits::npos);
        BOOST_TEST_EQ(view.select1(0), bits::npos);
        BOOST_TEST_EQ(view.find_first_set(), bits::npos);
        BOOST_TEST_EQ(view.find_next_set(0), bits::npos);
        BOOST_TEST(view.indexed(ranks).error() == wi::error::invalid_parameters);
    }
}

void run_tests() {
    directory();
    directory_contents();
    short_output();
    invalid();
}
}  // namespace

int main() {
#ifdef WEBCPP_HAS_EXCEPTIONS
    try {
        run_tests();
    } catch (...) {
        BOOST_ERROR("unexpected exception while checking dictionary tables");
    }
#else
    run_tests();
#endif
    return boost::report_errors();
}
