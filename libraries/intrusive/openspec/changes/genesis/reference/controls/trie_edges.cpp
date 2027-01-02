// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <array>
#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <ranges>
#include <span>
#include <string_view>
#include <vector>
#include <webcpp/intrusive/algorithm/prefix.hpp>
#include <webcpp/intrusive/bucket_tree.hpp>
#include <webcpp/intrusive/compressed_sparse_tree.hpp>
#include <webcpp/intrusive/radix_tree.hpp>
#include <webcpp/intrusive/succinct.hpp>

namespace {
namespace wi = webcpp::intrusive;
using boost::system::result;
using wi::error;
using namespace std::literals;

void labels() {
    constexpr auto maximum = std::numeric_limits<std::size_t>::max();
    unsigned reads = 0;
    auto large = std::views::iota(std::size_t{}, maximum / 8 + 1) |
                 std::views::transform([&reads](std::size_t) {
                     ++reads;
                     return std::uint8_t{};
                 });
    BOOST_TEST(wi::compare_keys("a"sv, large).error() == error::overflow);
    BOOST_TEST(reads == 0);
    wi::radix_key<1> invalid{};
    invalid.bits = 9;
    BOOST_TEST(wi::common_prefix_length("a"sv, invalid).error() == error::invalid_parameters);
    BOOST_TEST(wi::compare_keys("abc"sv, "a"sv) == 1);
    BOOST_TEST(wi::compare_keys("a"sv, "b"sv, wi::low_bit_first{}) == 1);
    std::array<wi::radix_slot<int, 8>, 1> nodes{};
    int record = 42;
    wi::basic_radix_tree<int, 8> tree{std::span(nodes)};
    auto first = wi::make_radix_key<8>("casa"sv);
    auto second = wi::make_radix_key<8>("car"sv);
    if (!BOOST_TEST(first && second))
        return;
    if (!BOOST_TEST(tree.insert(*first, record).has_value()))
        return;
    BOOST_TEST(std::ranges::empty(tree.common_prefixes(*second)));
    BOOST_TEST(std::ranges::empty(tree.prefix_range(*second)));
}

void groups() {
    int record = 7;
    using slot = wi::bucket_entry<int>;
    using index = std::uint16_t;
    using tree = wi::basic_burst_trie<int, 1, wi::storage<wi::bucket_arena<int, index>>>;
    std::array<wi::bucket_node<index>, 1> nodes{};
    std::array<slot, 1> entries{}, scratch{};
    tree valid({nodes, entries, {}, scratch});
    BOOST_TEST(valid.find("x") == nullptr);
    BOOST_TEST(!valid.erase("x"));
    if (!BOOST_TEST(valid.insert("", record).has_value()))
        return;
    BOOST_TEST(std::ranges::distance(valid.common_prefixes("")) == 1);
    constexpr auto count = std::size_t{1} + std::numeric_limits<index>::max();
    std::vector<wi::bucket_node<index>> overflow(count);
    std::vector<slot> positions(count);
    std::vector<index> children(count);
    tree rejected({overflow, positions, children, scratch});
    BOOST_TEST(rejected.capacity() == 0);
}

void planning() {
    using link = std::uint16_t;
    // Eight keys can share 1, 2, 4, 4 prefixes before the final decision.
    BOOST_TEST((wi::compressed_storage_size<4, link>(8) == 19));
    BOOST_TEST((wi::compressed_storage_size<32, link>(65536).error() == error::overflow));
    BOOST_TEST((wi::compressed_storage_size<32, link>(65535).error() == error::overflow));
    BOOST_TEST((wi::compressed_storage_size<32, link>(6000).error() == error::overflow));
    BOOST_TEST((wi::compressed_checkpoint_size<3, wi::checkpoint_interval<2>>(9).error() ==
                error::invalid_parameters));
}

struct empty {
    bool const* fail;

    result<unsigned> operator()(std::size_t) const {
        if (*fail)
            return error::stale;
        return 0u;
    }
};

struct combine {
    result<unsigned> operator()(std::size_t, unsigned left, unsigned right) const {
        return left + right;
    }
};

void rollback() {
    using store = wi::compressed_sparse_aos<unsigned, 8, std::uint16_t>;
    using tree =
        wi::basic_compressed_sparse_tree<unsigned, wi::storage<store>, wi::sparse_depth<8>,
                                         wi::sparse_empty<empty>, wi::sparse_parent<combine>>;
    std::array<tree::frame_type, 9> path{};
    std::array<store::slot_type, 3> slots{};
    std::array<store::slot_type, 2> other{};
    std::array<wi::compressed_checkpoint<unsigned>, 2> cache{};
    store first{slots, cache};
    store second{other, {}};
    bool fail = false;
    empty callback{&fail};
    slots[1].top.emplace(7u);
    {
        tree dirty{first, callback, {}};
        BOOST_TEST(dirty.apply_batch({}, second, path).error() == error::invalid_state);
    }
    BOOST_TEST(slots[1].top == 7u);
    slots[1].top.reset();
    cache[1].value.emplace(7u);
    {
        tree dirty{first, callback, {}};
        BOOST_TEST(dirty.root().error() == error::invalid_state);
    }
    BOOST_TEST(cache[1].value == 7u);
    cache[1].value.reset();
    tree valid{first, callback, {}};
    tree::key_type key{};
    if (!BOOST_TEST(valid.insert_or_assign(key, 6u, path).has_value()))
        return;
    auto count = valid.size();
    BOOST_TEST(valid.apply_batch({}, second, path).error() == error::invalid_parameters);
    fail = true;
    using reducer = wi::trees::reduction_traits<wi::lifted_layout>;
    BOOST_TEST(reducer::lift<8>(6u, key, 8, 0, wi::lsb_path<8>{}, callback, combine{}).error() ==
               error::stale);
    BOOST_TEST(valid.insert_or_assign(key, 9u, path).error() == error::stale);
    fail = false;
    BOOST_TEST(valid.size() == count);
    BOOST_TEST(valid.root() == 6u);
}

void tables() {
    using view = wi::basic_succinct_trie_view<int>;
    std::array<int, 1> record{8};
    std::array<std::uint64_t, 1> topology{1}, terminals{2};
    std::array<std::uint8_t, 1> labels{'a'};
    std::array<std::uint8_t, 2> tail{'b', 'c'};
    std::array<std::size_t, 1> ids{0}, scratch{};
    std::array<std::size_t, 2> offsets{0, 2}, ranks{};
    wi::succinct_tables columns{topology, labels, terminals, ids, {}, {}, offsets, tail};
    {
        auto dictionary = view::bind(record, columns, scratch);
        if (!BOOST_TEST(dictionary.has_value()))
            return;
        BOOST_TEST(dictionary->find("abc") == record.data());
        BOOST_TEST(dictionary->find("adc") == nullptr);
        BOOST_TEST(std::ranges::empty(dictionary->prefix_range("ad")));
    }
    auto reject = [&] {
        BOOST_TEST(view::bind(record, columns, scratch).error() == error::invalid_state);
    };
    topology[0] = 9;
    reject();
    topology[0] = 1;
    columns.terminal_rank = ranks;
    reject();
    columns.terminal_rank = {};
    topology[0] = 3;
    reject();
    topology[0] = 1;
    columns.tail_offsets = {};
    columns.tails = {};
    terminals[0] = 3;
    reject();
}
}  // namespace

int main() {
    labels();
    groups();
    planning();
    rollback();
    tables();
    return boost::report_errors();
}
