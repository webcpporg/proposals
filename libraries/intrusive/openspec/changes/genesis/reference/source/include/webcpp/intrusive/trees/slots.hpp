// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Share optional lifetimes between level tables and postorder history. */
#ifndef WEBCPP_INTRUSIVE_TREES_SLOTS_HPP
#define WEBCPP_INTRUSIVE_TREES_SLOTS_HPP

#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/trees/operations.hpp>

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <type_traits>
#include <utility>

namespace webcpp::intrusive::trees {
/**
 Borrow optional slots without assuming what an offset means.

 The layout selects the offset. The materialization controls which live slots
 survive an edit. Neither an empty table nor a disengaged slot constructs a
 commitment. Only the exclusive writer may change a slot during a binding.

 @tparam T Commitment held at each occupied offset.
*/
template <class T>
struct storage_traits<std::span<std::optional<T>>> {
    /**
     Inspect one physical slot in constant time.

     @param node_slots Stable read-only table.
     @param slot_index Zero-based offset in the table.
     @return A borrowed pointer, or null for an absent or disengaged slot.
    */
    [[nodiscard]] static constexpr T const* find(std::span<std::optional<T> const> node_slots,
                                                 std::size_t slot_index) noexcept {
        if (slot_index >= node_slots.size()) {
            return nullptr;
        }
        auto const& node_slot = node_slots[slot_index];
        return node_slot ? std::addressof(*node_slot) : nullptr;
    }

    /**
     Begin a commitment's lifetime at one free position.

     @param node_slots Exclusively borrowed writable table.
     @param slot_index Offset of the disengaged destination.
     @param next_value Independent commitment to move into the table.
     @pre The offset is in bounds and the destination is empty.
     @note A failed move leaves the slot disengaged.
    */
    static constexpr void put(std::span<std::optional<T>> node_slots, std::size_t slot_index,
                              T&& next_value) noexcept(std::is_nothrow_move_constructible_v<T>) {
        node_slots[slot_index].emplace(std::move(next_value));
    }

    /**
     Destroy any engaged commitments in a caller-selected interval.

     @param node_slots Exclusive subspan of slots to visit once.
    */
    static constexpr void clear(std::span<std::optional<T>> node_slots) noexcept {
        for (auto& prior_slot : node_slots) {
            prior_slot.reset();
        }
    }
};
}  // namespace webcpp::intrusive::trees

#endif
