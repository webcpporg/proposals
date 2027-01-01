// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Cross-check two representations and a level-by-level oracle without a hash library.
#include <webcpp/intrusive/algorithm/compute_root.hpp>
#include <webcpp/intrusive/frontier.hpp>

#include <array>
#include <bit>
#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>

namespace {
namespace wi = webcpp::intrusive;
using boost::system::result;
using word = std::uint32_t;
constexpr std::size_t height = 10;
constexpr std::size_t limit = (1u << height) - 1;

// A scatter table supplied by an application. Inactive cells remain alive.
struct directory {
    using value_type = word;
    std::array<word*, height> addresses;
    std::uint16_t count{};

    [[nodiscard]] std::uint16_t leaf_count() const noexcept { return count; }

    [[nodiscard]] std::uint16_t leaf_capacity() const noexcept { return limit; }

    [[nodiscard]] word const* peak(std::size_t level) const noexcept {
        if (level >= height || (count & (1u << level)) == 0) {
            return nullptr;
        }
        return addresses[level];
    }

    void publish(std::size_t level, word value) noexcept {
        *addresses[level] = value;
        ++count;
    }

    void clear() noexcept { count = 0; }
};

static_assert(wi::resettable_frontier<directory>);

struct event {
    std::size_t level;
    word left;
    word right;
    bool tail;
    bool operator==(event const&) const = default;
};

struct recorder {
    std::array<event, 2 * height> trace{};
    std::size_t count{};

    result<word> operator()(std::size_t level, word left, word right) {
        if (count == trace.size()) {
            return wi::error::overflow;
        }
        trace[count++] = {level, left, right, false};
        return (left * 17u) + (right * 31u) + static_cast<word>(level);
    }

    result<word> operator()(std::size_t level, word right) {
        auto value = (*this)(level, right, right);
        if (value) {
            trace[count - 1].tail = true;
        }
        return value;
    }

    bool operator==(recorder const&) const = default;
};

struct record {
    word key;
};

word oracle(std::span<record const> input) {
    std::array<word, limit> row{};
    for (std::size_t i = 0; i < input.size(); ++i) {
        row[i] = input[i].key;
    }
    word level = 0;
    for (auto width = input.size(); width > 1; width = (width + 1) / 2) {
        for (std::size_t i = 0; i < width; i += 2) {
            auto const peer = i + 1 == width ? i : i + 1;
            row[i / 2] = (17u * row[i]) + (31u * row[peer]) + level;
        }
        ++level;
    }
    return row[0];
}

void compare() {
    std::array<std::optional<word>, height> slots{};
    wi::frontier<word> borrowed(slots);
    std::array<word, 2 * height> data{};
    directory scattered{};
    for (std::size_t h = 0; h < height; ++h) {
        scattered.addresses[h] = &data[2 * ((h * 7) % height)];
    }
    std::array<record, limit> leaves{};
    auto empty = []() -> result<word> { return 0u; };
    std::size_t carries = 0;
    for (std::size_t n = 0; n <= limit; ++n) {
        recorder first, second;
        if (n != 0) {
            leaves[n - 1].key = static_cast<word>(n * 19);
            auto const key = leaves[n - 1].key;
            if (!BOOST_TEST(wi::append(borrowed, key, first)) ||
                !BOOST_TEST(wi::append(scattered, key, second))) {
                return;
            }
            carries += first.count;
            BOOST_TEST(first == second);
            BOOST_TEST_EQ(carries, n - static_cast<std::size_t>(std::popcount(n)));
        }
        auto const expected = oracle(std::span(leaves).first(n));
        BOOST_TEST(wi::root(std::as_const(borrowed), first, first, empty) == expected);
        BOOST_TEST(wi::root(std::as_const(scattered), second, second, empty) == expected);
        BOOST_TEST(first == second);
        BOOST_TEST(borrowed.leaf_count() == n && scattered.leaf_count() == n);
        for (std::size_t h = 0; h < height; ++h) {
            auto const* value = scattered.peak(h);
            BOOST_TEST(slots[h].has_value() == (value != nullptr));
            if (value != nullptr) {
                BOOST_TEST(slots[h] == *value);
            }
            BOOST_TEST_EQ(data[(2 * h) + 1], 0u);
        }
    }

    auto parent = [](std::size_t h, word l, word r) -> result<word> {
        return (17u * l) + (31u * r) + static_cast<word>(h);
    };
    auto duplicate = [&](std::size_t h, word last) { return parent(h, last, last); };
    auto const expected = oracle(leaves);
    for (std::size_t split = 0; split <= limit; ++split) {
        scattered.clear();
        auto const inputs = std::span(leaves);
        BOOST_TEST(wi::append_range(scattered, inputs.first(split), parent, &record::key));
        BOOST_TEST(wi::append_range(scattered, inputs.subspan(split), parent, &record::key));
        BOOST_TEST(wi::root(scattered, parent, duplicate, empty) == expected);
    }
    BOOST_TEST(wi::compute_root(leaves, scattered, parent, duplicate, empty, &record::key) ==
               expected);
    BOOST_TEST(wi::append(scattered, 1u, parent).error() == wi::error::insufficient_capacity);
    BOOST_TEST(wi::append(borrowed, 1u, parent).error() == wi::error::insufficient_capacity);
}
}  // namespace

int main() {
    compare();
    return boost::report_errors();
}
