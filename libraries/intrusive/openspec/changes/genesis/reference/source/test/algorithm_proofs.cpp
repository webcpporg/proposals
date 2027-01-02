// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/algorithm/consistency.hpp>
#include <webcpp/intrusive/algorithm/multiproof.hpp>
#include <webcpp/intrusive/algorithm/sequence.hpp>
#include <webcpp/intrusive/algorithm/sparse.hpp>

#include <array>
#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>
#include <cstddef>
#include <cstdint>
#include <ranges>
#include <span>
#include "support/checked_main.hpp"

namespace {
namespace wi = webcpp::intrusive;
using boost::system::result;

struct record {
    unsigned code;
    bool available;
};

// Logical leaf row 1, 2, 3, 4 with the ordered operation 31 * left + right.
constexpr std::array<record, 7> external{
    {
        {.code = 1, .available = true},
        {.code = 33, .available = true},
        {.code = 2, .available = true},
        {.code = 1120, .available = false},
        {.code = 3, .available = true},
        {.code = 97, .available = true},
        {.code = 4, .available = true},
    },
};

result<unsigned> pair(std::size_t /*level*/, unsigned left, unsigned right) {
    return (left * 31) + right;
}

// A level_reader can require lvalues. Its private coordinates must not
// alias the loop counters used for subsequent lookups.
void reader_coordinates() {
    auto const read = [](std::size_t& height, std::size_t& index) -> result<unsigned> {
        auto const value = static_cast<unsigned>((10 * height) + index);
        ++height;
        index = 0;
        return value;
    };
    static_assert(wi::level_reader<decltype(read), unsigned>);
    std::array<unsigned, 3> out{};
    BOOST_TEST(wi::make_inclusion_proof(0, 4, read, std::span(out)) == 2u);
    BOOST_TEST(out[0] == 1 && out[1] == 11);
    constexpr wi::range_request request{.base = 0, .index = 0, .length = 2, .proof_layers = 1};
    BOOST_TEST(wi::make_range_proof(request, 2, read, std::span(out)) == 3u);
    BOOST_TEST((out == std::array<unsigned, 3>{0, 1, 11}));
}

void test_accessors() {
    auto values = external | std::views::transform(&record::code);
    auto by_position = [&](std::size_t position) -> result<unsigned> {
        if (position >= external.size() || !external[position].available) {
            return wi::error::missing_node;
        }
        return values[static_cast<std::ptrdiff_t>(position)];
    };
    auto const by_level = [&](std::size_t level, std::size_t index) {
        return by_position((((2 * index) + 1) << level) - 1);
    };
    static_assert(wi::level_reader<decltype(by_level), unsigned>);
    static_assert(!wi::level_reader<decltype(by_position), unsigned>);
    std::array<unsigned, 2> path{};
    BOOST_TEST(wi::make_inclusion_proof(0, 4, by_level, std::span(path)) == 2u);
    BOOST_TEST(wi::verify_inclusion(1120u, 1u, 0, 4, path, pair) == true);
    BOOST_TEST(wi::verify_inclusion(1120u, 5u, 0, 4, path, pair) == false);

    wi::range_request const request{.base = 0, .index = 0, .length = 4, .proof_layers = 1};
    std::array<unsigned, 4> response{};
    BOOST_TEST(wi::make_range_proof(request, 2, by_level, std::span(response)) == 4u);
    std::array<std::size_t, 3> levels{};
    std::size_t calls = 0;
    auto combine = [&](std::size_t level, unsigned left, unsigned right) -> result<unsigned> {
        if (calls == levels.size()) {
            return wi::error::overflow;
        }
        levels[calls++] = level;
        return pair(level, left, right);
    };
    BOOST_TEST(wi::verify_range_proof(1120u, 2, request, request, response, combine) == true);
    BOOST_TEST((calls == 3 && levels == std::array<std::size_t, 3>{0, 0, 1}));
    auto fail = [&](std::size_t, unsigned, unsigned) -> result<unsigned> {
        ++calls;
        return wi::error::stale;
    };
    BOOST_TEST(wi::verify_range_proof(1120u, 2, request, request, response, fail).error() ==
               wi::error::stale);
    BOOST_TEST_EQ(calls, 4u);

    std::array<wi::proof_node<unsigned>, 4> out{};
    std::array<std::size_t, 2> targets{6, 0};
    wi::proof_context context{.shape = wi::perfect_tree(4), .domain = 7, .generation = 1};
    BOOST_TEST_EQ(wi::multiproof_capacity(context.shape), out.size());
    auto proof = wi::make_multiproof(context, targets, by_position, std::span(out));
    if (!BOOST_TEST(proof.has_value())) {
        return;
    }
    BOOST_TEST(wi::validate_multiproof(context, *proof));
    BOOST_TEST(wi::verify_multiproof(1120u, context, *proof, pair) == true);
    ++context.generation;
    BOOST_TEST(wi::validate_multiproof(context, *proof).error() == wi::error::stale);
    BOOST_TEST(!wi::verify_multiproof(1120u, context, *proof, pair));

    auto const subtree = [&](std::size_t offset, std::size_t length) {
        return by_position((2 * offset) + length - 1);
    };
    auto const parent = [](unsigned left, unsigned right) { return pair(0, left, right); };
    std::array<unsigned, 1> suffix{};
    BOOST_TEST(wi::make_consistency_proof(2, 4, subtree, std::span(suffix)) == 1u);
    BOOST_TEST(wi::verify_consistency(33u, 2, 1120u, 4, suffix, parent) == true);
}

void test_sparse() {
    wi::lsb_path<2> const read_bit;
    auto const empty = [](std::size_t) -> result<unsigned> { return 0u; };
    std::array<unsigned, 2> path{2, 97};
    wi::lsb_path<2>::key_type key{};
    BOOST_TEST(wi::verify_sparse_inclusion<2>(1120u, key, 1u, path, read_bit, empty, pair) == true);
    BOOST_TEST(wi::verify_sparse_absence<2>(159u, key, path, read_bit, empty, pair) == true);
    BOOST_TEST(wi::verify_sparse_update<2>(1120u, 159u, key, 1u, 0u, path, read_bit, pair) == true);

    // A caller can keep its own key representation and supply just the decisions.
    struct external_key {
        bool first, second;
    };

    auto const decision = [](external_key const& query, std::size_t depth) {
        return depth ? query.second : query.first;
    };
    BOOST_TEST(wi::verify_sparse_inclusion<2>(1120u, external_key{false, false}, 1u, path, decision,
                                              empty, pair) == true);
    key[0] = 1;
    BOOST_TEST(wi::verify_sparse_inclusion<2>(1120u, key, 1u, path, read_bit, empty, pair) ==
               false);
    std::array<unsigned, 1> values{};
    std::array<std::uint8_t, 1> bits{};
    path[1] = 0;
    BOOST_TEST((wi::compress_sparse_proof<2, unsigned>(path, values, bits, empty) == 1u));
    BOOST_TEST(bits[0] == 2 && values[0] == 2);
    std::array<unsigned, 2> expanded{};
    BOOST_TEST((wi::expand_sparse_proof<2, unsigned>(values, bits, expanded, empty)));
    BOOST_TEST(expanded == path);
    BOOST_TEST(wi::sparse_storage_size<2>(4) == 7u);
}
}  // namespace

namespace {
void run_tests() {
    reader_coordinates();
    test_accessors();
    test_sparse();
}
}  // namespace

int main() {
    return webcpp::test::checked_main(run_tests);
}
