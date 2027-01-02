// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <array>
#include <boost/core/lightweight_test.hpp>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string_view>
#include <webcpp/intrusive/bucket_tree.hpp>

namespace {
namespace wi = webcpp::intrusive;
using namespace std::literals;

struct record {
    std::size_t id;

    explicit constexpr record(std::size_t index) : id(index) {}
};

constexpr std::array labels{"\xff\0"sv, ""sv,     "\0"sv,       "\xff"sv,
                            "\0\xff"sv, "\0\0"sv, "\xff\xff"sv, "\0\xff\0"sv};
std::array records{record(0), record(1), record(2), record(3),
                   record(4), record(5), record(6), record(7)};
using membership = std::array<bool, labels.size()>;

template <class Tree>
void query(Tree const& tree, membership const& present, std::string_view key) {
    record const* exact = nullptr;
    record const* longest = nullptr;
    membership ancestors{}, descendants{};
    for (std::size_t i = 0; i < labels.size(); ++i) {
        if (!present[i]) {
            continue;
        }
        if (key == labels[i]) {
            exact = &records[i];
        }
        descendants[i] = labels[i].starts_with(key);
        ancestors[i] = key.starts_with(labels[i]);
        if (ancestors[i] && (!longest || labels[longest->id].size() < labels[i].size())) {
            longest = &records[i];
        }
    }
    BOOST_TEST(tree.find(key) == exact);
    BOOST_TEST(tree.longest_prefix(key) == longest);
    auto const compare = [](auto&& range, membership wanted) {
        for (auto const& item : range) {
            if (!BOOST_TEST(item.id < wanted.size())) {
                return;
            }
            BOOST_TEST(&item == &records[item.id] && wanted[item.id]);
            wanted[item.id] = false;
        }
        BOOST_TEST(wanted == membership{});
    };
    compare(tree.common_prefixes(key), ancestors);
    compare(tree.prefix_range(key), descendants);
}

template <class Tree>
void cases() {
    using index = typename wi::tree_traits<Tree>::store_type::index_type;
    std::array<wi::bucket_node<index>, 16> nodes{};
    std::array<wi::bucket_entry<record>, 64> entries{};
    std::array<wi::bucket_entry<record>, 2> scratch{};
    std::array<index, 16 * 256> links{};
    Tree tree({nodes, entries, links, scratch});
    membership present{};
    for (bool insert : {true, false}) {
        for (std::size_t i = 0; i < labels.size(); ++i) {
            if (insert) {
                BOOST_TEST(tree.insert(labels[i], records[i]).has_value());
            } else {
                BOOST_TEST(tree.erase(labels[i]));
            }
            present[i] = insert;
            for (auto const key : labels) {
                query(tree, present, key);
            }
            query(tree, present, "\0\xff\0\xff"sv);
        }
    }
}
}  // namespace

int main() {
    using sorted = wi::bucket_arena<record, std::uint16_t, wi::ordered_bucket>;
    cases<wi::basic_burst_trie<record, 2>>();
    cases<wi::basic_burst_trie<record, 2, wi::storage<sorted>>>();
    cases<wi::basic_hat_trie<record, 2>>();
    cases<wi::basic_hat_trie<record, 2, wi::node_layout<wi::dense_byte_layout>>>();
    return boost::report_errors();
}
