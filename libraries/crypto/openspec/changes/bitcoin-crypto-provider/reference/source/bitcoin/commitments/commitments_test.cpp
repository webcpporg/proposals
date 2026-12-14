// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bitcoin/merkle.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/hash2/sha2.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace {

namespace merkle = webcpp::bitcoin::merkle;
using node = std::array<std::uint8_t, 32>;

bool matches(node const& digest, std::string_view hex) {
    constexpr std::string_view alphabet = "0123456789abcdef";
    if (hex.size() != 2 * digest.size())
        return false;
    for (auto byte : digest) {
        if (hex[0] != alphabet[byte >> 4] || hex[1] != alphabet[byte & 15])
            return false;
        hex.remove_prefix(2);
    }
    return true;
}

// Independent scalar oracle. Allocation here keeps each old level intact.
node scalar_root(std::vector<node> items) {
    if (items.empty())
        return {};
    while (items.size() > 1) {
        if (items.size() % 2)
            items.push_back(items.back());
        std::vector<node> parents(items.size() / 2);
        for (std::size_t i = 0; i < parents.size(); ++i) {
            boost::hash2::sha2_256 first, second;
            first.update(items[2 * i].data(), 32);
            first.update(items[2 * i + 1].data(), 32);
            auto const intermediate = first.result();
            second.update(intermediate.data(), intermediate.size());
            std::ranges::copy(second.result(), parents[i].begin());
        }
        items.swap(parents);
    }
    return items.front();
}

void merkle_tests() {
    std::array<std::uint8_t, 65> malformed{1};
    auto const before = malformed;
    auto invalid = merkle::root_in_place(malformed);
    BOOST_TEST(!invalid && invalid.error() == webcpp::hash::error::invalid_parameters);
    BOOST_TEST(before == malformed);
    auto empty = merkle::root_in_place({});
    BOOST_TEST(empty && !empty->mutated && empty->root == node{});

    std::vector<node> leaves;
    for (std::size_t n = 1; n <= 257; ++n) {
        leaves.push_back(
            node{static_cast<std::uint8_t>(n - 1), static_cast<std::uint8_t>((n - 1) >> 8)});
        std::vector<std::uint8_t> scratch(n * 32 + 2, 0xcc);
        auto bytes = std::span{scratch}.subspan(1, n * 32);
        auto dest = bytes.begin();
        for (auto const& item : leaves)
            dest = std::ranges::copy(item, dest).out;
        auto result = merkle::root_in_place(bytes);
        BOOST_TEST(result && !result->mutated && result->root == scalar_root(leaves));
        BOOST_TEST(scratch.front() == 0xcc && scratch.back() == 0xcc);
        // Cross-check the odd path with repeated hashlib.sha256 in Python.
        if (n == 3)
            BOOST_TEST(result &&
                       matches(result->root,
                               "bfcfa993a9500b71ce1c4b1530cc26318f97db545895f71bd1fd1687532885a7"));
    }
    // Real equal siblings can occur at the leaf level or a higher level.
    for (std::size_t count : {3, 6, 12}) {
        std::array<std::uint8_t, 16 * 32> bytes{};
        for (std::size_t i = 0; i < count; ++i)
            bytes[i * 32] = static_cast<std::uint8_t>(i);
        auto const extra = count / 3;
        std::copy_n(bytes.begin() + (count - extra) * 32, extra * 32, bytes.begin() + count * 32);
        auto copy = bytes;
        auto normal = merkle::root_in_place(std::span{bytes}.first(count * 32));
        auto duplicate = merkle::root_in_place(std::span{copy}.first((count + extra) * 32));
        BOOST_TEST(normal && !normal->mutated && duplicate && duplicate->mutated &&
                   normal->root == duplicate->root);
    }
    std::array<std::uint8_t, 4 * 32> data{};
    data[32] = data[64] = 1;
    data[96] = 2;
    auto neighbors = merkle::root_in_place(data);
    BOOST_TEST(neighbors && !neighbors->mutated);
    data = {};
    data[64] = 1;
    data[96] = 2;
    auto first = merkle::root_in_place(data);
    BOOST_TEST(first && first->mutated);
}
}  // namespace

void test_commitments() {
    merkle_tests();
}
