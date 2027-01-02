// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <array>
#include <boost/core/lightweight_test.hpp>
#include <cstdint>
#include <map>
#include <random>
#include <webcpp/intrusive/radix.hpp>

#include "support/iterator_laws.hpp"

namespace wi = webcpp::intrusive;

namespace {
using slot = wi::radix_slot<int, 2>;
using key = wi::radix_key<2>;

constexpr key full_key(std::uint8_t value) {
    return key{.data = {0, value}, .bits = 16};
}

void prefix_matches() {
    std::array<slot, 4> index_slots;
    wi::radix_index<int, 2> tree_index(index_slots);
    int first_record = 3;
    int second_record = 2;
    int third_record = 1;
    constexpr auto first_key = full_key(0x82);
    constexpr auto second_key = full_key(0x83);
    constexpr key prefix_key{.data = {0, 0x80}, .bits = 9};
    constexpr auto long_key = full_key(0x85);
    auto const check_ranges = [&] {
        webcpp::test::check_iterator_laws(tree_index);
        webcpp::test::check_iterator_laws(tree_index.terminals());
        webcpp::test::check_iterator_laws(tree_index.nodes());
        webcpp::test::check_iterator_laws(tree_index.leaves());
        webcpp::test::check_iterator_laws(tree_index.prefix_range(prefix_key));
        webcpp::test::check_iterator_laws(tree_index.common_prefixes(first_key));
        BOOST_TEST(tree_index.cbegin() == tree_index.begin() &&
                   tree_index.cend() == tree_index.end());
    };
    BOOST_TEST(tree_index.status().has_value());
    BOOST_TEST_EQ(tree_index.capacity(), index_slots.size());
    BOOST_TEST(tree_index.insertion_size(first_key) == 1u);
    check_ranges();
    BOOST_TEST(tree_index.insert(first_key, first_record));
    BOOST_TEST(tree_index.insert(second_key, second_record));
    BOOST_TEST_EQ(tree_index.node_count(), 3u);
    BOOST_TEST(tree_index.insert(prefix_key, third_record));
    check_ranges();
    BOOST_TEST_EQ(tree_index.leaf_count(), 2u);
    BOOST_TEST_EQ(tree_index.size(), 3u);
    BOOST_TEST(tree_index.cbegin().operator->() == &third_record);
    BOOST_TEST(tree_index.longest_prefix(long_key) == &third_record);
    BOOST_TEST(!tree_index.find(long_key));
    BOOST_TEST(!tree_index.insert(long_key, third_record));
    BOOST_TEST(tree_index.find(second_key) == &second_record);
    BOOST_TEST(tree_index.erase(first_key));
    BOOST_TEST(!tree_index.erase(first_key));
    BOOST_TEST_EQ(tree_index.node_count(), 2u);
    check_ranges();
    BOOST_TEST(tree_index.insert(long_key, first_record));
    BOOST_TEST(!tree_index.insert(key{.bits = 17}, first_record));
    BOOST_TEST(!tree_index.insert(prefix_key, first_record));
    BOOST_TEST(tree_index.erase(prefix_key));
    BOOST_TEST_EQ(tree_index.node_count(), 3u);
    tree_index.clear();
    BOOST_TEST(tree_index.empty());
    BOOST_TEST(tree_index.insert(key{}, third_record));
    BOOST_TEST(tree_index.longest_prefix(first_key) == &third_record);
}

// Repeat each edit stream exactly. The original corpus uses the single-integer
// overload of the MT19937 constructor, which differs from the seed_seq overload.
void differential_edits(std::mt19937::result_type seed) {
    std::array<slot, 512> big_table;
    std::array<int, 256> all_values{};
    std::map<int, int*> oracle_map;
    wi::radix_index<int, 2> random_tree(big_table);
    std::mt19937 key_rng(seed);
    for (int iteration_id = 0; iteration_id < 10000; ++iteration_id) {
        auto const key_id = static_cast<std::uint8_t>(key_rng());
        auto const temp_key = full_key(key_id);
        if ((key_rng() % 2) != 0) {
            auto const inserted_key = random_tree.insert(temp_key, all_values[key_id]);
            BOOST_TEST(inserted_key.has_value() ==
                       oracle_map.emplace(key_id, &all_values[key_id]).second);
        } else {
            BOOST_TEST(random_tree.erase(temp_key) == (oracle_map.erase(key_id) != 0));
        }
        BOOST_TEST_EQ(random_tree.size(), oracle_map.size());
        BOOST_TEST(random_tree.find(temp_key) ==
                   (oracle_map.contains(key_id) ? &all_values[key_id] : nullptr));
    }
    for (auto const& [key_id, record_ptr] : oracle_map) {
        BOOST_TEST(random_tree.find(full_key(static_cast<std::uint8_t>(key_id))) == record_ptr);
    }
}
}  // namespace

int main() {
    prefix_matches();
    differential_edits(0x412u);
    differential_edits(0x413u);
    return boost::report_errors();
}
