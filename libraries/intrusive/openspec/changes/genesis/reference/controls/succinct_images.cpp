// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <array>
#include <bit>
#include <boost/core/lightweight_test.hpp>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <webcpp/intrusive/succinct.hpp>

namespace {
namespace wi = webcpp::intrusive;
using trie = wi::basic_succinct_trie_view<int>;

// Enumerate breadth-first parent lists independently of the LOUDS parser.
// Each non-root node chooses a parent among strictly earlier nodes.
void images() {
    constexpr std::array<std::size_t, 5> catalan{1, 1, 2, 5, 14};
    constexpr std::array<int, 5> records{0, 1, 2, 3, 4};
    constexpr std::array<std::size_t, 5> ids{0, 1, 2, 3, 4};
    constexpr std::array<std::uint8_t, 4> labels{0, 1, 2, 255};
    std::array<std::size_t, 5> scratch{};
    std::size_t attempts = 0;
    for (std::size_t nodes = 1; nodes <= 5; ++nodes) {
        std::array<int, 512> masks;
        masks.fill(-1);
        std::size_t shapes = 0;
        std::size_t possibilities = 1;
        for (std::size_t i = 1; i < nodes; ++i)
            possibilities *= i;
        for (std::size_t rank = 0; rank < possibilities; ++rank) {
            auto digits = rank;
            unsigned leaves = (1u << nodes) - 2;
            std::size_t bits = 0;
            std::size_t previous = 0;
            bool ordered = true;
            for (std::size_t child = 1; child < nodes; ++child) {
                auto const parent = digits % child;
                digits /= child;
                if (parent < previous) {
                    ordered = false;
                    break;
                }
                previous = parent;
                leaves &= ~(1u << parent);
                bits |= 1u << (parent + child - 1);
            }
            if (ordered) {
                BOOST_TEST_EQ(masks[bits], -1);
                masks[bits] = static_cast<int>(leaves);
                ++shapes;
            }
        }
        BOOST_TEST_EQ(shapes, catalan[nodes - 1]);
        for (std::uint64_t degree = 0; degree < (1u << (2 * nodes - 1)); ++degree) {
            auto const leaves = masks[degree];
            for (std::uint64_t flags = 0; flags < (1u << nodes); ++flags) {
                for (std::size_t count = 0; count <= nodes; ++count) {
                    ++attempts;
                    bool valid =
                        leaves >= 0 &&
                        (flags & static_cast<unsigned>(leaves)) == static_cast<unsigned>(leaves) &&
                        std::popcount(flags) == static_cast<int>(count);
                    wi::succinct_tables input{.topology = {&degree, 1},
                                              .labels = std::span{labels}.first(nodes - 1),
                                              .terminals = {&flags, 1},
                                              .ids = std::span{ids}.first(count)};
                    auto view = trie::bind(std::span{records}.first(count), input, scratch);
                    if (!BOOST_TEST(view.has_value() == valid))
                        return;
                    if (!valid) {
                        BOOST_TEST(view.error() == wi::error::invalid_state);
                        continue;
                    }
                    auto cursor = view->begin();
                    auto copy = cursor;
                    BOOST_TEST(copy == cursor);
                    if (!view->empty()) {
                        BOOST_TEST(cursor++ == copy);
                        BOOST_TEST(cursor != copy);
                    }
                    for (std::size_t index = 0; index < count; ++index) {
                        std::array<char, 4> bytes{};
                        auto key = view->reverse_lookup(index, bytes);
                        if (!BOOST_TEST(key.has_value()))
                            return;
                        BOOST_TEST(view->find(*key) == &records[index]);
                    }
                }
            }
        }
    }
    BOOST_TEST_EQ(attempts, 109672u);
}

void columns() {
    constexpr std::string_view long_key =
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ01234567890";
    static_assert(long_key.size() == 63);
    constexpr std::array<std::string_view, 1> keys{long_key};
    constexpr std::array<int, 1> record{8};
    std::array<std::size_t, 6> work{};
    std::array<std::size_t, 1> ids{99};
    std::array<std::uint64_t, 2> topology{99}, flags{};
    std::array<std::uint8_t, 65> labels{}, tails{};
    std::array<std::size_t, 2> offsets{}, ranks{};
    wi::succinct_storage columns{
        .topology = topology, .labels = labels, .terminals = flags, .ids = ids};
    auto const short_output = [&] {
        auto view = trie::build(keys, record, columns, work);
        BOOST_TEST(view.error() == wi::error::insufficient_capacity);
        BOOST_TEST_EQ(topology[0], 99u);
        BOOST_TEST_EQ(ids[0], 99u);
    };
    columns.topology_rank = std::span{ranks}.first(1);
    short_output();
    columns.topology_rank = {};
    columns.tail_offsets = std::span{offsets}.first(1);
    columns.tails = tails;
    short_output();
    columns.tail_offsets = {};
    columns.tails = {};
    auto plain = trie::build(keys, record, columns, work);
    if (!BOOST_TEST(plain.has_value()))
        return;
    BOOST_TEST(trie::bind(record, plain->tables(), work).has_value());
    auto bad = plain->tables();
    bad.ids = {};
    BOOST_TEST(trie::bind(record, bad, work).error() == wi::error::invalid_state);
    bad = plain->tables();
    bad.tail_offsets = std::span{offsets}.first(1);
    BOOST_TEST(trie::bind(record, bad, work).error() == wi::error::invalid_state);
    bad.tail_offsets = offsets;
    offsets[0] = 1;
    BOOST_TEST(trie::bind(record, bad, work).error() == wi::error::invalid_state);
    bad = plain->tables();
    bad.tails = tails;
    BOOST_TEST(trie::bind(record, bad, work).error() == wi::error::invalid_state);

    columns.tail_offsets = offsets;
    columns.tails = tails;
    auto packed = trie::build(keys, record, columns, work);
    if (!BOOST_TEST(packed.has_value()))
        return;
    std::array<char, 1> output{'!'};
    BOOST_TEST(packed->reverse_lookup(0, output).error() == wi::error::insufficient_capacity);
    BOOST_TEST_EQ(output[0], '!');
    BOOST_TEST(
        packed->prefix_range("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ012345678901")
            .empty());
    constexpr std::array<int, 2> pair{7, 8};
    constexpr std::array<std::size_t, 2> ordinals{0, 1};
    bad = packed->tables();
    bad.ids = ordinals;
    BOOST_TEST(trie::bind(pair, bad, work).error() == wi::error::invalid_state);

    constexpr std::array<std::string_view, 1> larger{
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ012345678901"};
    topology[0] = ids[0] = 99;
    std::array<std::uint64_t, 3> longer{};
    longer[0] = 99;
    columns.topology = longer;
    columns.tail_offsets = {};
    columns.tails = {};
    columns.terminal_rank = std::span{ranks}.first(1);
    BOOST_TEST(trie::build(larger, record, columns, work).error() ==
               wi::error::insufficient_capacity);
    BOOST_TEST_EQ(longer[0], 99u);
    BOOST_TEST_EQ(ids[0], 99u);
}
}  // namespace

int main() {
    images();
    columns();
    return boost::report_errors();
}
