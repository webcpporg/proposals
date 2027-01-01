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

namespace {
namespace wi = webcpp::intrusive;
using boost::system::result;

struct record {
    unsigned code;
    bool available;
};

// Logical leaf row 1, 2, 3, 4 with the ordered operation 31 * left + right.
constexpr std::array<record, 7> external{
    {{1, true}, {33, true}, {2, true}, {1120, false}, {3, true}, {97, true}, {4, true}}};

result<unsigned> pair(std::size_t, unsigned left, unsigned right) {
    return left * 31 + right;
}

void test_accessors() {
    auto values = external | std::views::transform(&record::code);
    auto by_position = [&](std::size_t position) -> result<unsigned> {
        if (position >= external.size() || !external[position].available)
            return wi::error::missing_node;
        return values[position];
    };
    auto by_level = [&](std::size_t level, std::size_t index) {
        return by_position(((2 * index + 1) << level) - 1);
    };
    static_assert(wi::level_reader<decltype(by_level), unsigned>);
    static_assert(!wi::level_reader<decltype(by_position), unsigned>);
    std::array<unsigned, 2> path{};
    BOOST_TEST(wi::make_inclusion_proof(0, 4, by_level, std::span(path)) == 2u);
    BOOST_TEST(wi::verify_inclusion(1120u, 1u, 0, 4, path, pair) == true);
    BOOST_TEST(wi::verify_inclusion(1120u, 5u, 0, 4, path, pair) == false);

    wi::range_request request{0, 0, 4, 1};
    std::array<unsigned, 4> response{};
    BOOST_TEST(wi::make_range_proof(request, 2, by_level, std::span(response)) == 4u);
    std::array<std::size_t, 3> levels{};
    std::size_t calls = 0;
    auto combine = [&](std::size_t level, unsigned left, unsigned right) -> result<unsigned> {
        if (calls == levels.size())
            return wi::error::overflow;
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
    wi::proof_context context{wi::perfect_tree(4), 7, 1};
    BOOST_TEST_EQ(wi::multiproof_capacity(context.shape), out.size());
    auto proof = wi::make_multiproof(context, targets, by_position, std::span(out));
    if (!BOOST_TEST(proof.has_value()))
        return;
    BOOST_TEST(wi::validate_multiproof(context, *proof));
    BOOST_TEST(wi::verify_multiproof(1120u, context, *proof, pair) == true);
    ++context.generation;
    BOOST_TEST(wi::validate_multiproof(context, *proof).error() == wi::error::stale);
    BOOST_TEST(!wi::verify_multiproof(1120u, context, *proof, pair));

    auto subtree = [&](std::size_t offset, std::size_t length) {
        return by_position(2 * offset + length - 1);
    };
    auto parent = [](unsigned left, unsigned right) { return pair(0, left, right); };
    std::array<unsigned, 1> suffix{};
    BOOST_TEST(wi::make_consistency_proof(2, 4, subtree, std::span(suffix)) == 1u);
    BOOST_TEST(wi::verify_consistency(33u, 2, 1120u, 4, suffix, parent) == true);
}

void test_sparse() {
    wi::lsb_path<2> read_bit;
    auto empty = [](std::size_t) -> result<unsigned> { return 0u; };
    std::array<unsigned, 2> path{2, 97};
    wi::lsb_path<2>::key_type key{};
    BOOST_TEST(wi::verify_sparse_inclusion<2>(1120u, key, 1u, path, read_bit, empty, pair) == true);
    BOOST_TEST(wi::verify_sparse_absence<2>(159u, key, path, read_bit, empty, pair) == true);
    BOOST_TEST(wi::verify_sparse_update<2>(1120u, 159u, key, 1u, 0u, path, read_bit, pair) == true);

    // A caller can keep its own key representation and supply just the decisions.
    struct external_key {
        bool first, second;
    };

    auto decision = [](external_key const& query, std::size_t depth) {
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

int main() {
    test_accessors();
    test_sparse();
    return boost::report_errors();
}
