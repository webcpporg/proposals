// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <array>
#include <boost/core/lightweight_test.hpp>
#include <webcpp/intrusive/cache.hpp>
namespace wi = webcpp::intrusive;

namespace {
void stamp_replacement() {
    std::array<wi::cache_entry<unsigned>, 1> table{};
    wi::hash_cache<unsigned> cache(table);
    constexpr wi::cache_stamp old_key{};
    auto new_key = old_key;
    ++new_key.generation;
    BOOST_TEST(old_key != new_key);
    BOOST_TEST(cache.capacity() == 1 && cache.empty());
    BOOST_TEST(cache.state(0, old_key) == wi::cache_state::absent);
    BOOST_TEST(!cache.erase(0) && !cache.invalidate(0));
    BOOST_TEST(cache.insert(0, old_key, 1u));
    BOOST_TEST(cache.size() == 1 && cache.state(0, old_key) == wi::cache_state::valid);
    BOOST_TEST(cache.invalidate(0));
    BOOST_TEST(cache.state(0, old_key) == wi::cache_state::dirty);
    BOOST_TEST(cache.state(0, new_key) == wi::cache_state::stale);
    BOOST_TEST(cache.insert(0, new_key, 2u).error() == wi::error::conflict);
    BOOST_TEST(cache.insert_or_assign(0, new_key, 0u));
    BOOST_TEST(cache.size() == 1 && !cache.find(0, old_key));
    BOOST_TEST(cache.find(0, new_key) && *cache.find(0, new_key) == 0u);
    BOOST_TEST(cache.erase(0) && cache.empty());
    BOOST_TEST(cache.state(0, new_key) == wi::cache_state::absent);
}

void zero_capacity() {
    constexpr wi::cache_stamp old_key{};
    wi::hash_cache<unsigned> empty({});
    BOOST_TEST(empty.capacity() == 0 && empty.empty());
    BOOST_TEST(empty.insert_or_assign(0, old_key, 1u).error() == wi::error::insufficient_capacity);
    BOOST_TEST(!empty.erase(0) && !empty.invalidate(0));
    BOOST_TEST(!empty.find(0, old_key));
    empty.clear();
    BOOST_TEST(empty.empty());
}
}  // namespace

int main() {
    stamp_replacement();
    zero_capacity();
    std::array<wi::cache_entry<unsigned>, 3> cache_table;
    constexpr wi::cache_stamp cache_key{
        .tree = 1,
        .version = 2,
        .topology = 3,
        .extent = 4,
        .generation = 5,
        .context = 6,
    };
    wi::hash_cache<unsigned> cache_view(cache_table);
    BOOST_TEST(cache_view.empty());
    BOOST_TEST(cache_view.insert(1, cache_key, 0));
    BOOST_TEST(!cache_view.insert(1, cache_key, 3));
    BOOST_TEST(cache_view.find(1, cache_key) && *cache_view.find(1, cache_key) == 0);
    for (auto const field_ptr : {
             &wi::cache_stamp::tree,
             &wi::cache_stamp::version,
             &wi::cache_stamp::topology,
             &wi::cache_stamp::extent,
             &wi::cache_stamp::generation,
             &wi::cache_stamp::context,
         }) {
        auto other_key = cache_key;
        ++(other_key.*field_ptr);
        BOOST_TEST(!cache_view.find(1, other_key));
        BOOST_TEST(cache_view.state(1, other_key) == wi::cache_state::stale);
    }
    BOOST_TEST(cache_view.invalidate(1));
    BOOST_TEST(cache_view.state(1, cache_key) == wi::cache_state::dirty);
    BOOST_TEST(!cache_view.find(1, cache_key));
    BOOST_TEST(cache_view.insert_or_assign(1, cache_key, 7));
    auto const* replacement = cache_view.find(1, cache_key);
    BOOST_TEST(replacement != nullptr && *replacement == 7u);
    BOOST_TEST(!cache_view.insert(3, cache_key, 1));
    BOOST_TEST(cache_view.erase(1));
    BOOST_TEST(cache_view.empty());
    BOOST_TEST(cache_view.insert(0, cache_key, 2));
    cache_view.clear();
    BOOST_TEST(cache_view.empty());
    return boost::report_errors();
}
