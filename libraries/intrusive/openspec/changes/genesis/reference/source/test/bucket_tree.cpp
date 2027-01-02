// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <algorithm>
#include <array>
#include <boost/core/lightweight_test.hpp>
#include <boost/iterator/iterator_facade.hpp>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <limits>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include <webcpp/intrusive/algorithm/prefix.hpp>
#include <webcpp/intrusive/basic_tree.hpp>
#include <webcpp/intrusive/bucket_tree.hpp>
#include "support/checked_main.hpp"

#include "support/iterator_laws.hpp"

namespace {
namespace wi = webcpp::intrusive;
namespace wt = wi::trees;
using namespace std::literals;

struct record {
    explicit record(unsigned number) : id(number) {}

    record() = delete;
    unsigned id;
};

using linear = wi::basic_burst_trie<record, 2>;
using sorted =
    wi::basic_burst_trie<record, 2,
                         wi::storage<wi::bucket_arena<record, std::uint16_t, wi::ordered_bucket>>>;
using wide = wi::basic_burst_trie<record, 1, wi::storage<wi::bucket_arena<record, std::uint64_t>>>;
using hashed = wi::basic_hat_trie<record, 2>;
using direct = wi::basic_hat_trie<record, 2, wi::node_layout<wi::dense_byte_layout>>;

// C01, C03-C05. Check native extent arithmetic without constructing large spans.
using packed_sizes =
    wi::detail::bucket_sizing<2, wi::bitmap_layout, wi::bucket_arena<record, std::uint16_t>>;
using direct_sizes =
    wi::detail::bucket_sizing<2, wi::dense_byte_layout, wi::bucket_arena<record, std::uint64_t>>;
static_assert(packed_sizes::links(0) == 0 && packed_sizes::links(1) == 0);
static_assert(packed_sizes::links(3) == 2 && direct_sizes::links(3) == 768);
static_assert(packed_sizes::index_limit == 65535);
static_assert(direct_sizes::index_limit == std::numeric_limits<std::size_t>::max());

void sizing() {
    constexpr auto last =
        std::numeric_limits<std::size_t>::max() / sizeof(wi::bucket_entry<record>);
    using fitting = wi::basic_burst_trie<record, last>;
    using excessive = wi::basic_burst_trie<record, last + 1>;
    auto const empty = fitting::requirements(0);
    BOOST_TEST(empty && empty->links == 0 && empty->scratch == last);
    auto const oversized = excessive::requirements(0);
    BOOST_TEST(!oversized && oversized.error() == wi::error::overflow);
    auto const rows = direct::requirements(3);
    BOOST_TEST(rows && rows->links == 768 && rows->entries == 12);
}

void split_budget(unsigned count) {
    std::array<wi::bucket_node<std::uint64_t>, 3> nodes{};
    std::array<wi::bucket_entry<record>, 3> entries{};
    std::array<wi::bucket_entry<record>, 1> scratch{};
    std::array<std::uint64_t, 2> links{};
    record first(1);
    record second(2);
    wide index({
        .nodes = nodes,
        .entries = entries,
        .links = std::span(links).first(count),
        .scratch = scratch,
    });
    if (!BOOST_TEST(index.insert("a", first))) {
        return;
    }
    // C02. Exact lookup and longest-prefix lookup stop at different boundaries.
    BOOST_TEST(!index.find("aaa") && index.longest_prefix("aaa") == &first);
    BOOST_TEST(!index.longest_prefix("zzz"));
    auto const split = index.insert("b", second);
    if (count == 1) {
        BOOST_TEST(!split && split.error() == wi::error::insufficient_capacity);
        BOOST_TEST(index.size() == 1 && !index.find("b"));
    } else {
        BOOST_TEST(split && index.node_count() == 3 && index.find("b") == &second);
    }
    BOOST_TEST(index.find("a") == &first);
}

template <class... Options>
concept configured = requires { typename wi::basic_tree<record, Options...>; };
template <class Option>
concept valid_hash = requires { typename wi::basic_hat_trie<record, 2, Option>; };

static_assert(
    std::same_as<linear,
                 wi::basic_tree<record, wi::growth<wi::burst_growth<2>>,
                                wi::materialization<wi::bucketed_paths>,
                                wi::node_layout<wi::bitmap_layout>, wi::topology<wi::byte_trie>>>);
static_assert(!configured<wi::topology<wi::byte_trie>, wi::materialization<wi::bucketed_paths>,
                          wi::growth<wi::burst_growth<0>>>);
static_assert(!valid_hash<wi::topology<wi::binary_trie>>);
static_assert(!valid_hash<wi::storage<wi::bucket_arena<record>>>);
static_assert(!valid_hash<wi::storage<wi::bucket_arena<int>>>);
static_assert(!valid_hash<wi::storage<int>>);
static_assert(!valid_hash<wi::storage<wi::bucket_arena<record, std::uint8_t, wi::hash_bucket>>>);
static_assert(!valid_hash<wi::storage<wi::bucket_arena<record, int, wi::hash_bucket>>>);
template <class Tree>
concept bad_view = requires { std::declval<Tree>().prefix_range("a"); } ||
                   requires { std::declval<Tree>().common_prefixes("a"); };
static_assert(!bad_view<wide> && !bad_view<hashed>);
template <class Tree>
concept temporary_cursor = requires { std::declval<Tree>().begin(); } || requires {
    std::declval<Tree>().end();
} || requires { std::declval<Tree>().cbegin(); } || requires { std::declval<Tree>().cend(); };
static_assert(!temporary_cursor<wide> && !temporary_cursor<hashed>);
static_assert(!valid_hash<wi::node_layout<wi::heap_layout>>);
static_assert(!valid_hash<wi::growth<wi::burst_growth<3>>>);
static_assert(std::same_as<wi::tree_traits<hashed>::growth_type, wi::burst_growth<2>>);
static_assert(std::same_as<wi::tree_traits<sorted>::count_type, std::size_t>);
static_assert(wt::key_readable<linear> && wt::key_insertable<sorted> && wt::key_erasable<hashed>);
static_assert(wt::prefix_searchable<linear> && wt::prefix_enumerable<sorted> &&
              wt::longest_prefix_searchable<hashed> && !wt::keyed<linear>);
static_assert(wt::traversable<linear> && !wt::single_root<hashed>);
static_assert(std::forward_iterator<linear::const_iterator> &&
              !std::bidirectional_iterator<linear::const_iterator>);
static_assert(std::same_as<std::ranges::range_reference_t<hashed const>, record const&>);
static_assert(std::same_as<linear::reference, std::ranges::range_reference_t<linear::matches>>);
static_assert(std::same_as<hashed::reference, hashed::const_reference>);
static_assert(std::same_as<hashed::stored_type, record>);
static_assert(std::same_as<hashed::value_type, std::ranges::range_value_t<hashed const>>);
static_assert(std::same_as<hashed::const_iterator::value_type, record>);
static_assert(std::same_as<hashed::const_iterator::pointer, record const*>);
static_assert(std::derived_from<hashed::const_iterator,
                                boost::iterator_facade<hashed::const_iterator, record const,
                                                       std::forward_iterator_tag>>);
static_assert(!std::ranges::output_range<sorted::matches, record>);
static_assert(!std::ranges::borrowed_range<linear> && !std::copy_constructible<linear>);

template <class Tree>
struct buffers {
    using store = wi::tree_traits<Tree>::store_type;
    using index = store::index_type;
    std::vector<wi::bucket_node<index>> nodes;
    std::vector<wi::bucket_entry<record>> entries, scratch;
    std::vector<index> links;

    explicit buffers(std::size_t count) {
        auto sizes = Tree::requirements(count);
        if (!BOOST_TEST(sizes.has_value())) {
            return;
        }
        nodes.resize(sizes.unsafe_value().nodes);
        entries.resize(sizes.unsafe_value().entries);
        scratch.resize(sizes.unsafe_value().scratch);
        links.resize(sizes.unsafe_value().links);
    }

    store arena() { return {nodes, entries, links, scratch}; }
};

template <class Tree>
void check_ranges(Tree const& index) {
    webcpp::test::check_iterator_laws(index);
    webcpp::test::check_iterator_laws(index.common_prefixes("carrocerias"));
    webcpp::test::check_iterator_laws(index.prefix_range("car"));
    BOOST_TEST(index.cbegin() == index.begin() && index.cend() == index.end());
}

// BKT-001 and BKT-003. Terminals inside branches, physical and prefix iteration.
template <class Tree>
void check_dictionary(Tree& index, auto& values) {
    check_ranges(index);
    BOOST_TEST(index.capacity() >= index.size() && index.node_count() > index.leaf_count());
    BOOST_TEST(index.find("carro") == &values[1]);
    BOOST_TEST(!index.find("carroc"));
    BOOST_TEST(index.longest_prefix("carrocerias") == &values[2]);
    BOOST_TEST(index.longest_prefix("unknown") == &values[6]);
    auto const hits = index.common_prefixes("carrocerias");
    BOOST_TEST(hits.begin().operator->() == &values[6]);
    BOOST_TEST(
        std::ranges::equal(hits | std::views::transform(&record::id), std::array{6u, 0u, 1u, 2u}));
    auto const below = index.prefix_range("car");
    std::vector<unsigned> ids;
    std::ranges::copy(below | std::views::transform(&record::id), std::back_inserter(ids));
    std::ranges::sort(ids);
    BOOST_TEST(std::ranges::equal(ids, std::array{0u, 1u, 2u, 3u, 9u}));
    auto first = index.cbegin();
    auto const next = first++;
    BOOST_TEST(next == index.begin() && first != next && first != index.cend());
    BOOST_TEST(index.erase("car") && !index.erase("car"));
    BOOST_TEST(index.find("carro") == &values[1]);
    BOOST_TEST(index.erase("") && !index.longest_prefix("unknown"));
    BOOST_TEST_EQ(std::ranges::distance(index.cbegin(), index.cend()), 8);
    BOOST_TEST_EQ(index.size(), 8u);
    BOOST_TEST_EQ(std::ranges::distance(index.prefix_range("car")), 4);
    check_ranges(index);
    index.clear();
    BOOST_TEST(index.empty() && index.node_count() == 0 && index.leaf_count() == 0);
    BOOST_TEST(index.insert("again", values[0]).has_value());
}

template <class Tree>
void dictionary() {
    buffers<Tree> memory(32);
    Tree index(memory.arena());
    std::array keys{
        "car"sv,       "carro"sv, "carroceria"sv, "carta"sv, "casa"sv,
        "casamento"sv, ""sv,      "\0"sv,         "\xff"sv,  "car\0a"sv,
    };
    std::array values{
        record(0), record(1), record(2), record(3), record(4),
        record(5), record(6), record(7), record(8), record(9),
    };
    BOOST_TEST(index.empty() && index.begin() == index.end());
    check_ranges(index);
    for (std::size_t i = 0; i < keys.size(); ++i) {
        if (!BOOST_TEST(index.insert(keys[i], values[i]).has_value())) {
            return;
        }
        BOOST_TEST_EQ(index.size(), i + 1);
        BOOST_TEST_EQ(std::ranges::distance(index.begin(), index.end()),
                      static_cast<std::ptrdiff_t>(index.size()));
        BOOST_TEST(index.find(keys[i]) == &values[i]);
        BOOST_TEST(index.insert(keys[i], values[0]).error() == wi::error::conflict);
    }
    check_dictionary(index, values);
}

// BKT-002. Split along a long unary chain, then prune and reuse the same slots.
template <class Tree>
void shorten(buffers<Tree>& memory, unsigned fault) {
    if (fault == 0) {
        memory.nodes.pop_back();
    }
    if (fault == 1) {
        memory.entries.pop_back();
    }
    if (fault == 2) {
        memory.links.pop_back();
    }
    if (fault == 3) {
        memory.scratch.pop_back();
    }
}

template <class Tree>
void remove_pair(Tree& index, auto const& values, std::string_view left, std::string_view middle) {
    BOOST_TEST(index.find(left) == values.data() && index.find(middle) == &values[1]);
    BOOST_TEST(index.erase(middle) && index.erase(left));
    BOOST_TEST(index.empty() && index.node_count() == 0);
}

template <class Tree>
void capacity_case(unsigned fault) {
    std::string const prefix(1024, 'a');
    auto const left = prefix + "a";
    auto const middle = prefix + "b";
    auto const right = prefix + "c";
    std::array values{record(0), record(1), record(2)};
    buffers<Tree> memory(1028);
    shorten(memory, fault);
    Tree index(memory.arena());
    BOOST_TEST(index.insert(left, values[0]).has_value());
    BOOST_TEST(index.insert(middle, values[1]).has_value());
    auto const before = index.begin();
    auto const split = index.insert(right, values[2]);
    if (fault < 4) {
        BOOST_TEST(split.error() == wi::error::insufficient_capacity);
        BOOST_TEST(index.size() == 2 && index.node_count() == 1 && index.begin() == before);
        BOOST_TEST(!index.find(right));
    } else {
        if (!BOOST_TEST(split.has_value())) {
            return;
        }
        BOOST_TEST_EQ(index.node_count(), 1028u);
        BOOST_TEST_EQ(index.leaf_count(), 3u);
        BOOST_TEST(index.erase(middle));
        BOOST_TEST(index.insert(middle, values[1]).has_value());
        BOOST_TEST(index.erase(right));
    }
    remove_pair(index, values, left, middle);
}

template <class Tree>
void capacity() {
    for (unsigned fault = 0; fault < 5; ++fault) {
        capacity_case<Tree>(fault);
    }
    std::array values{record(0)};
    Tree empty(typename buffers<Tree>::store{});
    BOOST_TEST(empty.insert("", values[0]).error() == wi::error::insufficient_capacity);
    BOOST_TEST(!Tree::requirements(std::numeric_limits<std::size_t>::max()));
}

// BKT-004. Make every probe start in the final slot, crossing the wrap boundary.
void collisions() {
    using tree = wi::basic_hat_trie<record, 8>;
    buffers<tree> memory(30);
    tree index(memory.arena());
    std::vector<std::string> keys;
    for (unsigned i = 0; i < 100000 && keys.size() < 9; ++i) {
        auto const key = std::to_string(i);
        if (std::hash<std::string_view>{}(key) % 16 == 15) {
            keys.push_back(key);
        }
    }
    if (!BOOST_TEST(keys.size() == 9)) {
        return;
    }
    using search = wi::tree_traits<tree>::storage_operations;
    BOOST_TEST_EQ(search::locate(std::span(memory.entries).first(16), 0, keys[0], 0), 15u);
    record first(1);
    record second(2);
    for (unsigned i = 0; i < 8; ++i) {
        BOOST_TEST(index.insert(keys[i], first).has_value());
    }
    BOOST_TEST(index.erase(keys[2]));
    for (unsigned i = 0; i < 8; ++i) {
        BOOST_TEST(index.find(keys[i]) == (i == 2 ? nullptr : &first));
    }
    BOOST_TEST(index.insert(keys[2], second).has_value());
    BOOST_TEST(index.insert(keys[8], second).has_value());
    for (unsigned i = 0; i < 9; ++i) {
        BOOST_TEST(index.find(keys[i]) == ((i == 2 || i == 8) ? &second : &first));
    }
}

// BKT-005. Independent state per symbol exercises all four bitmap words and slot recycling.
template <class Tree>
void check_differential(Tree& index, auto const& keys, auto const& values, auto const& present) {
    BOOST_TEST_EQ(index.size(), static_cast<std::size_t>(std::ranges::count(present, true)));
    for (auto const& item : index) {
        BOOST_TEST(present[item.id]);
    }
    for (unsigned i = 0; i < 256; ++i) {
        BOOST_TEST(index.find(keys[i]) == (present[i] ? &values[i] : nullptr));
    }
}

template <class Tree>
void differential() {
    buffers<Tree> memory(258);
    Tree index(memory.arena());
    std::array<std::string, 256> keys;
    std::array<bool, 256> present{};
    std::vector<record> values;
    values.reserve(keys.size());
    for (unsigned i = 0; i < 256; ++i) {
        keys[i].assign(1, static_cast<char>(i));
        values.emplace_back(i);
    }
    std::uint32_t state = 0x412;
    for (unsigned step = 0; step < 10000; ++step) {
        state = (1664525 * state) + 1013904223;
        auto const key = (state >> 16u) & 255u;
        if (state & 1u) {
            BOOST_TEST(index.insert(keys[key], values[key]).has_value() != present[key]);
        } else {
            BOOST_TEST(index.erase(keys[key]) == present[key]);
        }
        present[key] = (state & 1u) != 0;
        BOOST_TEST(index.find(keys[key]) == (present[key] ? &values[key] : nullptr));
        if (step % 128 == 0) {
            check_differential(index, keys, values, present);
        }
    }
}

// Mix internal terminals and children in multiple packed slices, modifying earlier rows last.
template <class Tree>
void check_branches(Tree& index, auto const& keys, auto const& values, auto const& present) {
    for (unsigned i = 0; i < keys.size(); ++i) {
        BOOST_TEST(index.find(keys[i]) == (present[i] ? &values[i] : nullptr));
        record const* expected = nullptr;
        for (unsigned j = 0; j < keys.size(); ++j) {
            if (present[j] && keys[i].starts_with(keys[j]) &&
                (!expected || keys[j].size() > keys[expected->id].size())) {
                expected = &values[j];
            }
        }
        BOOST_TEST(index.longest_prefix(keys[i]) == expected);
    }
}

template <class Tree>
void branches() {
    std::array<std::string, 84> keys;
    for (unsigned i = 0; i < keys.size(); ++i) {
        unsigned value = i + 1;
        while (value) {
            keys[i].push_back(static_cast<char>(value % 4));
            value = (value - 1) / 4;
        }
    }
    buffers<Tree> memory(128);
    Tree index(memory.arena());
    std::array<bool, 84> present{};
    std::vector<record> values;
    values.reserve(keys.size());
    for (unsigned i = 0; i < keys.size(); ++i) {
        values.emplace_back(i);
    }
    std::uint32_t state = 0x412;
    for (unsigned step = 0; step < 3000; ++step) {
        state = (1664525 * state) + 1013904223;
        auto const key = (state >> 8u) % keys.size();
        if (present[key]) {
            BOOST_TEST(index.erase(keys[key]));
        } else if (!BOOST_TEST(index.insert(keys[key], values[key]).has_value())) {
            return;
        }
        present[key] = !present[key];
        if (step % 31) {
            continue;
        }
        check_branches(index, keys, values, present);
    }
}
}  // namespace

namespace {
void run_tests() {
    sizing();
    split_budget(1);
    split_budget(2);
    dictionary<linear>();
    dictionary<wide>();
    branches<wide>();
    branches<hashed>();
    branches<direct>();
    branches<sorted>();
    dictionary<sorted>();
    dictionary<hashed>();
    dictionary<direct>();
    capacity<linear>();
    capacity<hashed>();
    collisions();
    differential<linear>();
    differential<sorted>();
    differential<hashed>();
    differential<direct>();
    BOOST_TEST(!sorted::requirements(65536));
    BOOST_TEST(sorted::requirements(65535).has_value());
}
}  // namespace

int main() {
    return webcpp::test::checked_main(run_tests);
}
