// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/linked_tree.hpp>

#include "../example/intrusive/examples/bitcoin/fixture.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/intrusive/bs_set_hook.hpp>
#include <boost/intrusive/list.hpp>
#include <boost/intrusive/list_hook.hpp>
#include <boost/intrusive/options.hpp>
#include <boost/intrusive/set.hpp>
#include <boost/intrusive/set_hook.hpp>
#include <boost/system/result.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <ranges>
#include <vector>

namespace {
namespace bi = boost::intrusive;
namespace wi = webcpp::intrusive;
using boost::system::result;

struct transaction : bi::bs_set_base_hook<> {
    bi::set_member_hook<> ordered;
    std::size_t key;
    example::digest txid{};

    explicit transaction(std::uint8_t value) : key(value) { txid.front() = value; }

    bool operator<(transaction const& other) const noexcept { return key < other.key; }
};

using index_type =
    bi::set<transaction,
            bi::member_hook<transaction, bi::set_member_hook<>, &transaction::ordered>>;

// INT-008. The stable record belongs to this ordered index. Only its key may change.
result<void> replace_key(index_type& index, transaction& value, std::size_t key) {
    auto previous = value.key;
    index.erase(index.iterator_to(value));
    value.key = key;
    if (index.insert(value).second)
        return {};
    value.key = previous;
    auto restored = index.insert(value);
    if (!restored.second)
        return wi::error::invalid_state;
    return wi::error::conflict;
}

void keys() {
    transaction a(1), b(3), c(5);
    index_type index;
    index.insert(a);
    index.insert(b);
    index.insert(c);
    BOOST_TEST(replace_key(index, b, 4));
    BOOST_TEST(index.find(transaction(3)) == index.end());
    BOOST_TEST(index.find(transaction(4)) == index.iterator_to(b));
    BOOST_TEST(replace_key(index, b, 5).error() == wi::error::conflict);
    BOOST_TEST(index.find(transaction(4)) == index.iterator_to(b));
    BOOST_TEST(index.find(transaction(5)) == index.iterator_to(c));
    BOOST_TEST_EQ(index.size(), 3U);
    // TOP-TRI-007. The lookup key 2 is absent between 1 and 4.
    auto following = index.lower_bound(transaction(2));
    if (!BOOST_TEST(following != index.begin() && following != index.end()))
        return;
    BOOST_TEST_EQ(following->key, 4U);
    BOOST_TEST_EQ(std::prev(following)->key, 1U);
    BOOST_TEST(index.lower_bound(transaction(0)) == index.begin());
    BOOST_TEST(index.upper_bound(transaction(5)) == index.end());
}

// INT-010. The ordinals alone specify the authenticated order.
result<example::digest> calculate(bool right_first, bool swap_children) {
    transaction root(0), one(1), two(2);
    wi::linked_tree<transaction> tree;
    if (auto linked = tree.link_root(root); !linked)
        return linked.error();
    for (bool is_right : {right_first, !right_first}) {
        auto side = is_right ? wi::child_side::right : wi::child_side::left;
        if (auto linked = tree.link(root, side, is_right != swap_children ? two : one); !linked)
            return linked.error();
    }
    std::array<example::digest, 2> leaves{};
    std::size_t count = 0;
    for (auto const& value : tree.walk(wi::walk_order::postorder)) {
        if (&value == &root)
            break;
        if (count == leaves.size())
            return wi::error::invalid_state;
        leaves[count++] = value.txid;
    }
    if (count != 2)
        return wi::error::missing_node;
    return example::bitcoin::hash_pair(0, leaves[0], leaves[1]);
}

void commitments() {
    auto first = calculate(false, false), second = calculate(true, false),
         swapped = calculate(true, true);
    constexpr auto anchor =
        example::from_hex("4bb6dd7f695e21b2665306aa4af643b21aaed64ee28baf98fc0baac77a6e8fff");
    BOOST_TEST(first && *first == anchor);
    BOOST_TEST(second && *second == anchor);
    BOOST_TEST(swapped && *swapped != anchor);
}

// TOP-TRI-008. Each chosen level has its own list hook in the same stable record.
struct entry {
    using hook = bi::list_member_hook<>;
    hook base, middle, top;
    std::size_t key;

    explicit entry(std::size_t id) : key(id) {}
};

template <entry::hook entry::* Member>
using level = bi::list<entry, bi::member_hook<entry, entry::hook, Member>>;

void skip_levels() {
    entry a(1), b(2), c(3), d(4), e(5), f(6), g(7);
    level<&entry::base> base;
    level<&entry::middle> middle;
    level<&entry::top> top;
    for (auto* item : {&a, &b, &c, &d, &f, &g})
        base.push_back(*item);
    for (auto* item : {&b, &d, &f})
        middle.push_back(*item);
    top.push_back(d);
    std::vector<std::size_t> path;
    auto lookup = [&](std::size_t key) {
        path.clear();
        entry* previous = nullptr;
        auto search = [&](auto& row) -> entry* {
            auto first = previous ? std::next(row.iterator_to(*previous)) : row.begin();
            for (; first != row.end(); ++first) {
                path.push_back(first->key);
                if (first->key == key)
                    return std::addressof(*first);
                if (first->key > key)
                    break;
                previous = std::addressof(*first);
            }
            return nullptr;
        };
        if (auto* item = search(top))
            return item;
        if (auto* item = search(middle))
            return item;
        return search(base);
    };
    BOOST_TEST(lookup(5) == nullptr);
    BOOST_TEST((path == std::vector<std::size_t>{4, 6, 6}));
    middle.insert(middle.iterator_to(f), e);
    base.insert(base.iterator_to(f), e);
    BOOST_TEST(lookup(5) == &e);
    BOOST_TEST((path == std::vector<std::size_t>{4, 5}));
    BOOST_TEST(std::ranges::is_sorted(middle, {}, &entry::key));
    BOOST_TEST(std::ranges::is_sorted(base, {}, &entry::key));
    middle.erase(middle.iterator_to(e));
    base.erase(base.iterator_to(e));
    BOOST_TEST(lookup(5) == nullptr);
    BOOST_TEST((path == std::vector<std::size_t>{4, 6, 6}));
    BOOST_TEST(lookup(7) == &g);
}
}  // namespace

int main() {
    keys();
    commitments();
    skip_levels();
    return boost::report_errors();
}
