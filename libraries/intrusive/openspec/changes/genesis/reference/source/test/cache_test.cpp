// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <array>
#include <boost/core/lightweight_test.hpp>
#include <webcpp/intrusive/cache.hpp>
namespace wi = webcpp::intrusive;

int main() {
    std::array<wi::cache_entry<unsigned>, 3> cache_table;
    wi::cache_stamp cache_key{1, 2, 3, 4, 5, 6};
    wi::hash_cache<unsigned> cache_view(cache_table);
    BOOST_TEST(cache_view.empty());
    BOOST_TEST(cache_view.insert(1, cache_key, 0));
    BOOST_TEST(!cache_view.insert(1, cache_key, 3));
    BOOST_TEST(cache_view.find(1, cache_key) && *cache_view.find(1, cache_key) == 0);
    for (auto field_ptr :
         {&wi::cache_stamp::tree, &wi::cache_stamp::version, &wi::cache_stamp::topology,
          &wi::cache_stamp::extent, &wi::cache_stamp::generation, &wi::cache_stamp::context}) {
        auto other_key = cache_key;
        ++(other_key.*field_ptr);
        BOOST_TEST(!cache_view.find(1, other_key));
        BOOST_TEST(cache_view.state(1, other_key) == wi::cache_state::stale);
    }
    BOOST_TEST(cache_view.invalidate(1));
    BOOST_TEST(cache_view.state(1, cache_key) == wi::cache_state::dirty);
    BOOST_TEST(!cache_view.find(1, cache_key));
    BOOST_TEST(cache_view.insert_or_assign(1, cache_key, 7));
    BOOST_TEST_EQ(*cache_view.find(1, cache_key), 7u);
    BOOST_TEST(!cache_view.insert(3, cache_key, 1));
    BOOST_TEST(cache_view.erase(1));
    BOOST_TEST(cache_view.empty());
    BOOST_TEST(cache_view.insert(0, cache_key, 2));
    cache_view.clear();
    BOOST_TEST(cache_view.empty());
    return boost::report_errors();
}
