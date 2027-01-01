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
namespace wi = webcpp::intrusive;

int main() {
    using slot = wi::radix_slot<int, 2>;
    using key = wi::radix_key<2>;
    std::array<slot, 4> index_slots;
    wi::radix_index<int, 2> tree_index(index_slots);
    int first_record = 3, second_record = 2, third_record = 1;
    key first_key{{0, 0x82}, 16}, second_key{{0, 0x83}, 16}, prefix_key{{0, 0x80}, 9},
        long_key{{0, 0x85}, 16};
    BOOST_TEST(tree_index.insert(first_key, first_record));
    BOOST_TEST(tree_index.insert(second_key, second_record));
    BOOST_TEST_EQ(tree_index.node_count(), 3u);
    BOOST_TEST(tree_index.insert(prefix_key, third_record));
    BOOST_TEST(tree_index.longest_prefix(long_key) == &third_record);
    BOOST_TEST(!tree_index.find(long_key));
    BOOST_TEST(!tree_index.insert(long_key, third_record));
    BOOST_TEST(tree_index.find(second_key) == &second_record);
    BOOST_TEST(tree_index.erase(first_key));
    BOOST_TEST(!tree_index.erase(first_key));
    BOOST_TEST_EQ(tree_index.node_count(), 2u);
    BOOST_TEST(tree_index.insert(long_key, first_record));
    BOOST_TEST(!tree_index.insert(key{{}, 17}, first_record));
    BOOST_TEST(!tree_index.insert(prefix_key, first_record));
    BOOST_TEST(tree_index.erase(prefix_key));
    BOOST_TEST_EQ(tree_index.node_count(), 3u);
    tree_index.clear();
    BOOST_TEST(tree_index.empty());
    BOOST_TEST(tree_index.insert(key{{}, 0}, third_record));
    BOOST_TEST(tree_index.longest_prefix(first_key) == &third_record);
    std::array<slot, 512> big_table;
    std::array<int, 256> all_values{};
    std::map<int, int*> oracle_map;
    wi::radix_index<int, 2> random_tree(big_table);
    std::mt19937 key_rng(0x412u);
    for (int iteration_id = 0; iteration_id < 10000; ++iteration_id) {
        auto key_id = static_cast<std::uint8_t>(key_rng());
        key temp_key{{0, key_id}, 16};
        if (key_rng() % 2) {
            auto inserted_key = random_tree.insert(temp_key, all_values[key_id]);
            BOOST_TEST(inserted_key.has_value() ==
                       oracle_map.emplace(key_id, &all_values[key_id]).second);
        } else
            BOOST_TEST(random_tree.erase(temp_key) == (oracle_map.erase(key_id) != 0));
        BOOST_TEST_EQ(random_tree.size(), oracle_map.size());
        BOOST_TEST(random_tree.find(temp_key) ==
                   (oracle_map.count(key_id) ? &all_values[key_id] : nullptr));
    }
    for (auto const& key_value : oracle_map)
        BOOST_TEST(random_tree.find(key{{0, static_cast<std::uint8_t>(key_value.first)}, 16}) ==
                   key_value.second);
    return boost::report_errors();
}
