// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Borrowed optional slots shared by frontier and bounded proof scratch. */
#ifndef WEBCPP_INTRUSIVE_FRONTIER_BUFFER_HPP
#define WEBCPP_INTRUSIVE_FRONTIER_BUFFER_HPP

#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/frontier_traits.hpp>
#include <webcpp/intrusive/trees/operations.hpp>
#include <webcpp/intrusive/trees/slots.hpp>

#include <algorithm>
#include <bit>
#include <concepts>
#include <cstddef>
#include <limits>
#include <optional>
#include <span>
#include <type_traits>
#include <utility>

namespace webcpp::intrusive::trees {
/** Map a binary leaf count to one slot per addressable height. */
template <>
struct layout_traits<level_layout> {
    /**
     Restrict the usable table to the width of the counter.

     @tparam Count Unsigned leaf counter.
     @param slot_count Physical length of the caller's table.
     @return The length of the addressable prefix.
    */
    template <webcpp::intrusive::detail::peak_count Count>
    [[nodiscard]] static constexpr std::size_t usable_slots(std::size_t slot_count) noexcept {
        return std::min<std::size_t>(slot_count, std::numeric_limits<Count>::digits);
    }

    /**
     Determine the last prefix representable with the supplied levels.

     @tparam Count Unsigned leaf counter.
     @param slot_count Number of optional slots offered by the caller.
     @return All available low bits set, saturating at the maximum counter value.
    */
    template <webcpp::intrusive::detail::peak_count Count>
    [[nodiscard]] static constexpr Count leaf_capacity(std::size_t slot_count) noexcept {
        if (slot_count >= std::numeric_limits<Count>::digits) {
            return std::numeric_limits<Count>::max();
        }
        return static_cast<Count>((Count{1} << slot_count) - 1);
    }
};

/** Keep exactly the completed subtrees encoded by the leaf count. */
template <>
struct materialization_traits<subtree_roots, level_layout> {
    /**
     Count the live peaks independently of the capacity.

     @tparam Count Unsigned leaf counter.
     @param leaf_total Number of accepted leaves.
     @return One retained commitment per set bit.
    */
    template <webcpp::intrusive::detail::peak_count Count>
    [[nodiscard]] static constexpr Count size(Count leaf_total) noexcept {
        return static_cast<Count>(std::popcount(leaf_total));
    }

    /**
     Commit the final carry and retire its lower peaks.

     @tparam T Commitment with nonthrowing publication.
     @param node_slots Exclusively borrowed height table.
     @param child_level First clear bit in the previous leaf count.
     @param next_value Completed carry ready to install.
     @pre The indicated slot is free and every lower slot is live.
     @note The binding advances its leaf count immediately after publication.
    */
    template <class T>
        requires std::is_nothrow_move_constructible_v<T>
    static constexpr void publish(std::span<std::optional<T>> node_slots, std::size_t child_level,
                                  T&& next_value) noexcept {
        using access_type = storage_traits<std::span<std::optional<T>>>;
        access_type::put(node_slots, child_level, std::forward<T>(next_value));
        access_type::clear(node_slots.first(child_level));
    }
};
}  // namespace webcpp::intrusive::trees

namespace webcpp::intrusive::detail {
/**
    Maintains a binary leaf count and the lifetimes of its occupied levels.

    A set bit in the count corresponds to an engaged optional at that
    height. The optional owns the commitment even though the caller owns
    the table. This avoids constructing unused commitments or reserving
    a particular value to mean absence.

    @tparam T Stored commitment, with no default constructor required.
    @tparam Count Unsigned logical leaf counter that also encodes occupancy.
*/
template <class T, peak_count Count = std::size_t>
class peak_buffer {
    /** Compute the representable extent independently of slot lifetime. */
    using order_type = trees::layout_traits<level_layout>;
    /** Borrow the same optional table as a postorder writer. */
    using access_type = trees::storage_traits<std::span<std::optional<T>>>;
    /** Borrows the usable prefix of the caller's optional slots. */
    std::span<std::optional<T>> slots_;
    /** Counts accepted inputs and identifies the live peaks by its set bits. */
    Count total_{};

public:
    /** Names the type retained at one occupied height. */
    using value_type = T;

    /**
        Borrows the entire addressable table, including empty slots.

        @return A read-only span over the usable prefix, in increasing height order.
    */
    [[nodiscard]] std::span<std::optional<T> const> levels() const noexcept { return slots_; }

    /**
        Binds and clears the levels representable by the selected count.

        @param caller_slots Exclusive optional slots kept stable for this binding.
        @post The representable prefix is empty and any excess slots are untouched.
        @note Construction and clearing visit every usable slot once.
    */
    explicit peak_buffer(std::span<std::optional<T>> caller_slots) noexcept
        : slots_(caller_slots.first(order_type::usable_slots<Count>(caller_slots.size()))) {
        clear();
    }

    /** Prevents two independent counts from referring to the same slots. */
    peak_buffer(peak_buffer const&) = delete;
    /** Prevents reassignment of borrowed state. */
    peak_buffer& operator=(peak_buffer const&) = delete;

    /**
        Reports the number of accepted inputs.

        @return The current count with one set bit per occupied slot.
    */
    [[nodiscard]] Count leaf_count() const noexcept { return total_; }

    /**
        Computes the leaf limit without shifting by the count width.

        @return The maximum value of the count for a full-width table,
        or the value with exactly the lowest usable bits set.
    */
    [[nodiscard]] Count leaf_capacity() const noexcept {
        return order_type::leaf_capacity<Count>(slots_.size());
    }

    /**
        Looks up one completed subtree by height.

        @param child_level Height above the leaf level, starting at zero.
        @return A pointer to the stored value, or null for an unused or absent level.
        @note A successful append or clear invalidates borrowed pointers.
    */
    [[nodiscard]] T const* peak(std::size_t child_level) const noexcept {
        return access_type::find(slots_, child_level);
    }

    /**
        Publishes a completed carry and retires the peaks it consumed.

        @param child_level First clear bit of the old count.
        @param next_value Fully computed root for that height.
        @pre The table has capacity for another leaf. All lower slots are engaged.
        @post Lower slots are empty, higher slots are unchanged and the count has
        advanced by one.
        @note One move construction and one reset per consumed level.
    */
    void publish(std::size_t child_level, T&& next_value) noexcept
        requires std::is_nothrow_move_constructible_v<T>
    {
        trees::materialization_traits<subtree_roots, level_layout>::publish(slots_, child_level,
                                                                            std::move(next_value));
        ++total_;
    }

    /**
        Destroys the retained commitments and restores the empty count.

        @post No peak remains valid. The borrowed extent is unchanged.
    */
    void clear() noexcept {
        access_type::clear(slots_);
        total_ = 0;
    }
};
}  // namespace webcpp::intrusive::detail
#endif
