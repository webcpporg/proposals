// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Independent cursors over filtered and consecutive records. */
#ifndef WEBCPP_INTRUSIVE_TREES_ITERATOR_HPP
#define WEBCPP_INTRUSIVE_TREES_ITERATOR_HPP

#include <webcpp/intrusive/config.hpp>

#include <boost/assert.hpp>
#include <boost/iterator/iterator_categories.hpp>
#include <boost/iterator/iterator_facade.hpp>
#include <cstddef>
#include <iterator>
#include <optional>
#include <type_traits>

namespace webcpp::intrusive::detail {
/** Project an occupied slot to its contained commitment without copying it. */
template <class T>
struct read_slot {
    /** Borrow one live value. */
    [[nodiscard]] T const& operator()(std::optional<T> const& live_slot) const noexcept {
        BOOST_ASSERT(live_slot.has_value());
        return *live_slot;
    }
};

/** Borrow a stable table directly, never an iterator into a temporary filter view. */
template <class Access>
class tree_iterator
    : public boost::iterator_facade<
          tree_iterator<Access>, std::remove_reference_t<typename Access::reference>,
          boost::bidirectional_traversal_tag, typename Access::reference, std::ptrdiff_t> {
    friend class boost::iterator_core_access;

    /** Independent read-only access to this sequence. */
    Access access_{};
    /** Current physical or logical offset. */
    std::size_t current_{};

    /** Skip padding-only positions or holes left by removal. */
    void skip_unused() noexcept {
        while (current_ != access_.limit() && !access_.live(current_)) {
            ++current_;
        }
    }

    /** Project a logical position by value or borrow a stored commitment. */
    [[nodiscard]] Access::reference dereference() const noexcept { return access_.read(current_); }

    /** Select the next live record or the end of the sequence. */
    void increment() noexcept {
        ++current_;
        skip_unused();
    }

    /** Select the preceding live record, skipping holes in reverse order. */
    void decrement() noexcept {
        do {
            --current_;
        } while (!access_.live(current_));
    }

    /** Compare the sequence identity as well as the offset. */
    [[nodiscard]] bool equal(tree_iterator const& other_cursor) const noexcept {
        return access_ == other_cursor.access_ && current_ == other_cursor.current_;
    }

public:
    /** Name the unqualified value for both stored and projected elements. */
    using value_type = std::remove_cvref_t<typename Access::reference>;
    /** Retain bidirectional range traversal even for a by-value position.
        Boost supplies an input category to legacy algorithms for that case. */
    using iterator_concept = std::bidirectional_iterator_tag;

    /** Singular iterator. */
    tree_iterator() noexcept = default;

    /** Find the next selected element from this offset. */
    tree_iterator(Access access_ref, std::size_t start_index) noexcept
        : access_(access_ref), current_(start_index) {
        skip_unused();
    }
};
}  // namespace webcpp::intrusive::detail

#endif
