// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_TEST_ITERATOR_LAWS_HPP
#define WEBCPP_TEST_ITERATOR_LAWS_HPP

#include <boost/core/lightweight_test.hpp>
#include <concepts>
#include <cstddef>
#include <iterator>
#include <memory>
#include <ranges>
#include <type_traits>
#include <utility>

namespace webcpp::test {
// ELM-006. Test the record's identity and, when possible, an independent cursor for
// its value. An address alone cannot detect a reference into a moving counter.
template <class Ref, class Saved, class Other>
void check_prior_element(Saved const& saved, Other const& expected) {
    if constexpr (std::is_lvalue_reference_v<Ref>) {
        BOOST_TEST(std::addressof(saved) == std::addressof(expected));
    }
    if constexpr (requires {
                      { saved == expected } -> std::convertible_to<bool>;
                  }) {
        BOOST_TEST(saved == expected);
    }
}

template <std::bidirectional_iterator Iter>
void check_reverse_steps(Iter const& first, Iter const& last, std::size_t count) {
    using ref = std::iter_reference_t<Iter>;
    auto reverse = std::views::reverse(std::ranges::subrange(first, last));
    auto reversed = reverse.begin();
    auto cursor = last;
    for (std::size_t n = 0; n < count; ++n) {
        if (!BOOST_TEST(cursor != first && reversed != reverse.end())) {
            return;
        }
        --cursor;
        check_prior_element<ref>(*cursor, *reversed);
        ++reversed;
    }
    BOOST_TEST(cursor == first && reversed == reverse.end());
}

template <std::forward_iterator Iter>
bool check_step(Iter& current, Iter const& first, std::size_t count) {
    using ref = std::iter_reference_t<Iter>;
    auto copy = current;
    auto const& saved = *current;
    auto const prior = current++;
    if (!BOOST_TEST(prior == copy && copy != current)) {
        return false;
    }
    check_prior_element<ref>(saved, *copy);
    auto& advanced = ++copy;
    if (!BOOST_TEST(std::addressof(advanced) == std::addressof(copy) && copy == current)) {
        return false;
    }
    if constexpr (std::bidirectional_iterator<Iter>) {
        auto back = copy--;
        BOOST_TEST(back == current && copy == prior);
        auto& previous = --back;
        BOOST_TEST(std::addressof(previous) == std::addressof(back) && back == prior);
    }
    if constexpr (std::random_access_iterator<Iter>) {
        auto const index = static_cast<std::iter_difference_t<Iter>>(count);
        BOOST_TEST(first + index == prior && prior - first == index && prior < current);
        check_prior_element<ref>(saved, first[index]);
    }
    return true;
}

// ELM-007. Do not use ranges::distance(range) as an independent count. A
// sized range can answer that question by calling exactly the member under test.
template <std::ranges::forward_range Range>
    requires std::ranges::common_range<Range>
void check_iterator_laws(Range&& items) {
    using iter = std::ranges::iterator_t<Range>;
    using ref = std::iter_reference_t<iter>;
    static_assert(std::same_as<decltype(*std::declval<iter const&>()), ref>);
    auto const first = std::ranges::begin(items);
    auto const last = std::ranges::end(items);
    iter const blank{};
    iter const another{};
    BOOST_TEST(blank == another);
    auto current = first;
    std::size_t count = 0;
    for (; current != last; ++count) {
        if (!check_step(current, first, count)) {
            return;
        }
    }
    BOOST_TEST((first == last) == (count == 0));
    if constexpr (std::ranges::sized_range<Range>) {
        BOOST_TEST(count == std::ranges::size(items));
    }
    if constexpr (std::bidirectional_iterator<iter>) {
        check_reverse_steps(first, last, count);
    }
}
}  // namespace webcpp::test
#endif
