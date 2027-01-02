// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Incremental ordered commitments in an external indexed table. */
#ifndef WEBCPP_INTRUSIVE_DENSE_HPP
#define WEBCPP_INTRUSIVE_DENSE_HPP
#include <webcpp/intrusive/config.hpp>

#include <array>
#include <bit>
#include <boost/assert.hpp>
#include <boost/system/result.hpp>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <type_traits>
#include <utility>
#include <webcpp/intrusive/algorithm/diff.hpp>
#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/geometry.hpp>
#include <webcpp/intrusive/trees/iterator.hpp>
#include <webcpp/intrusive/trees/operations.hpp>

namespace webcpp::intrusive {
/// Choose how a dense tree maps node positions to storage.
///
/// The same leaf has the same public position in both layouts. In a four-leaf tree the root
/// has position 3. Its array index is 3 in `inorder` and 0 in `heap`. Use `index_of` when
/// inspecting the backing table.
enum class layout {
    inorder,  ///< Store nodes by in-order position.
    heap,     ///< Store nodes by level, left to right.
};

/// Store one commitment and its recomputation state.
///
/// An empty optional marks an uninitialized record. A dirty record may still hold an old
/// value. Read through `dense_view::find` to avoid using that value after an edit. Keep the
/// table at a stable address while any handle refers to it.
///
/// @tparam T Type of the commitment.
template <class T>
struct dense_slot {
    std::optional<T> value;  ///< Cached commitment, if materialized.
    bool dirty = false;      ///< An input to this commitment changed.
};

/**
 Borrow a contiguous range of interleaved commitments and dirty flags.

 A binding clears only the prefix it needs. Keep the memory stable and
 exclusive to the writer while views or iterators can still read it.

 @tparam T Commitment stored in each engaged record.
*/
template <class T>
struct dense_aos {
    /** One optional and one dirty flag per physical slot. */
    std::span<dense_slot<T>> records{};
};

/**
 Borrow the two columns of a dense commitment table.

 The two spans must have the same length and must be disjoint. A real
 array of bool supplies addressable flags. A packed bit vector does not.
 Both arrays must remain alive and stable for the binding and its readers.

 @tparam T Commitment stored in each engaged value.
*/
template <class T>
struct dense_soa {
    /** Commitments by physical slot. */
    std::span<std::optional<T>> values{};
    /** Dirty flags indexed in the same order as the values. */
    std::span<bool> dirty_flags{};
};

namespace detail {
/** A record can occupy different arrays without copying its commitment. */
template <class T>
struct dense_reference {
    /** Slot lifetime belongs to this optional. */
    std::optional<T>& value;
    /** Set when the stored value is stale. */
    bool& dirty;
};

/** The runtime spelling is reserved for the original dense binding. */
template <class Order>
concept dense_order = std::same_as<Order, void> || std::same_as<Order, inorder_layout> ||
                      std::same_as<Order, heap_layout>;

/** Only matching dense records or matching dense columns can back a binding. */
template <class Store, class T>
concept dense_store = std::same_as<Store, dense_aos<T>> || std::same_as<Store, dense_soa<T>>;
}  // namespace detail

namespace trees {
/** Use in-order positions directly as record offsets. */
template <>
struct layout_traits<inorder_layout> {
    /**
     Locate a logical position in constant time.

     @param tree_shape Enclosing perfect tree, including padding.
     @param node_id Logical in-order position.
     @return The same offset, or an empty optional outside the table.
    */
    [[nodiscard]] static constexpr std::optional<std::size_t> index_of(
        perfect_tree tree_shape, std::size_t node_id) noexcept {
        if (!tree_shape.contains(node_id)) {
            return {};
        }
        return node_id;
    }

    /**
     Recover the logical position for an offset.

     @param tree_shape Enclosing perfect tree, including padding.
     @param slot_id Physical offset.
     @return The same position, or an empty optional outside the table.
    */
    [[nodiscard]] static constexpr std::optional<std::size_t> position_of(
        perfect_tree tree_shape, std::size_t slot_id) noexcept {
        return index_of(tree_shape, slot_id);
    }
};

/** Group the records of each row from the root down. */
template <>
struct layout_traits<heap_layout> {
    /**
     Locate a position in its row in constant time.

     The root has offset zero. The children of offset k have offsets
     2k + 1 and 2k + 2 in the enclosing perfect tree.

     @param tree_shape Enclosing perfect tree, including padding.
     @param node_id Logical in-order position.
     @return A zero-based offset, or an empty optional outside the table.
    */
    [[nodiscard]] static constexpr std::optional<std::size_t> index_of(
        perfect_tree tree_shape, std::size_t node_id) noexcept {
        auto const node_depth = tree_shape.depth(node_id);
        if (!node_depth) {
            return {};
        }
        return (std::size_t{1} << *node_depth) - 1 +
               ((node_id >> static_cast<unsigned>(std::countr_one(node_id))) / 2);
    }

    /**
     Translate an offset in a row to its logical position.

     @param tree_shape Enclosing perfect tree, including padding.
     @param slot_id Physical offset.
     @return An in-order position, or an empty optional outside the table.
    */
    [[nodiscard]] static constexpr std::optional<std::size_t> position_of(
        perfect_tree tree_shape, std::size_t slot_id) noexcept {
        if (slot_id >= tree_shape.size()) {
            return {};
        }
        auto const row_width = std::bit_floor(slot_id + 1);
        auto const node_scale = tree_shape.leaf_count() / row_width;
        return ((((slot_id + 1 - row_width) * 2) + 1) * node_scale) - 1;
    }
};

/**
 Access commitments and dirty flags in a single array.

 @tparam T Stored commitment.
*/
template <class T>
struct storage_traits<dense_aos<T>> {
    /**
     Count available records.

     @param node_store Borrowed array.
     @return The array length.
    */
    [[nodiscard]] static constexpr std::size_t capacity(dense_aos<T> node_store) noexcept {
        return node_store.records.size();
    }

    /**
     Borrow both fields of a checked offset.

     @param node_store Borrowed array.
     @param slot_id Physical offset within the array.
     @pre The offset is less than the capacity.
     @return References valid while the underlying record lives.
    */
    [[nodiscard]] static constexpr intrusive::detail::dense_reference<T> slot(
        dense_aos<T> node_store, std::size_t slot_id) noexcept {
        auto& node_slot = node_store.records[slot_id];
        return {node_slot.value, node_slot.dirty};
    }
};

/**
 Access commitments and dirty flags in separate columns.

 @tparam T Stored commitment.
*/
template <class T>
struct storage_traits<dense_soa<T>> {
    /**
     Count available records after checking column lengths.

     @param node_store Borrowed columns.
     @return The common column length, or zero for mismatched columns.
    */
    [[nodiscard]] static constexpr std::size_t capacity(dense_soa<T> node_store) noexcept {
        return node_store.values.size() == node_store.dirty_flags.size() ? node_store.values.size()
                                                                         : 0;
    }

    /**
     Borrow both fields of a checked offset.

     @param node_store Borrowed columns.
     @param slot_id Physical offset within both columns.
     @pre The offset is less than the capacity.
     @return References valid while both underlying arrays live.
    */
    [[nodiscard]] static constexpr intrusive::detail::dense_reference<T> slot(
        dense_soa<T> node_store, std::size_t slot_id) noexcept {
        return {node_store.values[slot_id], node_store.dirty_flags[slot_id]};
    }
};

/**
 Retain the available value and the dirty state independently.

 @tparam Order Dense indexing rule.
*/
template <intrusive::detail::dense_order Order>
struct materialization_traits<all_nodes, Order> {
    /**
     Read a cached commitment if it is current.

     @tparam T Stored commitment.
     @param node_slot Borrowed value and dirty flag.
     @return A read-only pointer, or null for a stale or missing value.
    */
    template <class T>
    [[nodiscard]] static constexpr T const* read(
        intrusive::detail::dense_reference<T> node_slot) noexcept {
        if (node_slot.dirty || !node_slot.value.has_value()) {
            return nullptr;
        }
        return std::addressof(*node_slot.value);
    }

    /**
     Mark a value current after successful construction.

     @tparam T Stored commitment.
     @param node_slot Borrowed value and dirty flag.
     @param next_value Commitment to move into the optional.
    */
    template <class T>
    static constexpr void publish(
        intrusive::detail::dense_reference<T> node_slot,
        T&& next_value) noexcept(std::is_nothrow_move_constructible_v<T>) {
        node_slot.value.emplace(std::forward<T>(next_value));
        node_slot.dirty = false;
    }

    /**
     Release the bound prefix, leaving any spare slots unchanged.

     @tparam Store Borrowed records or columns.
     @param node_store Backing table.
     @param slot_count Number of physical slots to reset.
     @pre The prefix fits in the storage.
    */
    template <class Store>
    static constexpr void clear(Store node_store, std::size_t slot_count) noexcept {
        for (std::size_t slot_id = 0; slot_id < slot_count; ++slot_id) {
            auto node_slot = storage_traits<Store>::slot(node_store, slot_id);
            node_slot.value.reset();
            node_slot.dirty = false;
        }
    }
};

/**
 Visit logical positions independently of record placement.

 @tparam Order Dense indexing rule.
*/
template <intrusive::detail::dense_order Order>
struct traversal_traits<all_nodes, Order> {
    /**
     Test whether a node's leftmost leaf is real.

     @param tree_shape Enclosing perfect tree.
     @param leaf_count Real input extent.
     @param node_id Logical position.
     @return True for a node spanning at least one real leaf.
    */
    [[nodiscard]] static constexpr bool contains(perfect_tree tree_shape, std::size_t leaf_count,
                                                 std::size_t node_id) noexcept {
        if (!tree_shape.contains(node_id)) {
            return false;
        }
        auto const node_height = static_cast<unsigned>(std::countr_one(node_id));
        return (node_id >> node_height) / 2 * (std::size_t{1} << node_height) < leaf_count;
    }

    /**
     Count the nonempty prefixes of all rows in constant time.

     @param leaf_count Real input extent.
     @pre The positive extent has a representable enclosing perfect tree.
     @return The number of logical positions.
    */
    [[nodiscard]] static constexpr std::size_t size(std::size_t leaf_count) noexcept {
        // Each row has 1 + ((n - 1) >> height) real positions. The sum of
        // all shifts of x is 2*x - popcount(x).
        auto const last_leaf = leaf_count - 1;
        return leaf_count + last_leaf +
               static_cast<std::size_t>(std::bit_width(last_leaf) - std::popcount(last_leaf));
    }

    /**
     Enumerate each row without its padded suffix.

     @param tree_shape Enclosing perfect tree.
     @param leaf_count Real input extent.
     @pre The real extent is positive and fits the valid shape.
     @return A self-contained lazy range of rows starting at the root.
    */
    [[nodiscard]] static constexpr auto levels(perfect_tree tree_shape,
                                               std::size_t leaf_count) noexcept {
        return std::views::iota(std::size_t{},
                                static_cast<std::size_t>(std::bit_width(tree_shape.leaf_count()))) |
               std::views::transform([tree_shape, leaf_count](std::size_t row_id) {
                   auto const node_scale = tree_shape.leaf_count() >> row_id;
                   return std::views::iota(std::size_t{}, ((leaf_count - 1) / node_scale) + 1) |
                          std::views::transform([node_scale](std::size_t row_index) {
                              return (((2 * row_index) + 1) * node_scale) - 1;
                          });
               });
    }
};

/**
 Change an ordinal without adding or removing positions.

 @tparam Order Dense indexing rule.
*/
template <intrusive::detail::dense_order Order>
struct growth_traits<fixed_extent, Order> {
    /**
     Invalidate the changed path up to its first dirty ancestor.

     @tparam Access Callable returning the fields of a checked logical position.
     @tparam T Stored commitment.
     @param tree_shape Enclosing perfect tree.
     @param node_access Access to its records.
     @param leaf_id Ordinal of a real leaf or an explicit padding leaf.
     @param next_value Replacement commitment.
     @return Success, or an invalid ordinal error before any edit.
    */
    template <class Access, class T>
    [[nodiscard]] static boost::system::result<void> assign(perfect_tree tree_shape,
                                                            Access node_access, std::size_t leaf_id,
                                                            T&& next_value) {
        auto const node_id = tree_shape.leaf(leaf_id);
        if (!node_id) {
            return error::invalid_parameters;
        }
        for (auto const path_pair : tree_shape.path_steps(*node_id)) {
            auto parent_slot = node_access(path_pair.parent);
            if (parent_slot.dirty) {
                break;
            }
            parent_slot.dirty = true;
        }
        materialization_traits<all_nodes, Order>::publish(node_access(*node_id),
                                                          std::forward<T>(next_value));
        return {};
    }
};

/**
 Refresh cached parents in postorder with at most one frame per level.

 @tparam Order Dense indexing rule.
*/
template <intrusive::detail::dense_order Order>
struct reduction_traits<Order> {
    /**
     Publish a parent only after both children and the ordered combination succeed.

     @tparam Access Callable returning the fields of a checked logical position.
     @tparam Parent Checked ordered combination.
     @param tree_shape Enclosing perfect tree.
     @param node_access Access to its records.
     @param parent_hash Callback receiving a logical position and two child values.
     @pre The shape and all its record offsets are valid. Keep the slots stable throughout
        the walk. Only this operation may modify their values or flags during the walk.
     @return Success, a missing node error or the callback's error.
    */
    template <class Access, class Parent>
    [[nodiscard]] static boost::system::result<void> recompute_dirty(perfect_tree tree_shape,
                                                                     Access node_access,
                                                                     Parent& parent_hash) {
        using retained = materialization_traits<all_nodes, Order>;
        auto node_id = tree_shape.root();
        auto const root_slot = node_access(node_id);
        if (!root_slot.dirty) {
            return root_slot.value ? boost::system::result<void>{} : error::missing_node;
        }
        using slot_type = std::remove_cv_t<decltype(root_slot)>;
        using optional_type = std::remove_reference_t<decltype(root_slot.value)>;

        struct frame {
            std::size_t parent_id;
            std::size_t right_id;
            optional_type* value;
            bool* dirty;
            optional_type::value_type const* left;
        };

        // A valid shape has at most digits - 1 internal levels. Only dirty parents
        // need frames. Each push initializes the full frame before the first read.
        std::array<frame, std::numeric_limits<std::size_t>::digits - 1> pending{};
        std::size_t depth = 0;
        for (;;) {
            auto const node_slot = depth == 0 ? root_slot : node_access(node_id);
            if (node_slot.dirty) {
                auto const child_ids = tree_shape.children(node_id);
                if (!child_ids) {
                    return error::missing_node;
                }
                pending[depth++] = {
                    .parent_id = node_id,
                    .right_id = child_ids->right,
                    .value = std::addressof(node_slot.value),
                    .dirty = std::addressof(node_slot.dirty),
                    .left = nullptr,
                };
                node_id = child_ids->left;
                continue;
            }
            auto const* completed = retained::read(node_slot);
            if (!completed) {
                return error::missing_node;
            }
            // A completed right subtree also completes its parent. Keep climbing
            // until an unfinished right subtree or the root ends the ascent.
            while (depth != 0) {
                auto& branch = pending[depth - 1];
                if (!branch.left) {
                    branch.left = completed;
                    node_id = branch.right_id;
                    break;
                }
                auto node_value =
                    std::invoke(parent_hash, branch.parent_id, *branch.left, *completed);
                if (!node_value.has_value()) {
                    return node_value.error();
                }
                slot_type const parent_slot{*branch.value, *branch.dirty};
                retained::publish(parent_slot, std::move(*node_value));
                completed = retained::read(parent_slot);
                --depth;
            }
            if (depth == 0) {
                return {};
            }
        }
    }
};
}  // namespace trees

/// Calculate the number of records needed before binding a dense tree.
///
/// Round the positive leaf count up to a power of two P. The table needs P leaf records and P
/// minus one parent records. Three leaves need seven slots. This calculation takes constant
/// time and does not touch storage.
///
/// @param leaf_count Number of leaves in the requested shape.
/// @return The slot count, `invalid_parameters` for zero or `overflow` if it cannot fit.
[[nodiscard]] inline boost::system::result<std::size_t> dense_storage_size(
    std::size_t leaf_count) noexcept {
    if (leaf_count == 0u) {
        return error::invalid_parameters;
    }
    if (leaf_count > std::bit_floor(std::numeric_limits<std::size_t>::max())) {
        return error::overflow;
    }
    return perfect_tree(std::bit_ceil(leaf_count)).size();
}

/// Inspect the current commitments in a caller-owned dense table.
///
/// Obtain a view from `dense_tree::view`. A copy shares the table and observes later writes.
/// Keep the records alive and in place. For a historical root that survives edits, use a
/// separate table or a `snapshot_pool`.
///
/// Use `contains` to ask whether a position spans real input. Use `find` to ask whether a
/// value is available. Supplied padding can have a value even though it lies outside the
/// logical tree.
///
/// @tparam T Type of the commitment.
/// @tparam Order Compile-time index mapping or void for a runtime layout.
/// @tparam Store Borrowed records or columns with matching value type.
template <class T, class Order = void, class Store = dense_aos<T>>
class dense_view {
    static_assert(detail::dense_order<Order> && detail::dense_store<Store, T>);
    using access = trees::storage_traits<Store>;
    using retained = trees::materialization_traits<all_nodes, Order>;
    using traversal = trees::traversal_traits<all_nodes, Order>;

    // The writer and its read-only base share one immutable binding.
    Store const slots;
    perfect_tree shape_;
    std::size_t leaves_;

    /** Static maps carry no runtime order tag. */
    struct static_order {
        /** The selection was already checked at binding. */
        explicit constexpr static_order(layout /*unused*/) noexcept {}
    };

    [[no_unique_address]] std::conditional_t<std::is_void_v<Order>, layout, static_order> order_;
    std::uint64_t domain_;
    template <class, class, class>
    friend class dense_tree;

    /** Logical in-order positions exclude subtrees containing only padding. */
    struct position_access {
        /** Return a position by value. */
        using reference = std::size_t;
        /** Geometry and the number of real inputs belong to the view. */
        dense_view const* owner = nullptr;

        /** Size of the enclosing perfect shape. */
        [[nodiscard]] std::size_t limit() const noexcept { return owner->capacity(); }

        /** Check the real input extent independently of cached values. */
        [[nodiscard]] bool live(std::size_t node_id) const noexcept {
            return owner->contains(node_id);
        }

        /** Preserve the public logical position. */
        [[nodiscard]] reference read(std::size_t node_id) const noexcept { return node_id; }

        /** Identify a sequence by its binding. */
        bool operator==(position_access const&) const noexcept = default;
    };

    dense_view(Store node_table, std::size_t leaf_count, layout slot_order, std::uint64_t domain_id)
        : slots(node_table),
          shape_(std::bit_ceil(leaf_count)),
          leaves_(leaf_count),
          order_(slot_order),
          domain_(domain_id) {}

public:
    /** Commitment accepted by edits and borrowed through find and root. */
    using stored_type = T;
    /** A logical in-order position, including when its commitment is unavailable. */
    using value_type = position_access::reference;

    /** Read-only iterator into the primary sequence. */
    using const_iterator = detail::tree_iterator<position_access>;
    /** Mutating the binding still requires the checked editing operations. */
    using iterator = const_iterator;
    /** Count elements in the primary sequence independently of the leaf count. */
    using size_type = std::size_t;
    /** Signed distance between positions in this sequence. */
    using difference_type = std::iter_difference_t<iterator>;
    /** Dereferencing returns a position by value. */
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
    [[nodiscard]] const_iterator begin() const& noexcept { return {{this}, 0}; }

    /** A temporary cannot lend its iterator. */
    [[nodiscard]] const_iterator begin() const&& = delete;

    /// Locate the past-the-end position.
    ///
    /// Keep the binding and storage stable. Reacquire after a successful edit.
    /// @return A cursor into the primary sequence.
    [[nodiscard]] const_iterator end() const& noexcept { return {{this}, capacity()}; }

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

    /// Test whether the binding has no logical positions.
    ///
    /// @return False because a successful dense binding requires a positive extent.
    [[nodiscard]] constexpr bool empty() const noexcept { return false; }

    /// Visit the single logical root position.
    ///
    /// @return A self-contained one-element range, even when the commitment is dirty.
    [[nodiscard]] constexpr auto roots() const noexcept {
        return std::views::single(shape_.root());
    }

    /// Inspect the enclosing perfect tree.
    ///
    /// Its leaf count includes virtual leaves. Use it to navigate parent and sibling
    /// positions. Check `contains` separately when excluding padding.
    ///
    /// @return The geometry of the full table, including padding.
    [[nodiscard]] constexpr perfect_tree shape() const noexcept { return shape_; }

    /// Count the physical slots used by this binding.
    ///
    /// This constant-time query includes the padded fringe. Binding three leaves in a ten-slot
    /// array uses only seven slots.
    ///
    /// @return The length of the bound prefix.
    [[nodiscard]] constexpr std::size_t capacity() const noexcept { return shape_.size(); }

    /// Count the inputs described by the binding.
    ///
    /// This number stays fixed while values are missing or dirty. Assigning padding does not
    /// change it.
    ///
    /// @return The original leaf count passed to `bind`.
    [[nodiscard]] constexpr std::size_t leaf_count() const noexcept { return leaves_; }

    /// Read the caller's identifier for the combination rules.
    ///
    /// Use the same identifier across layouts only if all rules, versions and external context
    /// agree. A comparison cannot detect a caller reusing an identifier for incompatible
    /// rules.
    ///
    /// @return The identifier passed at binding.
    [[nodiscard]] constexpr std::uint64_t domain() const noexcept { return domain_; }

    /// Test whether a node covers any real input.
    ///
    /// A newly bound position can belong to the tree before receiving a value. For three
    /// inputs, position 5 spans the final input and padding. Position 6 covers padding alone.
    ///
    /// @param node_id Position within the current geometry.
    /// @return True for an in-bounds node with at least one real descendant leaf.
    [[nodiscard]] constexpr bool contains(std::size_t node_id) const noexcept {
        return traversal::contains(shape_, leaves_, node_id);
    }

    /// Count the positions exposed by `nodes`.
    ///
    /// For three inputs the levels contribute one, two and three positions.
    /// A missing commitment still counts. This takes constant time.
    ///
    /// @return The logical node count, excluding padding-only subtrees.
    [[nodiscard]] constexpr std::size_t size() const noexcept { return traversal::size(leaves_); }

    /// Locate an in-order position in the backing table.
    ///
    /// This mapping also covers padding. It does not check whether a value has been assigned.
    /// Pass a node position, such as twice the leaf ordinal for a leaf.
    ///
    /// @param node_id Position within the current geometry.
    /// @return The zero-based slot index, or an empty optional outside the table.
    [[nodiscard]] constexpr std::optional<std::size_t> index_of(
        std::size_t node_id) const noexcept {
        if constexpr (std::is_void_v<Order>) {
            if (order_ == layout::inorder) {
                return trees::layout_traits<inorder_layout>::index_of(shape_, node_id);
            }
            return trees::layout_traits<heap_layout>::index_of(shape_, node_id);
        } else {
            return trees::layout_traits<Order>::index_of(shape_, node_id);
        }
    }

    /// Translate an array index to an in-order position.
    ///
    /// This is the inverse of `index_of` for the whole bound prefix. Use it to interpret
    /// physical records when inspecting heap order.
    ///
    /// @param slot_id Zero-based physical index.
    /// @return The position, or an empty optional outside the bound prefix.
    [[nodiscard]] constexpr std::optional<std::size_t> position_of(
        std::size_t slot_id) const noexcept {
        if constexpr (std::is_void_v<Order>) {
            if (order_ == layout::inorder) {
                return trees::layout_traits<inorder_layout>::position_of(shape_, slot_id);
            }
            return trees::layout_traits<heap_layout>::position_of(shape_, slot_id);
        } else {
            return trees::layout_traits<Order>::position_of(shape_, slot_id);
        }
    }

    /// Borrow a current value at a node position.
    ///
    /// A lookup can succeed for a virtual leaf after `set_padding`. Reacquire the pointer
    /// after an edit. The table must outlive the read.
    ///
    /// @param node_id Position within the current geometry.
    /// @return A pointer, or null for an invalid, uninitialized or dirty position.
    [[nodiscard]] constexpr T const* find(std::size_t node_id) const noexcept {
        auto slot_id = index_of(node_id);
        if (!slot_id) {
            return nullptr;
        }
        return retained::read(access::slot(slots, *slot_id));
    }

    /// Read the root without recomputing any parents.
    ///
    /// This performs one lookup. After an edit to a tree with multiple leaves, call
    /// `recompute_dirty` before reading again. In a one-leaf tree the leaf itself is the root.
    ///
    /// @return A borrowed pointer, or null while the root is unavailable.
    [[nodiscard]] constexpr T const* root() const noexcept { return find(shape_.root()); }

    /// Visit the original leaves in input order.
    ///
    /// The range yields positions 0, 2, 4 and so on. Pass each position directly to `find`.
    /// Divide it by two for `update_leaf`.
    ///
    /// @return A lazy range of real leaf positions.
    [[nodiscard]] constexpr auto leaves() const noexcept {
        return std::views::iota(std::size_t{}, leaves_) |
               std::views::transform([](std::size_t leaf_id) { return leaf_id * 2; });
    }

    /// Walk the logical tree in order.
    ///
    /// The range filters the complete geometry and skips branches made entirely of padding. It
    /// yields positions even if their commitments have yet to be calculated.
    ///
    /// @return A lazy range in increasing node position.
    [[nodiscard]] constexpr auto nodes() const noexcept {
        return shape_.nodes() | std::views::filter([tree_view = *this](std::size_t node_id) {
                   return tree_view.contains(node_id);
               });
    }

    /// Inspect the pending work after edits.
    ///
    /// The filter checks the dirty bit across the enclosing geometry, including the padded
    /// fringe. Recreate the range after mutation. An uninitialized clean slot is not dirty.
    ///
    /// @return A lazy range of dirty positions in increasing order.
    [[nodiscard]] constexpr auto dirty_nodes() const noexcept {
        return shape_.nodes() | std::views::filter([tree_view = *this](std::size_t node_id) {
                   auto const slot_id = tree_view.index_of(node_id);
                   BOOST_ASSERT(slot_id.has_value());
                   return access::slot(tree_view.slots, *slot_id).dirty;
               });
    }

    /// Walk a tree from the root down, one row at a time.
    ///
    /// Within a row, positions increase from left to right. A tree with three real leaves
    /// produces the rows (3), (1, 5) and (0, 2, 4).
    ///
    /// @return A lazy range of ranges of logical positions.
    [[nodiscard]] constexpr auto levels() const noexcept {
        return traversal::levels(shape_, leaves_);
    }

    /// Check stored parents against their children.
    ///
    /// The callback receives the parent position, then the left and right values. The walk
    /// checks the full table, including explicit padding, in linear time. No records change.
    /// Authenticate the original inputs and the expected root separately.
    ///
    /// A mismatch returns a successful result containing false. A missing or dirty record
    /// produces `missing_node`. A callback failure retains its own error code.
    ///
    /// @tparam Parent Function combining ordered child commitments.
    /// @param parent_hash Operation computing an ordered parent commitment.
    /// @return Whether all recomputed parents match, or a read or combination error.
    template <class Parent>
    [[nodiscard]] boost::system::result<bool> validate_hashes(Parent&& parent_hash) const {
        for (auto const node_id : shape_.nodes()) {
            auto node_value = find(node_id);
            if (!node_value) {
                return error::missing_node;
            }
            if (node_id % 2) {
                auto const child_ids = shape_.children(node_id);
                BOOST_ASSERT(child_ids.has_value());
                auto const* left_value = find(child_ids->left);
                auto const* right_value = find(child_ids->right);
                if (!left_value || !right_value) {
                    return error::missing_node;
                }
                auto new_value = std::invoke(parent_hash, node_id, *left_value, *right_value);
                if (!new_value.has_value()) {
                    return new_value.error();
                }
                if (*new_value != *node_value) {
                    return false;
                }
            }
        }
        return true;
    }
};

/// Keep every node so that a leaf can change without rebuilding the tree.
///
/// Bind once to an exclusive table. Supply every real leaf with `update_leaf`, fill any
/// remaining leaves with `set_padding` and call `recompute_dirty`. Read the published value
/// through `root`. The table belongs to the caller and must remain in place for the lifetime
/// of all readers.
///
/// Batch edits before refreshing. Updating two siblings invalidates their common parent once.
/// Completed siblings survive a failed refresh, so a retry need only finish the dirty paths.
/// Use a frontier instead if earlier leaves will never change and space is limited.
///
/// @tparam T Type of the commitment.
/// @tparam Order Storage order chosen by the tree options or void for a runtime choice.
/// @tparam Store Borrowed records or columns with matching value type.
template <class T, class Order = void, class Store = dense_aos<T>>
class dense_tree : public dense_view<T, Order, Store> {
    using base_type = dense_view<T, Order, Store>;
    using access = trees::storage_traits<Store>;
    using retained = trees::materialization_traits<all_nodes, Order>;
    using updates = trees::growth_traits<fixed_extent, Order>;
    using reduction_ops = trees::reduction_traits<Order>;
    static constexpr layout selected_order =
        std::is_same_v<Order, heap_layout> ? layout::heap : layout::inorder;

    dense_tree(Store node_table, std::size_t leaf_count, layout slot_order, std::uint64_t domain_id)
        : base_type(node_table, leaf_count, slot_order, domain_id) {}

    auto writer() noexcept {
        return [this](std::size_t node_id) noexcept {
            // Only positions from the bound geometry reach this private lookup.
            auto const slot_id = this->index_of(node_id);
            BOOST_ASSERT(slot_id.has_value());
            return access::slot(this->slots, *slot_id);
        };
    }

public:
    /**
     Start a row-backed tree directly from a span of caller-owned slots.

     @param leaf_count Number of real leaves.
     @param node_table Stable and exclusive records.
     @param slot_order Mapping of logical positions to physical offsets.
     @param domain_id Application identifier for compatible commitments.
     @return The new handle, or an error without changing the records.
    */
    [[nodiscard]] static boost::system::result<dense_tree> bind(std::size_t leaf_count,
                                                                std::span<dense_slot<T>> node_table,
                                                                layout slot_order = selected_order,
                                                                std::uint64_t domain_id = 0)
        requires std::same_as<Store, dense_aos<T>>
    {
        return bind(leaf_count, dense_aos<T>{node_table}, slot_order, domain_id);
    }

    /// Start a new tree in a caller's table.
    ///
    /// Check `dense_storage_size` first. Failure leaves the table unchanged. Success clears
    /// values and dirty bits in the required prefix in linear time. Extra slots remain
    /// untouched. Use a new domain identifier if the combination rules change.
    ///
    /// @tparam Adapter Exact storage adapter selected for the tree.
    /// @param leaf_count Number of leaves in the requested shape.
    /// @param node_table Stable exclusive records, or disjoint columns of equal length.
    /// @param slot_order Mapping from logical positions to physical records.
    /// @param domain_id Application identifier for compatible commitments.
    /// @return The bound handle, or an extent or capacity error, including unequal columns.
    template <class Adapter = Store>
        requires std::same_as<Adapter, Store>
    [[nodiscard]] static boost::system::result<dense_tree> bind(std::size_t leaf_count,
                                                                Adapter node_table,
                                                                layout slot_order = selected_order,
                                                                std::uint64_t domain_id = 0) {
        if constexpr (!std::is_void_v<Order>) {
            if (slot_order != selected_order) {
                return error::invalid_parameters;
            }
        }
        auto slot_count = dense_storage_size(leaf_count);
        if (!slot_count) {
            return slot_count.error();
        }
        if (*slot_count > access::capacity(node_table)) {
            return error::insufficient_capacity;
        }
        retained::clear(node_table, *slot_count);
        return dense_tree(node_table, leaf_count, slot_order, domain_id);
    }

    /// Share the live table with a reader.
    ///
    /// Creating this handle copies only the binding. It may outlive the writer object if the
    /// caller keeps the table alive and in place. After the writer is destroyed, the caller
    /// can change individual values and flags between reads. Reacquire pointers after
    /// changes and use `validate_hashes` to check the restored table. Synchronize all access
    /// externally.
    ///
    /// @return A read-only view of the same slots.
    [[nodiscard]] base_type view() const noexcept { return static_cast<base_type const&>(*this); }

    /** Reset all commitments and dirty markers while preserving the fixed set of positions.

        The operation visits every bound slot, including padding, in linear time.
        It invalidates references to the old values. The logical extent stays positive.
    */
    void clear() noexcept { retained::clear(this->slots, this->capacity()); }

    /// Assign a real leaf by its zero-based ordinal.
    ///
    /// Mark ancestors dirty up to the first already dirty node. The edit visits at most one
    /// path and performs no parent combinations. Recompute before publishing a multi-leaf
    /// root.
    ///
    /// @param leaf_id Zero-based leaf ordinal.
    /// @param next_value The next value.
    /// @return Success after invalidation, or a position error.
    [[nodiscard]] boost::system::result<void> update_leaf(std::size_t leaf_id, T next_value) {
        if (leaf_id >= this->leaf_count()) {
            return error::invalid_parameters;
        }
        return updates::assign(this->shape(), writer(), leaf_id, std::move(next_value));
    }

    /// Supply the application value for a padded leaf.
    ///
    /// Use an ordinal from `leaf_count()` up to, but excluding, the enclosing shape's leaf
    /// count. This invalidates the corresponding ancestors just like a real edit. If padding
    /// depends on data, refresh it when that data changes.
    ///
    /// @param leaf_id Zero-based leaf ordinal.
    /// @param next_value The next value.
    /// @return Success, or an error if the ordinal is not padding.
    [[nodiscard]] boost::system::result<void> set_padding(std::size_t leaf_id, T next_value) {
        if (leaf_id < this->leaf_count() || leaf_id >= this->shape().leaf_count()) {
            return error::invalid_parameters;
        }
        return updates::assign(this->shape(), writer(), leaf_id, std::move(next_value));
    }

    /// Rebuild affected parents from the bottom up.
    ///
    /// The callback takes the parent position and both children in left-to-right order. Clean
    /// branches need only a lookup. One changed leaf in a complete table requires one
    /// combination per level. Multiple edits share their common ancestors.
    ///
    /// A missing child produces `missing_node`. A failed callback leaves the unfinished
    /// ancestors dirty and the root unavailable. Earlier successes remain readable. Correct
    /// the cause and retry. The iterative walk visits each required slot once and uses at
    /// most one fixed-size frame per internal level, bounded by the width of `std::size_t`.
    ///
    /// @tparam Parent Function combining ordered child commitments.
    /// @param parent_hash Operation computing an ordered parent commitment.
    /// @return Success after publishing the root, or the first failure.
    template <class Parent>
    [[nodiscard]] boost::system::result<void> recompute_dirty(Parent&& parent_hash) {
        return reduction_ops::recompute_dirty(this->shape(), writer(), parent_hash);
    }
};

/// Compare two dense tables even when their layouts differ.
///
/// Supply clean views of the same extent and domain. The algorithm addresses both by logical
/// position, skips equal subtrees and reports different real leaves in order. A disagreement
/// confined to padding is a conflict. Both tables must outlive the comparison.
///
/// @tparam T Type of the commitment.
/// @tparam Sink Consumer of the visited changes.
/// @param old_view Readable original commitments.
/// @param new_view Readable replacement commitments.
/// @param copy_leaf Sink for changed leaf ordinals and commitments.
/// @return The number of examined position pairs, or the first error.
template <class T, class Sink>
    requires detail::comparable_views<dense_view<T>, dense_view<T>, Sink>
[[nodiscard]] boost::system::result<std::size_t> diff(dense_view<T> old_view,
                                                      dense_view<T> new_view, Sink&& copy_leaf) {
    return diff<dense_view<T>, dense_view<T>>(old_view, new_view, std::forward<Sink>(copy_leaf));
}
}  // namespace webcpp::intrusive
#endif
