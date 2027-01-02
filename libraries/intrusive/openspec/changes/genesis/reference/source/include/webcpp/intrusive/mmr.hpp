// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_INTRUSIVE_MMR_HPP
#define WEBCPP_INTRUSIVE_MMR_HPP

#include <webcpp/intrusive/config.hpp>

#include <iterator>
#include <webcpp/intrusive/algorithm/append.hpp>
#include <webcpp/intrusive/algorithm/forest.hpp>
#include <webcpp/intrusive/algorithm/mmr.hpp>
#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/trees/iterator.hpp>
#include <webcpp/intrusive/trees/operations.hpp>
#include <webcpp/intrusive/trees/slots.hpp>

#include <boost/system/result.hpp>

#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <span>
#include <type_traits>
#include <utility>

namespace webcpp::intrusive {

/**
 Pairs the root of a complete mountain with its forest position.

 Copying a peak copies the position and keeps the reference to the original commitment. Use it only
 while the binding and its backing storage are live and unchanged.

 @tparam T Commitment stored at a materialized position.
*/
template <class T>
struct mmr_peak {
    /** Height above the leaves and zero-based offset of the mountain root in its row. */
    forest_position at;
    /** Read-only reference into the caller's postorder table. */
    T const& value;
};

namespace detail {
/** Check the logical leaf bound and the entire suffix before staging a carry. */
[[nodiscard]] constexpr std::optional<error> mmr_append_error(std::uint64_t leaf_count,
                                                              std::size_t available) noexcept {
    if (leaf_count >= forest_limit - 1) {
        return error::overflow;
    }
    if (available <= trees::topology_traits<binary_topology>::carries(leaf_count)) {
        return error::insufficient_capacity;
    }
    return {};
}
}  // namespace detail

namespace trees {
/** Keep one entry for each accepted leaf and one for each completed carry. */
template <>
struct materialization_traits<all_nodes, postorder_layout> {
    /**
     Count the prefix including parents that are no longer peaks.

     @param leaf_total Number of accepted leaves, strictly below 2^63.
     @return Twice the leaf count minus the number of set bits.
     @note Compare the result to the available storage before narrowing to a slot index.
    */
    [[nodiscard]] static constexpr std::uint64_t size(std::uint64_t leaf_total) noexcept {
        return webcpp::intrusive::detail::mmr_size(leaf_total);
    }
};

/** Locate leaves and completed peaks in postorder history. */
template <>
struct layout_traits<postorder_layout> {
    /**
     Find the slot at which an append began.

     @param leaf_id Zero-based leaf ordinal, strictly below 2^63.
     @return Number of entries preceding the leaf.
    */
    [[nodiscard]] static constexpr std::uint64_t leaf_index(std::uint64_t leaf_id) noexcept {
        return materialization_traits<all_nodes, postorder_layout>::size(leaf_id);
    }

    /**
     Locate a completed subtree in the retained prefix.

     @param node_at Height and row offset of the complete subtree.
     @pre The position belongs to a prefix with fewer than 2^63 leaves.
     @return Zero-based slot index of the subtree root.
     @note Use `mmr_encode` to check an externally supplied position.
    */
    [[nodiscard]] static constexpr std::uint64_t peak_index(forest_position node_at) noexcept {
        return webcpp::intrusive::detail::mmr_index(node_at);
    }
};

namespace detail {
/** Require a stable address when projecting a commitment from an external table. */
template <class Range>
concept postorder_source =
    std::ranges::random_access_range<Range const> &&
    requires(Range const& node_values, std::size_t slot_index) {
        requires std::is_lvalue_reference_v<decltype(node_values[slot_index])>;
        requires std::same_as<std::remove_cvref_t<decltype(node_values[slot_index])>,
                              std::ranges::range_value_t<Range>>;
    };
}  // namespace detail

/** Project the retained history without constructing intermediate arrays. */
template <>
struct traversal_traits<all_nodes, postorder_layout> {
    /**
     Select leaves in insertion order.

     @tparam Range Read-only postorder commitments.
     @param node_values Stable table containing the entire active prefix.
     @param leaf_total Number of leaves in the prefix.
     @pre Every selected index is addressable until the last use of the view.
     @return A lazy range borrowing the original leaves.
    */
    template <detail::postorder_source Range>
    [[nodiscard]] static auto leaves(Range& node_values, std::uint64_t leaf_total) {
        return std::views::iota(std::uint64_t{}, leaf_total) |
               std::views::transform([&node_values](std::uint64_t leaf_id) -> auto const& {
                   auto const slot_index = layout_traits<postorder_layout>::leaf_index(leaf_id);
                   return std::as_const(node_values)[static_cast<std::size_t>(slot_index)];
               });
    }

    /**
     Select one record per set count bit, starting with the largest mountain.

     @tparam Range Read-only postorder commitments.
     @param node_values Stable table containing the entire active prefix.
     @param leaf_total Number of leaves in the prefix.
     @pre Every selected index is addressable until the last use of the view.
     @return A lazy range of positions with borrowed commitments.
    */
    template <detail::postorder_source Range>
    [[nodiscard]] static auto peaks(Range& node_values, std::uint64_t leaf_total) {
        return std::views::iota(0u, static_cast<unsigned>(std::bit_width(leaf_total))) |
               std::views::reverse | std::views::filter([leaf_total](unsigned node_height) {
                   return ((leaf_total >> node_height) & 1u) != 0;
               }) |
               std::views::transform([&node_values, leaf_total](unsigned node_height) {
                   forest_position const node_at{
                       .height = node_height,
                       .offset = (leaf_total >> node_height) - 1,
                   };
                   auto const slot_index = layout_traits<postorder_layout>::peak_index(node_at);
                   auto const& peak_value =
                       std::as_const(node_values)[static_cast<std::size_t>(slot_index)];
                   using element_type =
                       std::remove_const_t<std::remove_reference_t<decltype(peak_value)>>;
                   return mmr_peak<element_type>{node_at, peak_value};
               });
    }
};

/** Use the new parent's absolute postorder index when combining two mountains. */
template <>
struct reduction_traits<postorder_layout> {
    /**
     Read the old peak and the new carry before invoking the parent operation.

     @tparam T Commitment stored at a materialized position.
     @tparam Parent Const callable taking the index and ordered commitments.
     @param post_index Zero-based position reserved for this parent.
     @param left_slot Existing completed subtree.
     @param right_slot Carry in the provisional suffix.
     @param node_parent Operation combining the two commitments.
     @return The resulting commitment, invalid state for an absent operand
     or the original callback failure.
    */
    template <class T, class Parent>
    [[nodiscard]] static boost::system::result<T> parent(std::uint64_t post_index,
                                                         std::optional<T> const& left_slot,
                                                         std::optional<T> const& right_slot,
                                                         Parent const& node_parent) {
        if (!left_slot.has_value() || !right_slot.has_value()) {
            return error::invalid_state;
        }
        return node_parent(std::move(post_index), *left_slot, *right_slot);
    }
};

/** Stage leaves and parents in the free suffix and publish both counts on success. */
template <>
struct growth_traits<append_only, postorder_layout> {
private:
    /** Roll back only newly constructed slots, including on a callback exception. */
    template <class T>
    struct staged_tail {
        /** Unpublished suffix of the postorder table. */
        std::span<std::optional<T>> slots;
        /** Number of constructed entries in the suffix. */
        std::size_t written = 0;

        /** Discard a partial append unless its entries were published. */
        ~staged_tail() { storage_traits<std::span<std::optional<T>>>::clear(slots.first(written)); }
    };

public:
    /**
     Extend the postorder history by one leaf in amortized constant work.

     @tparam T Commitment moved into a free slot.
     @tparam Parent Const operation on an index and two ordered children.
     @param node_slots Exclusively borrowed optional table.
     @param node_count Length of the live prefix, advanced only on success.
     @param leaf_count Number of recorded leaves, advanced only on success.
     @param next_leaf Commitment to move into the first free slot.
     @param node_parent Parent operation preserving the table and counters.
     @pre The live prefix describes exactly `leaf_count` leaves, the suffix is empty
     and neither the counters nor the input alias the slots or each other.
     @return Success, an extent or capacity error, invalid state for a missing child
     or the original parent error. Failure keeps the committed prefix unchanged.
    */
    template <class T, class Parent>
        requires requires(Parent const& node_parent, T const& child_value) {
            {
                node_parent(std::uint64_t{}, child_value, child_value)
            } -> std::same_as<boost::system::result<T>>;
        }
    [[nodiscard]] static boost::system::result<void> append(std::span<std::optional<T>> node_slots,
                                                            std::size_t& node_count,
                                                            std::uint64_t& leaf_count,
                                                            T&& next_leaf,
                                                            Parent const& node_parent) {
        if (auto const failure = webcpp::intrusive::detail::mmr_append_error(
                leaf_count, node_slots.size() - node_count)) {
            return *failure;
        }
        auto const carry_count = topology_traits<binary_topology>::carries(leaf_count);
        using access_type = storage_traits<std::span<std::optional<T>>>;
        staged_tail<T> staged_values{node_slots.subspan(node_count)};
        access_type::put(staged_values.slots, 0, std::forward<T>(next_leaf));
        ++staged_values.written;
        for (unsigned node_height = 0; node_height < carry_count; ++node_height) {
            auto const peak_address = forest_position{
                .height = node_height,
                .offset = (leaf_count >> node_height) - 1,
            };
            auto const peak_index = layout_traits<postorder_layout>::peak_index(peak_address);
            auto const post_index = static_cast<std::uint64_t>(node_count) + staged_values.written;
            auto next_value = reduction_traits<postorder_layout>::parent(
                post_index, node_slots[static_cast<std::size_t>(peak_index)],
                staged_values.slots[node_height], node_parent);
            if (!next_value.has_value()) {
                return next_value.error();
            }
            access_type::put(staged_values.slots, staged_values.written, std::move(*next_value));
            ++staged_values.written;
        }
        node_count += std::exchange(staged_values.written, 0);
        ++leaf_count;
        return {};
    }
};
}  // namespace trees

/**
 Materializes a Merkle mountain range in caller-owned storage.

 Each append writes one leaf followed by the parents formed by binary carries. Existing entries
 stay in postorder, so an old position number continues to identify the same subtree. For example,
 three leaves occupy four slots and have peaks of heights one and zero.

 For n leaves, supply `2 * n - popcount(n)` slots, counting both leaves and internal nodes. The
 binding holds only a span and counters. It allocates no storage and destroys its active
 commitments on clear or destruction. A successful edit invalidates the borrowed views and peak
 references.

 @tparam T Commitment moved into each engaged slot. It need not be default constructible.
*/
template <class T>
class mmr {
    // A const transform iterator exposes its base. Keep even that base read-only.
    class slot_table : public std::ranges::view_base {
        friend class mmr;
        std::span<std::optional<T>> data_;

    public:
        explicit slot_table(std::span<std::optional<T>> node_slots) noexcept : data_(node_slots) {}

        [[nodiscard]] auto begin() const noexcept {
            return std::span<std::optional<T> const>(data_).begin();
        }

        [[nodiscard]] auto end() const noexcept {
            return std::span<std::optional<T> const>(data_).end();
        }
    };

    using slot_view = std::ranges::transform_view<slot_table, detail::read_slot<T>>;
    slot_view slots_;
    std::size_t used_ = 0;
    std::uint64_t leaves_ = 0;

public:
    /** Commitment stored in each engaged postorder slot. */
    using stored_type = T;
    /** Unqualified commitment obtained through the primary iterator. */
    using value_type = std::ranges::range_value_t<slot_view const>;

    /** Read-only iterator into the primary sequence. */
    using const_iterator = std::ranges::iterator_t<slot_view const>;
    /** Mutating the binding still requires the checked editing operations. */
    using iterator = const_iterator;
    /** Count elements in the primary sequence independently of the leaf count. */
    using size_type = std::size_t;
    /** Signed distance between positions in this sequence. */
    using difference_type = std::iter_difference_t<iterator>;
    /** Borrow a retained commitment without exposing the optional slot. */
    using reference = std::iter_reference_t<iterator>;
    /** Const traversal returns the same read-only element. */
    using const_reference = reference;
    /** Reverse traversal of the same elements. */
    using const_reverse_iterator = std::reverse_iterator<const_iterator>;
    /** Read-only traversal in reverse order. */
    using reverse_iterator = const_reverse_iterator;

    /// Locate the first live element or the end of the sequence.
    ///
    /// Keep the binding and storage stable. Reacquire after a successful edit.
    /// @return A cursor into the primary sequence.
    [[nodiscard]] const_iterator begin() const& noexcept { return const_iterator(slots_.begin()); }

    /** A temporary cannot lend its iterator. */
    [[nodiscard]] const_iterator begin() const&& = delete;

    /// Locate the past-the-end position.
    ///
    /// Keep the binding and storage stable. Reacquire after a successful edit.
    /// @return A cursor into the primary sequence.
    [[nodiscard]] const_iterator end() const& noexcept {
        return const_iterator(slots_.begin() + static_cast<std::ptrdiff_t>(used_));
    }

    /** A temporary cannot lend its iterator. */
    [[nodiscard]] const_iterator end() const&& = delete;

    /// Start read-only iteration.
    ///
    /// Keep the binding and storage stable. Reacquire after a successful edit.
    /// @return A cursor into the primary sequence.
    [[nodiscard]] const_iterator cbegin() const& noexcept { return begin(); }

    /** A temporary cannot lend its iterator. */
    [[nodiscard]] const_iterator cbegin() const&& = delete;

    /// End read-only iteration.
    ///
    /// Keep the binding and storage stable. Reacquire after a successful edit.
    /// @return A cursor into the primary sequence.
    [[nodiscard]] const_iterator cend() const& noexcept { return end(); }

    /** A temporary cannot lend its iterator. */
    [[nodiscard]] const_iterator cend() const&& = delete;

    /// Visit the last live element first.
    ///
    /// Keep the binding and storage stable. Reacquire after a successful edit.
    /// @return A cursor into the primary sequence.
    [[nodiscard]] const_reverse_iterator rbegin() const& noexcept {
        return const_reverse_iterator(end());
    }

    /** A temporary cannot lend its iterator. */
    [[nodiscard]] const_reverse_iterator rbegin() const&& = delete;

    /// End reverse iteration.
    ///
    /// Keep the binding and storage stable. Reacquire after a successful edit.
    /// @return A cursor into the primary sequence.
    [[nodiscard]] const_reverse_iterator rend() const& noexcept {
        return const_reverse_iterator(begin());
    }

    /** A temporary cannot lend its iterator. */
    [[nodiscard]] const_reverse_iterator rend() const&& = delete;

    /// Visit only leaf commitments in insertion order.
    ///
    /// @return A lazy range over the original leaves, valid until a successful edit or destruction.
    [[nodiscard]] auto leaves() const& {
        return trees::traversal_traits<all_nodes, postorder_layout>::leaves(slots_, leaves_);
    }

    /** A temporary cannot lend leaf references. */
    [[nodiscard]] auto leaves() const&& = delete;

    /// Visit completed commitments from the largest mountain to the smallest.
    ///
    /// @return A lazy range of peak values, valid until a successful edit or destruction.
    [[nodiscard]] auto roots() const& {
        return peaks() |
               std::views::transform([](auto peak_value) -> T const& { return peak_value.value; });
    }

    /** A temporary cannot lend root references. */
    [[nodiscard]] auto roots() const&& = delete;

    /**
     Binds an empty array of optional commitments in constant time.

     The constructor borrows the array without scanning it. An empty span is a valid binding with
     zero capacity.

     @param node_slots Writable postorder table with one optional per physical node.
     @pre All slots are disengaged. Keep the table alive, at a stable address and exclusively
     available to this binding until destruction.
    */
    explicit mmr(std::span<std::optional<T>> node_slots) noexcept
        : slots_(slot_table(node_slots), detail::read_slot<T>{}) {}

    /** Prevents two bindings from owning the same active entries. */
    mmr(mmr const&) = delete;
    /** Prevents assignment from replacing a live binding. */
    mmr& operator=(mmr const&) = delete;

    /** Destroys the active prefix in linear time and leaves the caller's slots disengaged. */
    ~mmr() { clear(); }

    /**
     Counts all materialized positions in constant time.

     @return The number of engaged slots, including every leaf and every parent created by a carry.
    */
    [[nodiscard]] std::size_t size() const noexcept { return used_; }

    /**
     Reports the fixed size of the borrowed table in constant time.

     @return The total number of node slots. A single append can require several of the remaining
     slots.
    */
    [[nodiscard]] std::size_t capacity() const noexcept { return slots_.size(); }

    /**
     Counts the leaves in the current prefix in constant time.

     @return The number of successful appends since construction or the last clear.
    */
    [[nodiscard]] std::uint64_t leaf_count() const noexcept { return leaves_; }

    /**
     Checks whether the range contains any mountain in constant time.

     @return True if the leaf count is zero.
    */
    [[nodiscard]] bool empty() const noexcept { return leaves_ == 0; }

    /**
     Destroys all materialized commitments and resets both counters.

     The binding retains its storage. This takes linear time in the old size and invalidates all
     views, iterators and references to stored nodes.
    */
    void clear() noexcept {
        trees::storage_traits<std::span<std::optional<T>>>::clear(slots_.base().data_.first(used_));
        used_ = 0;
        leaves_ = 0;
    }

    /**
     Borrows the materialized commitments in postorder.

     Construction takes constant time. Traversal visits each engaged slot once and performs no
     combinations. In zero-based numbering the offset of each entry equals its postorder number.

     @return A read-only random-access view over the active prefix, valid until a successful
     append, a clear or destruction of the binding. Keep the view alive while using its iterators.
    */
    [[nodiscard]] auto nodes() const& { return std::ranges::subrange(begin(), end()); }

    /** Prevents borrowing node references from a temporary binding. */
    [[nodiscard]] auto nodes() const&& = delete;

    /**
     Borrows the mountain roots from left to right.

     Each set bit of the leaf count identifies one peak. Iteration scans the bit positions from
     high to low, takes logarithmic time in the leaf count and performs no combinations. The peaks
     retain their separate identities.

     @return A lazy view of `mmr_peak<T>` values. Keep the view and binding alive while iterating.
     A successful append, clear or destruction invalidates the view and the references it yields.
    */
    [[nodiscard]] auto peaks() const& {
        return trees::traversal_traits<all_nodes, postorder_layout>::peaks(slots_, leaves_);
    }

    /** Prevents borrowing peak references from a temporary binding. */
    [[nodiscard]] auto peaks() const&& = delete;

    /**
     Extend the postorder table from a range or a pair of input iterators.

     Pass the parent callback after the range or sentinel and an optional projection last.
     The source must be disjoint from the slots. Each successful insertion invalidates views.

     @tparam Args Source, parent operation and optional projection.
     @param input_args Arguments forwarded to the shared single-pass algorithm.
     @return Success or the first failure, retaining earlier successful insertions.
    */
    template <class... Args>
        requires requires(mmr& state_ref, Args&&... range_args) {
            webcpp::intrusive::append_range(state_ref, std::forward<Args>(range_args)...);
        }
    [[nodiscard]] boost::system::result<void> append_range(Args&&... input_args) {
        return webcpp::intrusive::append_range(*this, std::forward<Args>(input_args)...);
    }

    /**
     Appends a leaf and records every parent completed by its insertion.

     If the old count ends in k one bits, the operation needs exactly k + 1 free slots. The first
     stores the leaf and the remaining k store parents in ascending height order. The existing peak
     is the left child and the running carry is the right child.

     Capacity is checked before the first write. Tentative entries occupy the unused tail. A
     failure destroys those entries and preserves the old prefix and counters. A successful append
     invalidates views. The number of combinations is logarithmic in the worst case and amortized
     constant over successive appends.

     @tparam Parent Const callable returning `boost::system::result<T>` for the parent position and
     two children.
     @param next_leaf Complete leaf commitment to move into the next free slot.
     @param node_parent Combines children in order at the parent's zero-based postorder number.
     @return Success, `error::overflow` if the new count would reach 2^63,
     `error::insufficient_capacity` for a short table, `error::invalid_state` for a missing child,
     or the first combination error.
     @pre The callback must not modify the binding or retain references to tentative entries.
    */
    template <class Parent>
        requires requires(Parent const& node_parent, T const& child_value) {
            {
                node_parent(std::uint64_t{}, child_value, child_value)
            } -> std::same_as<boost::system::result<T>>;
        }
    [[nodiscard]] boost::system::result<void> append(T next_leaf, Parent const& node_parent) {
        return trees::growth_traits<append_only, postorder_layout>::append(
            slots_.base().data_, used_, leaves_, std::move(next_leaf), node_parent);
    }
};
}  // namespace webcpp::intrusive
#endif
