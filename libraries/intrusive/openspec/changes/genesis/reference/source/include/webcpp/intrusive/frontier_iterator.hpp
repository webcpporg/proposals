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
#include <boost/iterator/iterator_categories.hpp>
#include <boost/iterator/iterator_facade.hpp>
#include <cstddef>
#include <iterator>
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
class peak_iterator
    : public boost::iterator_facade<peak_iterator<T, Count>, T const,
                                    boost::bidirectional_traversal_tag, T const&, std::ptrdiff_t> {
    friend class boost::iterator_core_access;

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

    /** Borrow the current commitment from its occupied slot. */
    [[nodiscard]] T const& dereference() const noexcept {
        auto const& peak_slot = slots_[level_];
        BOOST_ASSERT(peak_slot.has_value());
        return *peak_slot;
    }

    /** Advance to the next smaller completed subtree in input order. */
    void increment() noexcept { level_ = navigation_type::next(occupied_, level_); }

    /** Retreat to a larger peak or select the smallest peak from the end. */
    void decrement() noexcept { level_ = navigation_type::previous(occupied_, level_); }

    /** Compare the table, captured occupancy and level. */
    [[nodiscard]] bool equal(peak_iterator const& other_cursor) const noexcept {
        return slots_ == other_cursor.slots_ && occupied_ == other_cursor.occupied_ &&
               level_ == other_cursor.level_;
    }

public:
    /** Names the value of one completed subtree. */
    using value_type = std::remove_cv_t<T>;
    /** Reports bidirectional traversal to ranges algorithms. */
    using iterator_concept = std::bidirectional_iterator_tag;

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
};
}  // namespace webcpp::intrusive::detail
#endif
