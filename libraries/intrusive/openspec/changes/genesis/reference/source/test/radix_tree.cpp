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
#include <cstdint>
#include <iterator>
#include <limits>
#include <map>
#include <random>
#include <ranges>
#include <string_view>
#include <utility>
#include <vector>
#include <webcpp/intrusive/algorithm/prefix.hpp>
#include <webcpp/intrusive/algorithm/sparse.hpp>
#include <webcpp/intrusive/radix_tree.hpp>
#include <webcpp/intrusive/tree.hpp>

#include "support/iterator_laws.hpp"

namespace {
namespace wi = webcpp::intrusive;
namespace wt = wi::trees;
using namespace std::literals;

struct record {
    unsigned id;

    explicit record(unsigned next_id) : id(next_id) {}

    record() = delete;
};

using slots = wi::radix_slot<record, 2, std::uint16_t>;
using rows = wi::radix_aos<record, 2, std::uint16_t>;
using columns = wi::radix_soa<record, 2, std::uint16_t>;
using tree = wi::basic_radix_tree<record, 2, wi::storage<rows>>;
static_assert(
    std::same_as<
        tree,
        wi::basic_tree<record, wi::storage<rows>, wi::node_layout<wi::compressed_layout>,
                       wi::materialization<wi::compressed_paths>, wi::topology<wi::binary_trie>>>);
template <class Store>
concept resolves = requires { typename wi::basic_radix_tree<record, 2, wi::storage<Store>>; };
static_assert(!resolves<wi::radix_aos<record, 3>> && !resolves<int>);
static_assert(wt::traversable<tree> && wt::materialized<tree>);
static_assert(wt::key_erasable<tree> && wt::key_insertable<tree> && !wt::keyed<tree>);
static_assert(wt::prefix_enumerable<tree> && wt::prefix_searchable<tree>);
static_assert(std::same_as<wi::tree_traits<tree>::count_type, std::size_t>);
static_assert(!std::ranges::borrowed_range<tree> &&
              std::bidirectional_iterator<tree::const_iterator>);
static_assert(!std::random_access_iterator<tree::const_iterator>);
static_assert(std::same_as<std::ranges::range_reference_t<tree const>, record const&>);
using immutable_index = wi::radix_index<record const, 2>;
static_assert(std::same_as<immutable_index::stored_type, record const>);
static_assert(
    std::same_as<immutable_index::value_type, std::ranges::range_value_t<immutable_index>>);
static_assert(std::same_as<immutable_index::iterator::value_type, record>);
static_assert(std::same_as<immutable_index::ancestor_iterator::value_type, record>);
static_assert(std::same_as<immutable_index::iterator::pointer, record const*>);
static_assert(std::derived_from<tree::const_iterator,
                                boost::iterator_facade<tree::const_iterator, record const,
                                                       std::bidirectional_iterator_tag>>);
static_assert(std::derived_from<tree::ancestor_iterator,
                                boost::iterator_facade<tree::ancestor_iterator, record const,
                                                       std::forward_iterator_tag>>);
static_assert(std::same_as<immutable_index::ancestor_iterator::pointer, record const*>);
static_assert(
    std::same_as<tree::const_iterator::iterator_category, std::bidirectional_iterator_tag>);
static_assert(std::same_as<tree::ancestor_iterator::iterator_category, std::forward_iterator_tag>);
static_assert(std::same_as<immutable_index::reference, record const&>);
static_assert(std::same_as<tree::size_type, std::ranges::range_size_t<tree>>);
static_assert(std::same_as<tree::difference_type, std::ranges::range_difference_t<tree>>);
using labels = decltype(std::declval<tree const&>().nodes());
using leaves = decltype(std::declval<tree const&>().leaves());
static_assert(std::same_as<std::ranges::range_reference_t<labels>, tree::key_type const&>);
static_assert(std::same_as<std::ranges::range_reference_t<leaves>, tree::const_reference>);
static_assert(!std::ranges::output_range<leaves, record>);

template <class Index>
concept slot_type = requires {
    typename wi::radix_slot<record, 2, Index>;
    typename wi::radix_aos<record, 2, Index>;
    typename wi::radix_soa<record, 2, Index>;
    wi::radix_capacity<Index>(1);
};
static_assert(slot_type<std::uint16_t> && slot_type<std::uint32_t> && slot_type<std::uint64_t>);
static_assert(!slot_type<bool> && !slot_type<int> && !slot_type<bool const>);
static_assert(!slot_type<unsigned const> && !slot_type<unsigned volatile>);

void compare() {
    std::array<std::byte, 2> input_bytes{std::byte{'a'}, std::byte{}};
    BOOST_TEST(*wi::starts_with(std::span(input_bytes), "a"sv));
    BOOST_TEST_EQ(*wi::compare_keys(input_bytes, "a\0"sv), 0);
    BOOST_TEST_EQ(*wi::common_prefix_length("abc"sv, "abd"sv), 21u);
    BOOST_TEST_EQ(*wi::common_prefix_length("abc"sv, "abd"sv, wi::low_bit_first{}), 16u);
    BOOST_TEST_EQ(*wi::common_prefix_length(""sv, "a"sv), 0u);
    BOOST_TEST_EQ(*wi::compare_keys("a"sv, "ab"sv), -1);
    BOOST_TEST_EQ(*wi::compare_keys("z"sv, "ab"sv), 1);
    wi::radix_key<2> left_key{.data = {0xe0, 0}, .bits = 3};
    wi::radix_key<2> const right_key{.data = {0xff, 255}, .bits = 3};
    BOOST_TEST_EQ(*wi::compare_keys(left_key, right_key), 0);
    left_key.bits = 17;
    BOOST_TEST(!wi::starts_with(left_key, right_key));
    BOOST_TEST(!wi::make_radix_key<1>(input_bytes));
    BOOST_TEST(!wi::radix_capacity<std::uint16_t>(32769));
    BOOST_TEST_EQ(*wi::radix_capacity<std::uint16_t>(32768), 65535u);
    BOOST_TEST(!wi::radix_capacity<>(std::numeric_limits<std::size_t>::max()));
    BOOST_TEST_EQ(*wi::radix_capacity<>(0), 0u);
}

void bounds() {
    std::array<slots, 2> node_slots{};
    rows const table{node_slots};
    BOOST_TEST(table.valid() && table.size() == node_slots.size());
    tree index_tree{table};
    BOOST_TEST(index_tree.status().has_value() && index_tree.capacity() == table.size());
    record first_value{1};
    record second_value{2};
    wi::radix_key<2> const first_key{.data = {0, 0}, .bits = 16};
    wi::radix_key<2> const other_key{.data = {0, 1}, .bits = 16};
    BOOST_TEST(index_tree.insert(first_key, first_value));
    BOOST_TEST_EQ(*index_tree.insertion_size(other_key), 2u);
    BOOST_TEST(!index_tree.insert(other_key, second_value));
    BOOST_TEST_EQ(index_tree.node_count(), 1u);
    BOOST_TEST(index_tree.find(first_key) == &first_value);
    BOOST_TEST(!index_tree.insertion_size(first_key));
    std::array<wi::radix_key<2>, 2> key_slots{};
    std::array<std::array<std::uint16_t, 2>, 2> link_slots{};
    std::array<record*, 1> value_slots{&first_value};
    columns const incomplete{.prefixes = key_slots, .links = link_slots, .records = value_slots};
    BOOST_TEST(!incomplete.valid() && incomplete.size() == key_slots.size());
    wi::basic_radix_tree<record, 2, wi::storage<columns>> invalid_tree{incomplete};
    BOOST_TEST_EQ(invalid_tree.capacity(), 0u);
    BOOST_TEST(!invalid_tree.status());
    BOOST_TEST(!invalid_tree.insert(first_key, second_value));
    BOOST_TEST(value_slots.front() == &first_value);
}

void dictionary() {
    using word = std::string_view;
    std::array words{"car"sv, "carro"sv, "carroceria"sv, "carta"sv, "casa"sv, "casamento"sv};
    std::array<wi::radix_slot<word, 16>, 11> node_slots{};
    wi::basic_radix_tree<word, 16> index_tree{std::span(node_slots)};
    for (auto& input_word : words) {
        BOOST_TEST(index_tree.insert(*wi::make_radix_key<16>(input_word), input_word));
    }
    auto const query_key = *wi::make_radix_key<16>("carrocerias"sv);
    BOOST_TEST(wi::find(index_tree, *wi::make_radix_key<16>("carro"sv)) == &words[1]);
    BOOST_TEST(wi::longest_prefix(index_tree, query_key) == &words[2]);
    BOOST_TEST(
        std::ranges::equal(wi::common_prefixes(index_tree, query_key), std::span(words).first(3)));
    auto const first_key = *wi::make_radix_key<16>("car"sv);
    BOOST_TEST(
        std::ranges::equal(wi::prefix_range(index_tree, first_key), std::span(words).first(4)));
    std::size_t visit_count = 0;
    (void)wi::for_each_with_prefix(index_tree, *wi::make_radix_key<16>("carroc"sv),
                                   [&](word match_word) {
                                       BOOST_TEST(match_word == words[2]);
                                       ++visit_count;
                                   });
    BOOST_TEST_EQ(visit_count, 1u);
    BOOST_TEST(std::ranges::equal(index_tree | std::views::reverse, words | std::views::reverse));
    auto copy_it = index_tree.cbegin();
    auto const old_it = copy_it++;
    BOOST_TEST(old_it == index_tree.begin() && *copy_it == words[1]);
    BOOST_TEST(std::ranges::equal(index_tree.terminals(), words));
    BOOST_TEST_EQ(std::ranges::distance(index_tree.nodes()),
                  static_cast<std::ptrdiff_t>(index_tree.node_count()));
    BOOST_TEST_EQ(std::ranges::distance(index_tree.leaves()),
                  static_cast<std::ptrdiff_t>(index_tree.leaf_count()));
    BOOST_TEST(index_tree.erase(first_key));
    BOOST_TEST(index_tree.find(query_key) == nullptr);
    index_tree.clear();
    BOOST_TEST(index_tree.cbegin() == index_tree.cend());
}

template <bool Low>
std::vector<unsigned> split_bits(wi::radix_key<2> const& path_key) {
    std::vector<unsigned> path_bits;
    path_bits.reserve(path_key.bits);
    for (std::size_t bit_id = 0; bit_id < path_key.bits; ++bit_id) {
        path_bits.push_back(
            (static_cast<unsigned>(path_key.data[0]) >> (Low ? bit_id : 7 - bit_id)) & 1u);
    }
    return path_bits;
}

template <bool Low, class Index>
void edits() {
    std::array<record, 2> values{record{1}, record{2}};
    using arena = wi::radix_soa<record, 2, Index>;
    using path = std::conditional_t<Low, wi::lsb_path<16>, wi::high_bit_first>;
    using column_tree = wi::basic_radix_tree<record, 2, wi::storage<arena>, wi::sparse_bits<path>>;
    using row_tree = wi::basic_radix_tree<record, 2, wi::sparse_bits<path>>;
    constexpr std::size_t capacity = 511;
    std::array<wi::radix_key<2>, capacity> key_slots{};
    std::array<std::array<Index, 2>, capacity> link_slots{};
    std::array<record*, capacity> value_slots{};
    std::array<wi::radix_slot<record, 2>, capacity> row_slots{};
    column_tree index_tree{arena{key_slots, link_slots, value_slots}};
    row_tree reference_tree{std::span(row_slots)};
    std::map<std::vector<unsigned>, record const*> oracle;
    std::seed_seq edit_seed{0x413u};
    std::mt19937 random_bits(edit_seed);
    for (unsigned step_id = 0; step_id < 2500; ++step_id) {
        wi::radix_key<2> const path_key{
            .data = {static_cast<std::uint8_t>(random_bits()), 0},
            .bits = random_bits() % 8,
        };
        auto path_bits = split_bits<Low>(path_key);
        auto& next_value = values[step_id % 2];
        if (random_bits() & 1u) {
            bool const success = oracle.emplace(path_bits, &next_value).second;
            BOOST_TEST_EQ(index_tree.insert(path_key, next_value).has_value(), success);
            BOOST_TEST_EQ(reference_tree.insert(path_key, next_value).has_value(), success);
        } else {
            bool const success = oracle.erase(path_bits) != 0;
            BOOST_TEST_EQ(index_tree.erase(path_key), success);
            BOOST_TEST_EQ(reference_tree.erase(path_key), success);
        }
        BOOST_TEST_EQ(index_tree.size(), oracle.size());
        BOOST_TEST_EQ(index_tree.node_count(), reference_tree.node_count());
        auto const* expected_value = oracle.contains(path_bits) ? oracle.at(path_bits) : nullptr;
        BOOST_TEST(index_tree.find(path_key) == expected_value &&
                   reference_tree.find(path_key) == expected_value);
        while (!path_bits.empty() && !oracle.contains(path_bits)) {
            path_bits.pop_back();
        }
        BOOST_TEST(index_tree.longest_prefix(path_key) ==
                   (oracle.contains(path_bits) ? oracle.at(path_bits) : nullptr));
        if (step_id % 31 == 0) {
            BOOST_TEST(std::ranges::equal(index_tree, oracle | std::views::values,
                                          [](auto const& found_value, auto expected_ptr) {
                                              return &found_value == expected_ptr;
                                          }));
            BOOST_TEST(std::ranges::equal(index_tree | std::views::reverse,
                                          oracle | std::views::values | std::views::reverse,
                                          [](auto const& found_value, auto expected_ptr) {
                                              return &found_value == expected_ptr;
                                          }));
            BOOST_TEST_EQ(std::ranges::distance(index_tree.leaves()),
                          static_cast<std::ptrdiff_t>(index_tree.leaf_count()));
        }
    }
}

struct projected {
    wi::radix_key<2> key_data;
    int id;
};

struct projection {
    auto const& operator()(projected const& input_record) const { return input_record.key_data; }
};
template <class Index>
concept permits_temporary =
    requires { std::declval<Index>().terminals(); } ||
    requires { std::declval<Index>().nodes(); } || requires { std::declval<Index>().leaves(); } ||
    requires { std::declval<Index>().common_prefixes({}); } ||
    requires { std::declval<Index>().prefix_range({}); };
static_assert(!permits_temporary<tree> && !permits_temporary<immutable_index>);

struct mutable_reader {
    constexpr bool operator()(auto const& input_key, std::size_t depth_id) noexcept {
        return wi::high_bit_first{}(input_key, depth_id);
    }
};

struct throwing_reader {
    constexpr throwing_reader() noexcept(false);

    constexpr bool operator()(auto const& input_key, std::size_t depth_id) const noexcept {
        return wi::high_bit_first{}(input_key, depth_id);
    }
};

// Default outside the class to retain the potentially throwing specification on GCC.
constexpr throwing_reader::throwing_reader() noexcept(false) = default;

constexpr std::array<std::uint8_t, 2> probe_label{0x80, 0};
static_assert(mutable_reader{}(probe_label, 0));
static_assert(throwing_reader{}(probe_label, 0));
static_assert(!noexcept(throwing_reader{}));

template <class Bits>
concept usable_order =
    requires { typename wi::basic_radix_tree<record, 2, wi::sparse_bits<Bits>>; };
static_assert(!usable_order<mutable_reader>);
static_assert(!usable_order<throwing_reader>);
template <class Index>
concept temporary_cursor = requires { std::declval<Index>().begin(); } || requires {
    std::declval<Index>().end();
} || requires { std::declval<Index>().cbegin(); } || requires { std::declval<Index>().cend(); };
static_assert(!temporary_cursor<tree> && !temporary_cursor<immutable_index>);

using projected_index =
    wi::basic_radix_tree<projected, 2, boost::intrusive::key_of_value<projection>>;
static_assert(std::same_as<
              tree, wi::basic_radix_tree<record, 2, wi::sparse_bits<wi::low_bit_first>,
                                         wi::sparse_bits<wi::high_bit_first>, wi::storage<rows>>>);
static_assert(wi::tree_traits<tree>::supports_lookup && wi::tree_traits<tree>::supports_insert &&
              wi::tree_traits<tree>::supports_erase);
static_assert(std::same_as<wi::tree_traits<tree>::layout_operations,
                           wt::layout_traits<wi::compressed_layout>>);

void boundary_indices() {
    std::array<wi::radix_slot<projected, 2>, 3> slot_table{};
    projected_index index_tree{std::span(slot_table)};
    projected first_value{.key_data = {.data = {0x80, 0}, .bits = 1}, .id = 1};
    projected second_value{.key_data = {.data = {0x40, 0}, .bits = 2}, .id = 2};
    BOOST_TEST(index_tree.insert(first_value));
    BOOST_TEST(index_tree.insert(second_value));
    BOOST_TEST(index_tree.find(first_value.key_data) == &first_value);
    BOOST_TEST(index_tree.longest_prefix(second_value.key_data) == &second_value);
    BOOST_TEST_EQ(*index_tree.insertion_size({}), 0u);
    BOOST_TEST(index_tree.prefix_range({{}, 17}).empty());
    BOOST_TEST(index_tree.common_prefixes({{}, 17}).empty());
    BOOST_TEST(!index_tree.insertion_size({{}, 17}));
    BOOST_TEST_EQ(index_tree.cbegin()->id, 2);
    auto reverse_it = index_tree.cend();
    --reverse_it;
    auto const final_it = reverse_it--;
    BOOST_TEST_EQ(final_it->id, 1);
    BOOST_TEST_EQ(reverse_it->id, 2);
    BOOST_TEST(index_tree.erase(first_value.key_data));
    BOOST_TEST(index_tree.erase(second_value.key_data));
    BOOST_TEST(index_tree.empty());
    using arena = wi::radix_aos<projected, 2, std::uint16_t>;
    using bounded = wi::basic_radix_tree<projected, 2, wi::storage<arena>>;
    using slot = wi::radix_slot<projected, 2, std::uint16_t>;
    std::vector<slot> large_table(65536);
    large_table.back().record = &first_value;
    {
        bounded invalid_tree{std::span(large_table)};
        BOOST_TEST(!invalid_tree.status());
        BOOST_TEST(!invalid_tree.insert({}, first_value));
    }
    BOOST_TEST(large_table.back().record == &first_value);
    {
        bounded full_tree{std::span(large_table).first(65535)};
        BOOST_TEST(full_tree.status());
        BOOST_TEST_EQ(full_tree.capacity(), 65535u);
        for (unsigned key_id = 0; key_id < 32768; ++key_id) {
            wi::radix_key<2> const path_key{
                .data =
                    {
                        static_cast<std::uint8_t>(key_id >> 8u),
                        static_cast<std::uint8_t>(key_id),
                    },
                .bits = 16,
            };
            if (!BOOST_TEST(full_tree.insert(path_key, first_value))) {
                return;
            }
        }
        BOOST_TEST_EQ(full_tree.node_count(), 65535u);
        BOOST_TEST(full_tree.find({{0x7f, 0xff}, 16}) == &first_value);
        BOOST_TEST(!full_tree.insert({{0xff, 0xff}, 16}, second_value));
    }
    BOOST_TEST(large_table.back().record == &first_value);
}

// C06-C08. A nonterminal split lies between the root and its first descendant.
void check_ranges(tree const& index, tree::key_type const& query) {
    webcpp::test::check_iterator_laws(index);
    webcpp::test::check_iterator_laws(index.terminals());
    webcpp::test::check_iterator_laws(index.nodes());
    webcpp::test::check_iterator_laws(index.leaves());
    webcpp::test::check_iterator_laws(index.common_prefixes(query));
    webcpp::test::check_iterator_laws(index.prefix_range({}));
}

void iterator_positions() {
    std::array<slots, 4> storage{};
    tree index{std::span(storage)};
    record shared(1);
    record other(2);
    wi::radix_key<2> const left{.data = {0x00}, .bits = 2};
    wi::radix_key<2> const right{.data = {0x40}, .bits = 2};
    check_ranges(index, left);
    if (!BOOST_TEST(index.insert({}, shared)) || !BOOST_TEST(index.insert(left, shared)) ||
        !BOOST_TEST(index.insert(right, other))) {
        return;
    }
    check_ranges(index, left);
    auto const positions = index.nodes();
    BOOST_TEST_EQ(positions.begin()->bits, 0u);
    auto it = index.end();
    BOOST_TEST(&*--it == &other);
    --it;
    BOOST_TEST(&*it == &shared && it != index.begin());
    BOOST_TEST(--it == index.begin());

    auto const matches = index.common_prefixes(left);
    auto current = matches.begin();
    if (!BOOST_TEST(current != matches.end())) {
        return;
    }
    auto const root = current++;
    if (!BOOST_TEST(current != matches.end())) {
        return;
    }
    BOOST_TEST(root != current && &*root == &*current);
    BOOST_TEST(root.operator->() == &shared && current.operator->() == &shared);
    BOOST_TEST(root == matches.begin());
    BOOST_TEST(++current == matches.end());

    // One split has no value and two terminals borrow the same object.
    BOOST_TEST_EQ(std::ranges::distance(index.nodes()), 4);
    BOOST_TEST_EQ(std::ranges::distance(index.terminals()), 3);
    BOOST_TEST_EQ(std::ranges::distance(index.leaves()), 2);
    BOOST_TEST(index.erase(left));
    check_ranges(index, right);
    BOOST_TEST_EQ(std::ranges::distance(index.nodes()), 2);
    BOOST_TEST_EQ(std::ranges::distance(index.begin(), index.end()), 2);
    BOOST_TEST_EQ(std::ranges::distance(index.leaves()), 1);
    BOOST_TEST(index.size() == 2 && index.node_count() == 2 && index.leaf_count() == 1);
    BOOST_TEST(index.find({}) == &shared && index.find(right) == &other);
}

struct counted_order {
    inline static std::size_t call_count = 0;

    bool operator()(std::array<std::uint8_t, 1> const& input_key,
                    std::size_t bit_id) const noexcept {
        ++call_count;
        return wi::high_bit_first{}(input_key, bit_id);
    }
};

void ancestor_cost() {
    std::array<wi::radix_slot<int, 1>, 257> slot_table{};
    std::array<int, 128> records{};
    wi::basic_radix_tree<int, 1, wi::sparse_bits<counted_order>> index_tree{std::span(slot_table)};
    int default_record = -1;
    BOOST_TEST(index_tree.insert({}, default_record));
    for (std::size_t byte_id = 0; byte_id < records.size(); ++byte_id) {
        records[byte_id] = static_cast<int>(byte_id);
        BOOST_TEST(index_tree.insert({{static_cast<std::uint8_t>(byte_id)}, 8}, records[byte_id]));
    }
    counted_order::call_count = 0;
    auto const ancestor_range = index_tree.common_prefixes({.data = {55}, .bits = 8});
    static_assert(std::ranges::forward_range<decltype(ancestor_range)>);
    auto const first_it = ancestor_range.begin();
    auto next_it = first_it;
    if (!BOOST_TEST(next_it != ancestor_range.end())) {
        return;
    }
    ++next_it;
    if (!BOOST_TEST(next_it != ancestor_range.end())) {
        return;
    }
    BOOST_TEST_EQ(*first_it, -1);
    BOOST_TEST_EQ(*next_it, 55);
    BOOST_TEST(++next_it == ancestor_range.end());
    BOOST_TEST_LE(counted_order::call_count, 24u);
    BOOST_TEST_EQ(std::ranges::distance(index_tree.common_prefixes({{55}, 7})), 1);
}

namespace external {
struct dictionary_view {
    using key_type = int;

    [[nodiscard]] std::array<int, 1> prefix_range(int delta) const { return {base_value + delta}; }

    int base_value{1};
};

[[nodiscard]] std::array<int, 1> prefix_range(dictionary_view const& values, int const& delta) {
    return {values.base_value + delta + 1};
}

struct network_key {
    std::array<unsigned char, 1> data{1};
    std::size_t bits{8};
};

[[nodiscard]] boost::system::result<std::size_t> common_prefix_length(
    network_key const& left_input, network_key const& right_input, wi::high_bit_first byte_order) {
    return byte_order(left_input.data, 0) != byte_order(right_input.data, 0) ? 1u : 0u;
}
}  // namespace external

void disambiguate() {
    external::network_key const addr_key;
    BOOST_TEST_EQ(*external::common_prefix_length(addr_key, addr_key, wi::high_bit_first{}), 0u);
    BOOST_TEST(*wi::starts_with(addr_key, addr_key));
    BOOST_TEST_EQ(*wi::compare_keys(addr_key, addr_key), 0);
    external::dictionary_view const client_view;
    BOOST_TEST_EQ(external::prefix_range(client_view, 0).front(), 2);
    int visited_value = 0;
    (void)wi::for_each_with_prefix(client_view, 0,
                                   [&](int record_id) { visited_value = record_id; });
    BOOST_TEST_EQ(visited_value, wi::prefix_range(client_view, 0).front());
}

int run_suite() {
    disambiguate();
    iterator_positions();
    ancestor_cost();
    boundary_indices();
    compare();
    bounds();
    dictionary();
    edits<true, std::uint16_t>();
    edits<false, std::uint32_t>();
    edits<false, std::uint64_t>();
    return boost::report_errors();
}

}  // namespace

int main() {
#ifdef WEBCPP_HAS_EXCEPTIONS
    try {
        return run_suite();
    } catch (...) {
        BOOST_ERROR("unexpected exception in the checked prefix suite");
        return boost::report_errors();
    }
#else
    return run_suite();
#endif
}
