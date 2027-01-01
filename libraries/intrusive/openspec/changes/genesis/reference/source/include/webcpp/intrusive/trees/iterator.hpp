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
class tree_iterator {
    /** Independent read-only access to this sequence. */
    Access access_{};
    /** Current physical or logical offset. */
    std::size_t current_{};

    /** Skip padding-only positions or holes left by removal. */
    void advance() noexcept {
        while (current_ != access_.limit() && !access_.live(current_)) {
            ++current_;
        }
    }

public:
    /** Read-only commitment reference or logical position. */
    using reference = Access::reference;
    /** Value copied from one position. */
    using value_type = std::remove_cvref_t<reference>;
    /** Distances in a traversal. */
    using difference_type = std::ptrdiff_t;
    /** No direct access to the physical record. */
    using pointer = void;
    /** Position projections yield prvalues. */
    using iterator_category =
        std::conditional_t<std::is_reference_v<reference>, std::bidirectional_iterator_tag,
                           std::input_iterator_tag>;
    /** Independent traversal in both directions. */
    using iterator_concept = std::bidirectional_iterator_tag;
    /** Singular iterator. */
    tree_iterator() noexcept = default;

    /** Find the next selected element from this offset. */
    tree_iterator(Access access_ref, std::size_t start_index) noexcept
        : access_(access_ref), current_(start_index) {
        advance();
    }

    /** Project the current element without materializing the rest. */
    [[nodiscard]] reference operator*() const noexcept { return access_.read(current_); }

    /** Advance to the next selected record or end. */
    tree_iterator& operator++() noexcept {
        ++current_;
        advance();
        return *this;
    }

    /** Preserve a copy at the old position. */
    tree_iterator operator++(int) noexcept {
        auto old_value = *this;
        ++*this;
        return old_value;
    }

    /** Select the previous live record. */
    tree_iterator& operator--() noexcept {
        do {
            --current_;
        } while (!access_.live(current_));
        return *this;
    }

    /** Preserve a copy before stepping backwards. */
    tree_iterator operator--(int) noexcept {
        auto old_value = *this;
        --*this;
        return old_value;
    }

    /** Only cursors into the same sequence compare equal. */
    [[nodiscard]] bool operator==(tree_iterator const&) const noexcept = default;
};
}  // namespace webcpp::intrusive::detail

#endif
