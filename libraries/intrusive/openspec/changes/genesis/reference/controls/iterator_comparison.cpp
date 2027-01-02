// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// ELM-001. Compare iterator interfaces over the same dense position predicate.
// Build one variant per object to prevent folding identical clients together.
#include <webcpp/intrusive/dense_tree.hpp>

#include <boost/iterator/iterator_facade.hpp>
#include <boost/stl_interfaces/iterator_interface.hpp>
#include <boost/version.hpp>

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdio>
#include <iterator>
#include <ranges>
#include <type_traits>
#include <utility>

namespace wi = webcpp::intrusive;
using table = wi::basic_dense_tree<unsigned>;
using index_type = std::size_t;

struct position {
    table const* owner{};
    index_type index{};

    void skip_padding() noexcept {
        while (index != owner->capacity() && !owner->contains(index)) {
            ++index;
        }
    }

    void advance() noexcept {
        ++index;
        skip_padding();
    }

    void retreat() noexcept {
        do {
            --index;
        } while (!owner->contains(index));
    }

    bool operator==(position const&) const noexcept = default;
};

struct with_concept {
    using iterator_concept = std::bidirectional_iterator_tag;
};

struct without_concept {};

template <class Tags>
class facade : public boost::iterator_facade<facade<Tags>, index_type,
                                             boost::bidirectional_traversal_tag, index_type>,
               public Tags {
    friend class boost::iterator_core_access;
    position pos_{};

    index_type dereference() const noexcept { return pos_.index; }

    void increment() noexcept { pos_.advance(); }

    void decrement() noexcept { pos_.retreat(); }

    bool equal(facade const& other) const noexcept { return pos_ == other.pos_; }

public:
    facade() = default;

    explicit facade(position pos) noexcept : pos_(pos) {}
};

using interface_base =
    boost::stl_interfaces::v2::iterator_interface<class projected, std::bidirectional_iterator_tag,
                                                  index_type, index_type, void>;

class projected : public interface_base {
    position pos_{};

public:
    using interface_base::operator++;
    using interface_base::operator--;
    projected() = default;

    explicit projected(position pos) noexcept : pos_(pos) {}

    index_type operator*() const noexcept { return pos_.index; }

    projected& operator++() noexcept {
        pos_.advance();
        return *this;
    }

    projected& operator--() noexcept {
        pos_.retreat();
        return *this;
    }

    bool operator==(projected const& other) const noexcept { return pos_ == other.pos_; }
};

using plain = facade<without_concept>;
using tagged = facade<with_concept>;
using original = table::const_iterator;

static_assert(std::input_iterator<plain>);
static_assert(std::bidirectional_iterator<tagged>);
static_assert(std::bidirectional_iterator<projected>);
static_assert(std::bidirectional_iterator<original>);

template <class Iter>
auto positions(table const& tree) {
    if constexpr (std::same_as<Iter, original>) {
        return std::ranges::subrange(tree.begin(), tree.end());
    } else {
        // Match the general cursor's initial search as well as its increments.
        position first{&tree, 0};
        first.skip_padding();
        return std::ranges::subrange(Iter(first), Iter(position{&tree, tree.capacity()}));
    }
}

template <class Iter>
void report(char const* name) {
    static_assert(std::same_as<std::iter_value_t<Iter>, std::size_t>);
    static_assert(std::same_as<std::iter_reference_t<Iter>, std::size_t>);
    using category = typename std::iterator_traits<Iter>::iterator_category;
    std::printf("%s %zu %d %d %d %d %d %d %d\n", name, sizeof(Iter), std::forward_iterator<Iter>,
                std::bidirectional_iterator<Iter>,
                std::derived_from<category, std::forward_iterator_tag>,
                noexcept(*std::declval<Iter&>()), noexcept(++std::declval<Iter&>()),
                noexcept(std::declval<Iter&>()++), std::is_void_v<typename Iter::pointer>);
}

#ifndef WEBCPP_TEST_CURSOR
#define WEBCPP_TEST_CURSOR original
#endif
extern "C" std::size_t sum_positions(table const& tree) {
    std::size_t total = 0;
    for (auto id : positions<WEBCPP_TEST_CURSOR>(tree)) {
        total += id;
    }
    return total;
}

template <class Iter>
bool same(table const& tree) {
    auto probe = positions<Iter>(tree);
    if constexpr (std::bidirectional_iterator<Iter>) {
        if (!std::ranges::equal(probe | std::views::reverse, tree | std::views::reverse)) {
            return false;
        }
    }
    return std::ranges::equal(probe, tree);
}

int main() {
    std::printf("Boost %d\n", BOOST_VERSION);
    std::puts(
        "cursor bytes forward bidi legacy_forward noexcept_deref noexcept_pre noexcept_post "
        "void_pointer");
    report<original>("intrusive");
    report<plain>("facade");
    report<tagged>("facade_tagged");
    report<projected>("stl_interfaces_v2");
    std::array<wi::dense_slot<unsigned>, 255> records{};
    for (std::size_t n = 1; n <= 128; ++n) {
        auto tree = table::bind(n, records);
        if (!tree || !same<plain>(*tree) || !same<tagged>(*tree) || !same<projected>(*tree)) {
            return 1;
        }
        std::size_t expected = 0;
        for (std::size_t i = 0; i < tree->capacity(); ++i) {
            if (tree->contains(i))
                expected += i;
        }
        if (sum_positions(*tree) != expected)
            return 2;
    }
    std::puts("128 extents passed");
}
