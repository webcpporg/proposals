// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>
#include <span>
#include <string_view>
#include <webcpp/intrusive/basic_tree.hpp>
#include <webcpp/intrusive/bucket_tree.hpp>
#include <webcpp/intrusive/radix_tree.hpp>
#include <webcpp/intrusive/succinct.hpp>
#include <webcpp/intrusive/trees/concepts/key.hpp>
#include <webcpp/intrusive/trees/concepts/mutation.hpp>

namespace {
namespace wi = webcpp::intrusive;
namespace wt = wi::trees;

struct pinned {
    int record_id;
    pinned(pinned const&) = delete;
    pinned& operator=(pinned const&) = delete;
};

template <class T>
concept borrowed_indices = requires {
    typename wi::basic_radix_tree<T, 2>;
    typename wi::basic_hat_trie<T, 8>;
    typename wi::basic_burst_trie<T, 8>;
    typename wi::basic_tree<T, wi::topology<wi::byte_trie>, wi::materialization<wi::compact_nodes>>;
};

static_assert(borrowed_indices<pinned> && !borrowed_indices<void>);

struct reader {
    using value_type = int;
    using key_type = std::string_view;
    [[nodiscard]] int const* find(key_type) const;
    [[nodiscard]] int const* longest_prefix(key_type) const;
    [[nodiscard]] std::span<int const> prefix_range(key_type) const;
    [[nodiscard]] std::span<int const> common_prefixes(key_type) const;
};

struct editor {
    using value_type = int;
    using key_type = int;
    using frame_type = unsigned;
    [[nodiscard]] boost::system::result<int> at(int) const;
    boost::system::result<void> insert_or_assign(int, int, std::span<unsigned>);
    boost::system::result<void> erase(int, std::span<unsigned>);
};

struct partial {
    using value_type = int;
    using key_type = int;
    int* find(int);
    bool erase(int);
};

static_assert(wt::key_readable<reader> && wt::key_readable<editor> && !wt::key_readable<partial>);
static_assert(wt::key_findable<reader> && !wt::key_findable<editor>);
static_assert(wt::key_erasable<editor> && wt::key_erasable<partial> && !wt::key_erasable<reader>);
static_assert(wt::key_insertable<editor> && !wt::key_insertable<reader>);
static_assert(wt::keyed<editor> && !wt::keyed<partial>);
static_assert(wt::prefix_searchable<reader> && !wt::prefix_searchable<editor>);
static_assert(wt::longest_prefix_searchable<reader> && !wt::longest_prefix_searchable<editor>);
static_assert(wt::prefix_enumerable<reader> && !wt::prefix_enumerable<editor>);

}  // namespace

int main() {
    BOOST_TEST(!wt::keyed<reader>);
    return boost::report_errors();
}
