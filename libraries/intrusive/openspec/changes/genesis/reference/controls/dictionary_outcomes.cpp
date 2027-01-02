// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <array>
#include <boost/core/lightweight_test.hpp>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>
#include <webcpp/intrusive/algorithm/prefix.hpp>
#include <webcpp/intrusive/bucket_tree.hpp>
#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/radix_tree.hpp>

namespace {
namespace wi = webcpp::intrusive;
using namespace std::literals;

void labels() {
    // The first differing bit gives the smaller key even at equal extents.
    BOOST_TEST(wi::compare_keys("a"sv, "b"sv) == -1);
    // Missing link storage is an invalid binding independent of the record count.
    std::array<wi::radix_key<1>, 1> prefixes{};
    std::array<int*, 1> records{};
    wi::radix_soa<int, 1, std::uint16_t> columns{prefixes, {}, records};
    BOOST_TEST(!columns.valid());

    std::array<wi::radix_slot<int, 1>, 1> slots{};
    wi::basic_radix_tree<int, 1> tree{std::span(slots)};
    int value = 17;
    wi::radix_key<1> const valid{.data = {0x41}, .bits = 8};
    // Empty storage exposes an empty descendant range before insertion.
    BOOST_TEST(tree.prefix_range(valid).empty());
    if (!BOOST_TEST(tree.insert(valid, value).has_value())) {
        return;
    }
    // Excessive label lengths never alias a real key or mutate the index.
    auto excessive = valid;
    excessive.bits = 9;
    BOOST_TEST(tree.find(excessive) == nullptr);
    BOOST_TEST(!tree.erase(excessive));
    BOOST_TEST(tree.find(valid) == &value);

    // Node cursors can move backward from a nonempty end position.
    auto nodes = tree.nodes();
    auto last = nodes.end();
    auto const previous = last--;
    BOOST_TEST(previous == nodes.end());
    BOOST_TEST(last == nodes.begin());
    BOOST_TEST(last->bits == 8);

    // Two positions in the same query compare equal until one advances.
    auto matches = tree.common_prefixes(valid);
    if (!BOOST_TEST(!matches.empty())) {
        return;
    }
    auto current = matches.begin();
    auto const saved = current;
    BOOST_TEST(current == saved);
    auto const original = current++;
    BOOST_TEST(original == saved);
    BOOST_TEST(current != saved);
    BOOST_TEST(current == matches.end());
    BOOST_TEST(&*saved == &value);
}

void capacity() {
    using tree = wi::basic_burst_trie<int, 1>;
    using oversized = wi::basic_burst_trie<int, std::numeric_limits<std::size_t>::max() / 2>;
    // Zero nodes need zero links, but even an empty tree must fit its split workspace.
    auto const zero = tree::requirements(0);
    BOOST_TEST(zero && zero->links == 0);
    BOOST_TEST(oversized::requirements(0).error() == wi::error::overflow);

    using index = typename wi::tree_traits<tree>::store_type::index_type;
    std::array<wi::bucket_node<index>, 3> nodes{};
    std::array<wi::bucket_entry<int>, 3> entries{};
    std::array<index, 2> links{};
    std::array<wi::bucket_entry<int>, 1> scratch{};
    int value = 42;
    {
        // Exhaust a unary chain and then two immediate children. Both failures preserve "aaa".
        tree one({std::span(nodes).first(1), std::span(entries).first(1), {}, scratch});
        if (!BOOST_TEST(one.insert("aaa", value).has_value())) {
            return;
        }
        BOOST_TEST(one.insert("aab", value).error() == wi::error::insufficient_capacity);
        BOOST_TEST(one.insert("b", value).error() == wi::error::insufficient_capacity);
        BOOST_TEST(one.size() == 1 && one.find("aaa") == &value);
    }
    // A third child needs a fourth node. Sharing a record address does not merge positions.
    tree three({nodes, entries, links, scratch});
    if (!BOOST_TEST(three.insert("a", value).has_value()) ||
        !BOOST_TEST(three.insert("b", value).has_value())) {
        return;
    }
    BOOST_TEST(three.insert("c", value).error() == wi::error::insufficient_capacity);
    BOOST_TEST(!three.erase("c"));
    BOOST_TEST(!three.erase(""));
    BOOST_TEST(three.find("c") == nullptr);
    auto first = three.begin();
    if (!BOOST_TEST(three.end() != first)) {
        return;
    }
    auto second = first;
    ++second;
    if (!BOOST_TEST(second != three.end())) {
        return;
    }
    BOOST_TEST(&*first == &*second);
    BOOST_TEST(first != second);
    // A terminal on the parent survives deletion of its last child.
    BOOST_TEST(three.insert("", value).has_value());
    BOOST_TEST(three.erase("a"));
    BOOST_TEST(three.erase("b"));
    BOOST_TEST(three.size() == 1 && three.find("") == &value);
}

void ordered() {
    // Lower bound may point at a live but strictly greater key. Erasing a miss preserves it.
    using store = wi::bucket_arena<int, std::uint16_t, wi::ordered_bucket>;
    using tree = wi::basic_burst_trie<int, 1, wi::storage<store>>;
    std::array<wi::bucket_node<std::uint16_t>, 1> nodes{};
    std::array<wi::bucket_entry<int>, 1> entries{}, scratch{};
    tree sorted({nodes, entries, {}, scratch});
    int value = 9;
    if (!BOOST_TEST(sorted.insert("b", value).has_value())) {
        return;
    }
    BOOST_TEST(!sorted.erase("a"));
    BOOST_TEST(!sorted.erase("c"));
    BOOST_TEST(sorted.find("a") == nullptr);
    BOOST_TEST(sorted.find("b") == &value);
}
}  // namespace

int main() {
    labels();
    capacity();
    ordered();
    return boost::report_errors();
}
