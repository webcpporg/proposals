// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/basic_tree.hpp>
#include <webcpp/intrusive/succinct.hpp>
#include <webcpp/intrusive/trees/concepts/key.hpp>

#include <algorithm>
#include <array>
#include <boost/core/lightweight_test.hpp>
#include <boost/stl_interfaces/iterator_interface.hpp>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <ranges>
#include <span>
#include <string_view>
#include <utility>

#include "support/iterator_laws.hpp"

namespace {
namespace wi = webcpp::intrusive;
namespace wt = wi::trees;
using key = std::string_view;
using keys = std::span<key const>;
using trie = wi::basic_succinct_trie_view<key>;
using selected =
    wi::basic_tree<key, wi::topology<wi::byte_trie>, wi::materialization<wi::compact_nodes>>;
using complete =
    wi::basic_tree<key, wi::node_layout<wi::louds_layout>, wi::growth<wi::immutable_growth>,
                   wi::materialization<wi::compact_nodes>, wi::storage<wi::succinct_storage>,
                   wi::topology<wi::byte_trie>>;
template <class Option>
concept valid_option = requires {
    typename wi::basic_tree<key, wi::topology<wi::byte_trie>,
                            wi::materialization<wi::compact_nodes>, Option>;
};
static_assert(std::same_as<selected, trie> && std::same_as<complete, trie>);
static_assert(!valid_option<wi::growth<wi::append_only>> &&
              !valid_option<wi::storage<wi::level_storage>>);
static_assert(!valid_option<wi::node_layout<wi::linked_layout>>);
static_assert(wt::key_readable<trie> && wt::key_findable<trie> && wt::prefix_searchable<trie>);
static_assert(wt::prefix_enumerable<trie> && wt::longest_prefix_searchable<trie>);
static_assert(!wt::key_insertable<trie> && !wt::key_erasable<trie> && !wt::keyed<trie>);
static_assert(wt::traversable<trie> && !wt::updatable<trie> && !wt::appendable<trie>);
static_assert(std::ranges::forward_range<trie const> &&
              !std::ranges::bidirectional_range<trie const>);
static_assert(std::same_as<std::ranges::range_reference_t<trie const>, key const&>);
using immutable_trie = wi::basic_succinct_trie_view<key const>;
static_assert(std::same_as<immutable_trie::stored_type, key const>);
static_assert(std::same_as<immutable_trie::value_type, std::ranges::range_value_t<immutable_trie>>);
static_assert(std::same_as<immutable_trie::const_iterator::value_type, key>);
static_assert(
    std::derived_from<trie::const_iterator, boost::stl_interfaces::v1::iterator_interface<
                                                trie::const_iterator, std::forward_iterator_tag,
                                                key, key const&, key const*>>);
static_assert(std::same_as<trie::reference, std::ranges::range_reference_t<trie::range_type>>);
static_assert(std::same_as<trie::const_reference, key const&>);
static_assert(std::same_as<trie::difference_type, std::ranges::range_difference_t<trie>>);
static_assert(!std::ranges::output_range<trie::range_type, key>);
static_assert(std::same_as<wi::tree_traits<trie>::layout_type, wi::louds_layout>);
static_assert(!std::ranges::borrowed_range<trie>);
template <class View>
concept dangling =
    requires { std::declval<View>().prefix_range(""); } ||
    requires { std::declval<View>().common_prefixes(""); } ||
    requires { std::declval<View>().begin(); } || requires { std::declval<View>().end(); } ||
    requires { std::declval<View>().cbegin(); } || requires { std::declval<View>().cend(); };
static_assert(!dangling<trie> && !dangling<trie const>);

// C09-C11, C15. Arithmetic at the reserved length needs no fake array.
constexpr auto size_limit = std::numeric_limits<std::size_t>::max();
static_assert(wi::detail::louds_bits(0) == 1);
static_assert(wi::detail::louds_bits((size_limit / 2) - 1) == size_limit - 2);
static_assert(wi::detail::louds_bits(size_limit / 2) == wi::bit_vector_view::npos);
static_assert(wi::detail::louds_bits(size_limit) == wi::bit_vector_view::npos);
static_assert(wi::detail::succinct_work_words(size_limit / 4) == size_limit - 3);
static_assert(wi::detail::succinct_work_words((size_limit / 4) + 1) == wi::bit_vector_view::npos);

// SUC-006. An exact image has no pointer back to an intermediate object.
constexpr std::array<key, 4> methods{"PUT", "POST", "GET", ""};
constexpr auto method_image = wi::make_static_trie<methods>();
constexpr auto copied_image = method_image;
constexpr auto method_view = copied_image.view();
constexpr auto small_image = wi::make_static_trie<methods, true>();
constexpr auto small_view = small_image.view();
constexpr std::array<key, 0> none{};
constexpr auto empty_image = wi::make_static_trie<none>();
static_assert(empty_image.view().empty() && empty_image.view().node_count() == 1);
static_assert(method_view.node_count() == 10 && method_view.size() == 4 &&
              method_view.leaf_count() == 3);
static_assert(std::ranges::distance(method_view.begin(), method_view.end()) == 4);
static_assert(std::ranges::distance(method_view.prefix_range("P")) == 2);
static_assert([] {
    auto const matches = method_view.prefix_range("P");
    auto cursor = matches.begin();
    auto const first = cursor++;
    return first.operator->() == method_view.find("POST") && *cursor == *method_view.find("PUT") &&
           *first == 1;
}());
static_assert(std::ranges::distance(method_view.common_prefixes("POSTER")) == 2);
static_assert(method_view.tables().labels.size() == 9 && method_view.tables().topology.size() == 1);
static_assert(*method_view.find("PUT") == 0 && *method_view.longest_prefix("POSTER") == 1);
static_assert(*small_view.find("GET") == 2 && small_view.node_count() < method_view.node_count());
static_assert(method_view.find("PO") == nullptr && small_view.find("PO") == nullptr);
static_assert(method_view.find("PUT") != method_image.view().find("PUT"));
static_assert(*method_view.longest_prefix("x") == 3);
template <class Image>
concept dangling_image = requires { std::declval<Image>().view(); };
static_assert(!dangling_image<decltype(method_image)>);

struct arena {
    std::array<std::uint64_t, 32> topology{};
    std::array<std::uint8_t, 1000> labels{};
    std::array<std::uint64_t, 16> terminals{};
    std::array<std::size_t, 64> ids{};
    std::array<std::size_t, 32> topology_rank{};
    std::array<std::size_t, 16> terminal_rank{};
    std::array<std::size_t, 65> tail_offsets{};
    std::array<std::uint8_t, 1000> tails{};
    std::array<std::size_t, 256> scratch{};

    wi::succinct_storage storage(bool compact = false, bool indexed = true) {
        wi::succinct_storage store{
            .topology = topology,
            .labels = labels,
            .terminals = terminals,
            .ids = ids,
        };
        if (indexed) {
            store.topology_rank = topology_rank;
            store.terminal_rank = terminal_rank;
        }
        if (compact) {
            store.tail_offsets = tail_offsets;
            store.tails = tails;
        }
        return store;
    }
};

// SUC-002, SUC-003, SUC-007, SUC-008. An independent sorted scan defines
// all four searches, including queries ending inside a tail.
void compare_queries(trie const& view, keys sorted, key query) {
    std::array<key, 64> prefixes{};
    std::array<key, 64> completions{};
    std::size_t common = 0;
    std::size_t predicted = 0;
    bool match = false;
    for (auto const word : sorted) {
        match = match || query == word;
        if (query.starts_with(word)) {
            prefixes[common++] = word;
        }
        if (word.starts_with(query)) {
            completions[predicted++] = word;
        }
    }
    auto const* expected = view.longest_prefix(query);
    auto const* found = view.find(query);
    BOOST_TEST((expected == nullptr && !common) ||
               (expected != nullptr && common && *expected == prefixes[common - 1]));
    BOOST_TEST((found == nullptr && !match) || (found != nullptr && match && *found == query));
    auto const range = view.prefix_range(query);
    BOOST_TEST(std::ranges::equal(range, std::span{completions}.first(predicted)));
    BOOST_TEST(std::ranges::equal(view.common_prefixes(query), std::span{prefixes}.first(common)));
    if (predicted != 0u) {
        auto const first = range.begin();
        auto other = first;
        BOOST_TEST(*other++ == completions[0]);
        BOOST_TEST(*first == completions[0]);
        BOOST_TEST(first != other);
    }
}

void compare_paths(keys input, trie const& view, keys sorted) {
    std::array<char, 32> text{};
    for (std::size_t i = 0; i < input.size(); ++i) {
        auto const k = input[i];
        BOOST_TEST(view.find(k) == &input[i]);
        text.fill('!');
        if (!k.empty()) {
            BOOST_TEST(!view.reverse_lookup(i, std::span{text}.first(k.size() - 1)));
            BOOST_TEST(text[0] == '!');
        }
        auto reverse = view.reverse_lookup(i, text);
        BOOST_TEST(reverse && *reverse == k);
        BOOST_TEST(text[k.size()] == '!');
        for (std::size_t j = 0; j <= k.size(); ++j) {
            compare_queries(view, sorted, k.substr(0, j));
        }
    }
    BOOST_TEST(!view.reverse_lookup(input.size(), text));
    for (key const query : {"carrocerias", "car", "carro", "c", "zz", "casamentoa", "carX", ""}) {
        compare_queries(view, sorted, query);
    }
}

template <class Record>
void check_ranges(wi::basic_succinct_trie_view<Record> const& view, key query) {
    webcpp::test::check_iterator_laws(view);
    webcpp::test::check_iterator_laws(view.prefix_range(query.substr(0, 1)));
    webcpp::test::check_iterator_laws(view.common_prefixes(query));
    BOOST_TEST(static_cast<bool>(view) == !view.empty());
    BOOST_TEST(view.cbegin() == view.begin() && view.cend() == view.end());
    if (!view.empty()) {
        BOOST_TEST(view.cbegin().operator->() == &view.front());
    }
}

void compare(keys input, bool compact, bool indexed) {
    arena data;
    auto q = wi::succinct_requirements(input, data.scratch, compact);
    if (!BOOST_TEST(q.has_value())) {
        return;
    }
    BOOST_TEST_EQ(q->records, input.size());
    BOOST_TEST_EQ(q->tail_offsets, compact ? input.size() + 1 : 0u);
    auto store = data.storage(compact, indexed);
    store.topology = store.topology.first(q->topology_words);
    store.labels = store.labels.first(q->labels);
    store.terminals = store.terminals.first(q->terminal_words);
    store.ids = store.ids.first(q->records);
    store.tail_offsets = store.tail_offsets.first(q->tail_offsets);
    store.tails = store.tails.first(q->tails);
    auto built = trie::build(input, input, store, std::span{data.scratch}.first(4 * input.size()));
    if (!BOOST_TEST(built.has_value())) {
        return;
    }
    auto bound = trie::bind(input, built->tables(), std::span{data.scratch}.first(input.size()));
    if (!BOOST_TEST(bound.has_value())) {
        return;
    }
    BOOST_TEST_EQ(bound->empty(), input.empty());
    BOOST_TEST_EQ(bound->node_count(), q->labels + 1);
    BOOST_TEST_EQ(bound->size(), input.size());
    BOOST_TEST_EQ(bound->capacity(), input.size());
    check_ranges(*bound, "carroceria");
    std::array<key, 64> list{};
    auto const sorted = std::span{list}.first(input.size());
    std::ranges::copy(input, sorted.begin());
    std::ranges::sort(sorted);
    // The next key in lexical order extends this key iff the terminal has a child.
    // In the empty dictionary the root is itself a physical leaf.
    std::size_t leaves = sorted.empty() ? 1u : 0u;
    for (std::size_t i = 0; i < sorted.size(); ++i) {
        if (i + 1 == sorted.size() || !sorted[i + 1].starts_with(sorted[i])) {
            ++leaves;
        }
    }
    BOOST_TEST_EQ(bound->leaf_count(), leaves);
    BOOST_TEST(std::ranges::equal(*bound, sorted));
    BOOST_TEST(std::ranges::equal(std::ranges::subrange{bound->cbegin(), bound->cend()}, sorted));
    BOOST_TEST_EQ(std::ranges::distance(bound->begin(), bound->end()),
                  static_cast<std::ptrdiff_t>(input.size()));
    compare_paths(input, *bound, sorted);
}

void build() {
    check_ranges(empty_image.view(), "POSTER");
    auto const relocated = method_image;
    auto const local_view = relocated.view();
    BOOST_TEST(local_view.find("GET") != method_view.find("GET"));
    BOOST_TEST(std::ranges::equal(local_view, method_view));
    check_ranges(local_view, "POSTER");
    check_ranges(small_image.view(), "POSTER");
    // SUC-001. Permutations must retain original record ordinals.
    std::array<key, 11> words{
        "carta", "casa",         "carro",       "carroceria", "car",  "casamento",
        "",      key{"a\0b", 3}, key{"a\0", 2}, "\xff",       "\x80",
    };
    std::array<std::array<char, 8>, 60> bytes{};
    std::array<key, 60> random_keys{};
    std::uint32_t seed = 0x412u;
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        bytes[i][0] = static_cast<char>(i % 4);
        bytes[i][1] = static_cast<char>(i);
        for (std::size_t j = 2; j < bytes[i].size(); ++j) {
            seed = (1664525u * seed) + 1013904223u;
            bytes[i][j] = static_cast<char>(seed >> 24u);
        }
        random_keys[i] = key{bytes[i].data(), bytes[i].size()};
    }
    for (bool const compact : {false, true}) {
        for (bool const indexed : {false, true}) {
            compare({}, compact, indexed);
            compare(keys{words}.first(1), compact, indexed);
            compare(words, compact, indexed);
            std::ranges::sort(words);
            compare(words, compact, indexed);
            compare(random_keys, compact, indexed);
        }
    }
}

// SUC-004. Imported objects must establish a proper tree and permutation.
void malformed() {
    constexpr std::array<key, 3> words{"", "abc", "def"};
    arena data;
    auto view = trie::build(words, words, data.storage(true), data.scratch);
    if (!BOOST_TEST(view.has_value())) {
        return;
    }
    // C14. Yield the root once, then either match the full tail or exhaust the path.
    BOOST_TEST(std::ranges::equal(view->common_prefixes("abcd"), keys{words}.first(2)));
    BOOST_TEST(std::ranges::equal(view->common_prefixes("ab"), keys{words}.first(1)));
    auto tables = view->tables();
    auto const reject = [&] { BOOST_TEST(!trie::bind(words, tables, data.scratch)); };
    BOOST_TEST(!trie::bind(words, tables, std::span{data.scratch}.first(2)));
    // C13. The third node cannot be reached with one edge. A third edge has no label.
    data.topology[0] = 1;
    reject();
    data.topology[0] = 7;
    reject();
    data.topology[0] = 6;
    reject();  // Two one bits but the root is already closed.
    data.topology[0] = 3;
    data.terminals[0] = 3;
    reject();
    data.terminals[0] = 6;
    reject();  // Both leaves are terminal, but one record ID would be unused.
    data.terminals[0] = 7;
    data.labels[0] = 'd';
    reject();
    data.labels[0] = 'a';
    data.topology_rank[0] = 1;
    reject();
    data.topology_rank[0] = 0;
    data.terminal_rank[0] = 1;
    reject();
    data.terminal_rank[0] = 0;
    data.ids[0] = 2;
    reject();
    data.ids[0] = 3;
    reject();
    data.ids[0] = 0;
    data.tail_offsets[1] = 1;
    reject();
    data.tail_offsets[1] = 0;
    data.tail_offsets[2] = 5;
    reject();
    data.tail_offsets[2] = 2;
    data.tail_offsets[3] = 1;
    reject();
    data.tail_offsets[3] = 4;
    BOOST_TEST(trie::bind(words, tables, data.scratch));
    tables.terminals = {};
    reject();
}

// SUC-005. No output publication on any short table or duplicate.
void capacities() {
    arena data;
    auto store = data.storage(true);
    data.topology.fill(71);
    constexpr std::array<key, 2> words{"a", "bc"};
    constexpr std::array<key, 2> repeats{"a", "a"};
    BOOST_TEST(!wi::succinct_workspace_size(std::numeric_limits<std::size_t>::max()));
    auto const last = wi::succinct_workspace_size(size_limit / 4);
    auto const excess = wi::succinct_workspace_size((size_limit / 4) + 1);
    BOOST_TEST(last && *last == size_limit - 3);
    BOOST_TEST(!excess && excess.error() == wi::error::overflow);
    auto length = wi::succinct_workspace_size(2);
    BOOST_TEST(length && *length == 8);
    BOOST_TEST(!wi::succinct_requirements(repeats, data.scratch));
    BOOST_TEST(!trie::build(repeats, words, store, data.scratch));
    BOOST_TEST(!trie::build(words, none, store, data.scratch));
    BOOST_TEST(!trie::build(words, words, store, std::span{data.scratch}.first(7)));
    store.tails = {};
    BOOST_TEST(!trie::build(words, words, store, data.scratch));
    store = data.storage();
    store.topology = {};
    BOOST_TEST(!trie::build(words, words, store, data.scratch));
    store = data.storage();
    store.labels = store.labels.first(1);
    BOOST_TEST(!trie::build(words, words, store, data.scratch));
    store = data.storage();
    store.ids = store.ids.first(1);
    BOOST_TEST(!trie::build(words, words, store, data.scratch));
    store = data.storage();
    store.terminals = {};
    BOOST_TEST(!trie::build(words, words, store, data.scratch));
    BOOST_TEST_EQ(data.topology.front(), 71u);

    struct record {
        int id;

        explicit record(int n) : id(n) {}

        record(record const&) = delete;
    };

    std::array<record, 2> records{record(3), record(4)};
    auto borrowed =
        wi::basic_succinct_trie_view<record>::build(words, records, data.storage(), data.scratch);
    BOOST_TEST(borrowed && borrowed->find("bc") == &records[1]);
}

void run_tests() {
    build();
    malformed();
    capacities();
}
}  // namespace

namespace {
// Counting a unique suffix must fit a modest constant evaluation budget.
// An internal terminal and its only descendant both need record ordinals.
constexpr bool unique_suffix() {
    constexpr std::array<char, 4096> bytes{};
    std::string_view const key(bytes.data(), bytes.size());
    std::array const words{key, std::string_view{}};
    std::array<std::size_t, 8> scratch{};
    auto const plan = wi::detail::succinct_builder(words, scratch, false).prepare();
    return !plan.failure.has_value() && plan.leaves == 1 && plan.sizes.labels == bytes.size() &&
           plan.sizes.records == 2 && plan.sizes.tails == 0;
}

static_assert(unique_suffix());

constexpr auto count_limit = std::numeric_limits<std::size_t>::max();
static_assert(wi::detail::louds_bits(count_limit / 2) == count_limit);
static_assert(wi::detail::louds_bits((count_limit / 2) - 1) == count_limit - 2);
static_assert(wi::detail::planning_error((count_limit / 4) + 1, count_limit) ==
              wi::error::overflow);
static_assert(wi::detail::binding_error(count_limit / 2, 1, 0) == wi::error::overflow);

void numeric_extents(std::size_t limit) {
    using wi::detail::binding_error;
    using wi::detail::planning_error;
    auto const last_key = limit / 4;
    auto const last_edge = (limit / 2) - 1;
    BOOST_TEST(!planning_error(last_key, 4 * last_key));
    BOOST_TEST(planning_error(last_key, (4 * last_key) - 1) == wi::error::insufficient_capacity);
    BOOST_TEST(planning_error(last_key + 1, 0) == wi::error::overflow);
    BOOST_TEST(planning_error(limit, limit) == wi::error::overflow);
    BOOST_TEST(!binding_error(last_edge, 2, 2));
    BOOST_TEST(binding_error(last_edge, 2, 1) == wi::error::insufficient_capacity);
    BOOST_TEST(binding_error(last_edge + 1, 2, 1) == wi::error::overflow);
    BOOST_TEST(binding_error(limit, 0, 0) == wi::error::overflow);
}

}  // namespace

int main() {
    numeric_extents(std::numeric_limits<std::size_t>::max());
    BOOST_TEST(unique_suffix());
#ifdef WEBCPP_HAS_EXCEPTIONS
    try {
        run_tests();
    } catch (...) {
        BOOST_ERROR("unexpected exception while checking dictionary tables");
    }
#else
    run_tests();
#endif
    return boost::report_errors();
}
