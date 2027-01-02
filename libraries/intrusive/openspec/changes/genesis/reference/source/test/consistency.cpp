// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/consistency.hpp>

#include <array>
#include <bit>
#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>
#include <cstddef>
#include <limits>
#include <span>
#include <string_view>
#include "support/checked_main.hpp"

namespace {
namespace wi = webcpp::intrusive;
using boost::system::result;
constexpr auto join = [](unsigned l, unsigned r) -> result<unsigned> {
    return (l * 33u) + (r * 713u);
};

result<unsigned> mth(std::size_t offset, std::size_t count) {
    // An independent level-by-level reference promotes the unmatched tail.
    std::array<unsigned, 130> row{};
    if (count > row.size()) {
        return wi::error::insufficient_capacity;
    }
    for (std::size_t i = 0; i < count; ++i) {
        row[i] = static_cast<unsigned>(offset + i + 1);
    }
    while (count > 1) {
        for (std::size_t i = 0; i < count; i += 2) {
            row[i / 2] = i + 1 == count ? row[i] : *join(row[i], row[i + 1]);
        }
        count = (count + 1) / 2;
    }
    return row.front();
}

void check_prefix(std::size_t m, std::size_t n, unsigned newer) {
    std::array<unsigned, 16> out{};
    auto const old = *mth(0, m);
    auto made = wi::make_consistency_proof(m, n, mth, std::span(out));
    if (!BOOST_TEST(made)) {
        return;
    }
    if ((m == 0u) || m == n) {
        BOOST_TEST_EQ(*made, 0u);
    }
    auto const path = std::span(out).first(*made);
    auto ok = wi::verify_consistency(old, m, newer, n, path, join);
    BOOST_TEST(ok && *ok);
    if (m != 0u) {
        auto wrong = wi::verify_consistency(old, m, newer + 1, n, path, join);
        BOOST_TEST(wrong && !*wrong);
    }
    BOOST_TEST(!wi::verify_consistency(old, m, newer, n, out, join));
    if ((*made) != 0u) {
        auto const short_path = path.first(*made - 1);
        auto const before = out;
        BOOST_TEST(wi::make_consistency_proof(m, n, mth, short_path).error() ==
                   wi::error::insufficient_capacity);
        BOOST_TEST(out == before);
        BOOST_TEST(!wi::verify_consistency(old, m, newer, n, short_path, join));
    }
}

void prefixes() {
    std::array<unsigned, 16> out{};
    for (std::size_t n = 0; n <= 130; ++n) {
        unsigned const newer = *mth(0, n);
        for (std::size_t m = 0; m <= n; ++m) {
            check_prefix(m, n, newer);
        }
    }
    // transparency-dev consistency probe 5 uses an opaque equal-sized anchor.
    using opaque = std::string_view;
    auto const unused = [](opaque, opaque) -> result<opaque> { return wi::error::invalid_state; };
    auto same =
        wi::verify_consistency(opaque("don't care 2"), 1, opaque("don't care 2"), 1, {}, unused);
    BOOST_TEST(same && *same);
    BOOST_TEST(!wi::make_consistency_proof(3, 2, mth, std::span(out)));
    BOOST_TEST(!wi::verify_consistency(0u, 3, 0u, 2, {}, join));
    auto const fail = [](auto, auto) -> result<unsigned> { return wi::error::missing_node; };
    BOOST_TEST(wi::make_consistency_proof(3, 6, fail, std::span(out)).error() ==
               wi::error::missing_node);
    auto n = wi::make_consistency_proof(3, 6, mth, std::span(out));
    if (!BOOST_TEST(n)) {
        return;
    }
    BOOST_TEST(wi::verify_consistency(0u, 3, 0u, 6, std::span(out).first(*n), fail).error() ==
               wi::error::missing_node);
    constexpr auto biggest = std::numeric_limits<std::size_t>::max();
    auto count = wi::consistency_size(3, biggest);
    BOOST_TEST(count && *count == std::numeric_limits<std::size_t>::digits + 1);
}
}  // namespace

namespace {
void check_subtree(std::size_t first, std::size_t last, std::size_t n) {
    std::array<unsigned, 16> out{};
    wi::log_interval const interval{.first = first, .last = last};
    auto const aligned = (last == first) || (first % std::bit_ceil(last - first) == 0);
    auto made = wi::make_consistency_proof(interval, n, mth, std::span(out));
    BOOST_TEST(made.has_value() == aligned);
    if (!made) {
        return;
    }
    auto count = wi::consistency_size(interval, n);
    BOOST_TEST(count && *count == *made);
    auto const proof = std::span(out).first(*made);
    auto computed =
        wi::verify_consistency(*mth(first, last - first), interval, *mth(0, n), n, proof, join);
    BOOST_TEST(computed && *computed);
}

void subtrees() {
    for (std::size_t n = 1; n <= 33; ++n) {
        for (std::size_t first = 0; first <= n; ++first) {
            for (std::size_t last = first; last <= n; ++last) {
                check_subtree(first, last, n);
            }
        }
    }
    BOOST_TEST(!wi::consistency_size(wi::log_interval{3, 2}, 4));
    BOOST_TEST(!wi::consistency_size(wi::log_interval{3, 4}, 3));
    BOOST_TEST(!wi::verify_consistency(1u, wi::log_interval{1, 3}, 2u, 3, {}, join));
}
}  // namespace

namespace {
void run_tests() {
    subtrees();
    prefixes();
}
}  // namespace

int main() {
    return webcpp::test::checked_main(run_tests);
}
