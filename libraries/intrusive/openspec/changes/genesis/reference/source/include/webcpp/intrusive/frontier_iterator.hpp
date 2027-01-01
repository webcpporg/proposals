// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Read-only navigation over the occupied bits of an ordered prefix. */
#ifndef WEBCPP_INTRUSIVE_FRONTIER_ITERATOR_HPP
#define WEBCPP_INTRUSIVE_FRONTIER_ITERATOR_HPP

#include <webcpp/intrusive/config.hpp>

#include <bit>
#include <boost/assert.hpp>
#include <cstddef>
#include <iterator>
#include <memory>
#include <optional>
#include <type_traits>
#include <webcpp/intrusive/frontier_traits.hpp>
#include <webcpp/intrusive/trees/operations.hpp>

namespace webcpp::intrusive::trees {
/** Navigate occupied levels from the largest completed subtree to the smallest. */
template <>
struct traversal_traits<subtree_roots, level_layout> {
    /**
     Start at the most significant occupied bit.

     @tparam Count Unsigned leaf counter.
     @param leaf_total Number of leaves in the prefix.
     @return Highest occupied height, or minus one for an empty prefix.
    */
    template <webcpp::intrusive::detail::peak_count Count>
    [[nodiscard]] static constexpr int first(Count leaf_total) noexcept {
        return static_cast<int>(std::bit_width(leaf_total)) - 1;
    }

    /**
     Advance in input order by selecting the next lower bit.

     @tparam Count Unsigned leaf counter.
     @param leaf_total Number of leaves in the prefix.
     @param peak_level Current height.
     @pre The current height identifies an occupied level.
     @return The next occupied height, or minus one at the end.
    */
    template <webcpp::intrusive::detail::peak_count Count>
    [[nodiscard]] static constexpr int next(Count leaf_total, int peak_level) noexcept {
        using mask_type = std::common_type_t<unsigned, Count>;
        auto const mask_bits = static_cast<mask_type>(leaf_total);
        // Consecutive occupied levels need no leading-zero scan.
        if (peak_level > 0 && ((mask_bits >> static_cast<unsigned>(peak_level - 1)) & 1u)) {
            return peak_level - 1;
        }
        auto const lower_mask = (mask_type{1} << static_cast<unsigned>(peak_level)) - 1;
        return first(mask_bits & lower_mask);
    }

    /**
     Retreat by selecting the least significant bit above the current level.

     @tparam Count Unsigned leaf counter.
     @param leaf_total Number of leaves in the prefix.
     @param peak_level Current occupied height, or minus one for the end.
     @pre A preceding peak exists.
     @return Height of the preceding peak in input order.
    */
    template <webcpp::intrusive::detail::peak_count Count>
    [[nodiscard]] static constexpr int previous(Count leaf_total, int peak_level) noexcept {
        using mask_type = std::common_type_t<unsigned, Count>;
        auto const level_bit =
            peak_level < 0 ? mask_type{0} : mask_type{1} << static_cast<unsigned>(peak_level);
        auto const upper_mask = level_bit == 0 ? ~mask_type{0} : ~(level_bit | (level_bit - 1));
        return std::countr_zero(static_cast<mask_type>(leaf_total) & upper_mask);
    }
};
}  // namespace webcpp::intrusive::trees

namespace webcpp::intrusive::detail {
/**
    Traverses only the occupied heights of a borrowed level table.

    The cursor captures the count as a bit mask. Its largest set bit
    identifies the leftmost complete subtree. Advancing selects the next
    lower set bit and retreating selects the next higher one. Each step
    takes constant time for a fixed counter width and copies no commitment.

    The mask is a snapshot but the values are borrowed. Independent copies
    can be traversed in either direction until the table is changed. After
    a clear or successful append, discard the old cursors, including the
    past-the-end cursor.

    @tparam T Commitment stored in a live optional slot.
    @tparam Count Unsigned leaf counter whose bits identify occupied heights.
*/
template <class T, peak_count Count>
class peak_iterator {
    /** Navigate the captured mask without consulting the values. */
    using navigation_type = trees::traversal_traits<subtree_roots, level_layout>;
    /** Keeps bitwise arithmetic unsigned even for a narrow count. */
    using mask_type = std::common_type_t<unsigned, Count>;
    /** Points to the slot for height zero in the borrowed level table. */
    std::optional<T> const* slots_{};
    /** Captures the occupied levels at the start of a traversal. */
    mask_type occupied_{};
    /** Holds the current height or minus one for the past-the-end position. */
    int level_ = -1;

public:
    /** Names the value of one completed subtree. */
    using value_type = T;
    /** Represents signed distances of at most the counter width. */
    using difference_type = std::ptrdiff_t;
    /** Borrows a read-only commitment without exposing its optional slot. */
    using reference = T const&;
    /** Points to the read-only commitment of the current peak. */
    using pointer = T const*;
    /** Reports bidirectional traversal to iterator-based algorithms. */
    using iterator_category = std::bidirectional_iterator_tag;
    /** Reports bidirectional traversal to ranges algorithms. */
    using iterator_concept = iterator_category;

    /** Creates a singular iterator for later assignment or comparison. */
    peak_iterator() noexcept = default;

    /**
        Binds a cursor to one occupied height or to the end of a traversal.

        @param slot_data Address of the caller's first stable optional slot.
        @param leaf_total Number of accepted leaves at construction.
        @param peak_level A set bit in the count, or minus one for the end.
        @pre Each set bit corresponds to a live commitment in the table.
    */
    peak_iterator(std::optional<T> const* slot_data, Count leaf_total, int peak_level) noexcept
        : slots_(slot_data), occupied_(leaf_total), level_(peak_level) {}

    /**
        Borrows the commitment for the current subtree.

        @pre The cursor is dereferenceable and the table has not changed.
        @return A const reference to the value inside the occupied slot.
    */
    [[nodiscard]] reference operator*() const noexcept {
        auto const& peak_slot = slots_[level_];
        BOOST_ASSERT(peak_slot.has_value());
        return *peak_slot;
    }

    /**
        Provides member access without copying the current commitment.

        @pre The cursor is dereferenceable.
        @return The address of the same object as dereference.
    */
    [[nodiscard]] pointer operator->() const noexcept { return std::addressof(**this); }

    /**
        Advances to the next smaller completed subtree in input order.

        @pre The cursor is dereferenceable.
        @return This cursor after moving to the next occupied height or the end.
    */
    peak_iterator& operator++() noexcept {
        level_ = navigation_type::next(occupied_, level_);
        return *this;
    }

    /**
        Saves the current position before advancing one peak.

        @pre The cursor is dereferenceable.
        @return An independent copy at the preceding position.
    */
    peak_iterator operator++(int) noexcept {
        auto prior_cursor = *this;
        ++*this;
        return prior_cursor;
    }

    /**
        Moves to the preceding peak in input order.

        @pre The cursor has a predecessor. The end cursor of a nonempty range
        has the smallest completed subtree as its predecessor.
        @return This cursor after moving to the preceding occupied height.
    */
    peak_iterator& operator--() noexcept {
        level_ = navigation_type::previous(occupied_, level_);
        return *this;
    }

    /**
        Saves the current position before moving to the preceding peak.

        @pre The cursor has a predecessor.
        @return An independent copy at the original position.
    */
    peak_iterator operator--(int) noexcept {
        auto prior_cursor = *this;
        --*this;
        return prior_cursor;
    }

    /**
        Compares two cursor positions in the same unmodified range.

        @return True when the table pointer, captured occupancy and level match.
    */
    friend bool operator==(peak_iterator const&, peak_iterator const&) noexcept = default;
};
}  // namespace webcpp::intrusive::detail
#endif
