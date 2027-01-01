// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_INTRUSIVE_SPARSE_HPP
#define WEBCPP_INTRUSIVE_SPARSE_HPP

#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/algorithm/sparse.hpp>
#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/trees/iterator.hpp>
#include <webcpp/intrusive/trees/operations.hpp>

#include <boost/assert.hpp>
#include <boost/intrusive/options.hpp>
#include <boost/intrusive/pack_options.hpp>
#include <boost/system/error_code.hpp>
#include <boost/system/result.hpp>

#include <array>
#include <concepts>
#include <cstddef>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <type_traits>
#include <utility>

namespace webcpp::intrusive {

namespace detail {
/// Scratch record for a sparse descent.
template <class T, class Index>
struct sparse_frame {
    /// Pending replacement before publication.
    std::optional<T> candidate;
    /// Previous position in the traversal.
    Index previous;
    /// Right child position.
    bool right;
    /// Whether this position has a live record.
    bool occupied;
};
}  // namespace detail

/// Store one sparse node and its two child links together.
///
/// Use an array of these records with `sparse_aos`. The optional starts disengaged. A missing
/// child has a reserved index, so a valid node may still occupy slot zero. Never edit links
/// while a tree uses the array.
///
/// @tparam T Type of the commitment.
/// @tparam Index Unsigned slot index with a reserved absence value.
template <class T, detail::sparse_index Index = std::size_t>
struct sparse_slot {
    /** Disengaged outside the live tree. */
    std::optional<T> value;
    /** Left and right links, or free-list metadata while disengaged. */
    std::array<Index, 2> children{};
};

namespace detail {
/// Unique binding between an index and its external arena.
struct sparse_binding {
    /// Whether a sparse index has exclusive access to this table.
    bool bound = false;
    /// Unique binding between an index and its external arena.
    sparse_binding() = default;
    /// Unique binding between an index and its external arena.
    sparse_binding(sparse_binding const&) = delete;
    /// Assign the binding state.
    sparse_binding& operator=(sparse_binding const&) = delete;
};

/// Inspect the accessors used in the nonthrowing publication step.
struct arena_contract {
    /// Reading a slot must yield a reference into the original storage.
    template <class Store>
    static constexpr bool satisfied =
        requires(Store& user_table, Store const& const_table, std::size_t slot_index) {
            { user_table.bound } -> std::same_as<bool&>;
            { const_table.valid() } noexcept -> std::same_as<bool>;
            { const_table.capacity() } noexcept -> std::same_as<std::size_t>;
            { user_table.capacity() } noexcept -> std::same_as<std::size_t>;
            { user_table.valid() } noexcept -> std::same_as<bool>;
            {
                user_table.links(slot_index)
            } noexcept -> std::same_as<std::array<typename Store::index_type, 2>&>;
            {
                user_table.value(slot_index)
            } noexcept -> std::same_as<std::optional<typename Store::value_type>&>;
        };
};

/// Indexed paths with resolved sparse operations.
template <class T, std::size_t Depth, class Store, class Bits, class Empty, class Parent,
          class Extract>
class sparse_impl;
}  // namespace detail

/// Keep a sparse node's commitment beside its links.
///
/// Use this array-of-structures layout when records already reside together. The tree checks
/// that the slots are empty and the indices fit. The largest index value means absence,
/// leaving 65,535 addressable records with a 16-bit index.
///
/// Keep the table and adapter alive and at stable addresses. Only one tree may use the table
/// at a time. Do not bind another adapter to overlapping storage.
///
/// @tparam T Type of the commitment.
/// @tparam Index Unsigned slot index with a reserved absence value.
template <class T, detail::sparse_index Index = std::size_t>
class sparse_aos : private detail::sparse_binding {
    std::span<sparse_slot<T, Index>> slots_;
    friend struct trees::storage_traits<sparse_aos>;
    friend struct detail::arena_contract;

    [[nodiscard]] bool valid() const noexcept { return true; }

    [[nodiscard]] auto& links(std::size_t node_slot) noexcept { return slots_[node_slot].children; }

    [[nodiscard]] auto& value(std::size_t node_slot) noexcept { return slots_[node_slot].value; }

public:
    /** Stored commitment. */
    using value_type = T;
    /** Link representation. */
    using index_type = Index;

    /// Refer to one array of sparse records.
    ///
    /// Construction stores a span in constant time. Validation happens when constructing the
    /// tree. Check the tree's `status()` before editing it.
    ///
    /// @param node_slots Caller-owned array of initially empty sparse records.
    explicit sparse_aos(std::span<sparse_slot<T, Index>> node_slots) noexcept
        : slots_(node_slots) {}

    /// Read the number of physical records.
    ///
    /// Each internal branch uses a slot too. The capacity is an upper bound on the number of
    /// keys, even before allowing for shared paths.
    ///
    /// @return The number of supplied records.
    [[nodiscard]] std::size_t capacity() const noexcept { return slots_.size(); }
};

/// Keep the child links in a separate array from the values.
///
/// In this structure-of-arrays layout, position i in one column corresponds to position i in
/// the other. The columns must have equal length and disjoint storage. Leave all optionals
/// disengaged. Use the same lifetime and exclusivity rules as `sparse_aos`.
///
/// Changing the layout changes how a record is reached. It does not change the path, order of
/// siblings or commitment rules.
///
/// @tparam T Type of the commitment.
/// @tparam Index Unsigned slot index with a reserved absence value.
template <class T, detail::sparse_index Index = std::size_t>
class sparse_soa : private detail::sparse_binding {
    std::span<std::optional<T>> values_;
    std::span<std::array<Index, 2>> links_;
    friend struct trees::storage_traits<sparse_soa>;
    friend struct detail::arena_contract;

    [[nodiscard]] bool valid() const noexcept { return values_.size() == links_.size(); }

    [[nodiscard]] auto& links(std::size_t node_slot) noexcept { return links_[node_slot]; }

    [[nodiscard]] auto& value(std::size_t node_slot) noexcept { return values_[node_slot]; }

public:
    /** Stored commitment. */
    using value_type = T;
    /** Link representation. */
    using index_type = Index;

    /// Bind the value and link columns without copying them.
    ///
    /// Both arrays must outlive the adapter and every tree using it. A tree constructed with
    /// mismatched lengths reports `invalid_parameters` through `status()`.
    ///
    /// @param node_values Caller-owned array of disengaged optionals.
    /// @param node_links One pair of child indices per value slot.
    sparse_soa(std::span<std::optional<T>> node_values,
               std::span<std::array<Index, 2>> node_links) noexcept
        : values_(node_values), links_(node_links) {}

    /// Count the supplied value slots.
    ///
    /// This constant-time query does not validate the link column. Use the bound tree's
    /// `status()` to check the complete configuration.
    ///
    /// @return The number of entries in the value column.
    [[nodiscard]] std::size_t capacity() const noexcept { return values_.size(); }
};

namespace trees {
/**
 Access an arena through the checked sparse record contract.

 All writers are private to the binding. Binding validates the index budget
 and all value slots before taking exclusive access.

 @tparam T Interleaved records, separate columns or a compatible external arena.
*/
template <class T>
    requires ::webcpp::intrusive::detail::arena_contract::satisfied<T>
struct storage_traits<T> {
    /** Reserved link, outside the range of valid slots. */
    static constexpr auto absent = std::numeric_limits<typename T::index_type>::max();

private:
    template <class, std::size_t, class, class, class, class, class>
    friend class ::webcpp::intrusive::detail::sparse_impl;
    friend struct layout_traits<linked_layout>;
    friend struct materialization_traits<occupied_paths, linked_layout>;
    friend struct growth_traits<keyed_growth, linked_layout>;
    friend struct traversal_traits<occupied_paths, linked_layout>;

    // A failed bind leaves both an existing owner and caller data untouched.
    [[nodiscard]] static boost::system::error_code claim(T& node_store) noexcept {
        if (node_store.bound) {
            return error::already_linked;
        }
        if (!node_store.valid()) {
            return error::invalid_parameters;
        }
        if (node_store.capacity() > absent) {
            return error::overflow;
        }
        for (std::size_t slot_id = 0; slot_id < node_store.capacity(); ++slot_id) {
            if (node_store.value(slot_id)) {
                return error::invalid_state;
            }
        }
        node_store.bound = true;
        return {};
    }

    static void release(T& node_store) noexcept { node_store.bound = false; }

    [[nodiscard]] static auto& value(T& node_store, std::size_t slot_id) noexcept {
        return node_store.value(slot_id);
    }

    [[nodiscard]] static auto& links(T& node_store, std::size_t slot_id) noexcept {
        return node_store.links(slot_id);
    }
};

/** Follow an explicit link only for a materialized prefix. */
template <>
struct layout_traits<linked_layout> {
private:
    template <class, std::size_t, class, class, class, class, class>
    friend class ::webcpp::intrusive::detail::sparse_impl;

    template <class Store>
    [[nodiscard]] static auto child(Store& node_store, Store::index_type node_id,
                                    bool right_child) noexcept {
        using records = storage_traits<Store>;
        return node_id == records::absent ? records::absent
                                          : records::links(node_store, node_id)[right_child];
    }
};

/** Reuse a released slot before extending the high-water mark. */
template <>
struct growth_traits<keyed_growth, linked_layout> {
private:
    friend struct materialization_traits<occupied_paths, linked_layout>;

    // Capacity and all callbacks have already been checked when publication begins.
    template <class Tree>
    [[nodiscard]] static auto acquire(Tree& tree_state) noexcept {
        using records = storage_traits<typename Tree::storage_type>;
        auto node_id = tree_state.first_free_;
        if (node_id == records::absent) {
            node_id = static_cast<Tree::index_type>(tree_state.watermark_++);
        } else {
            tree_state.first_free_ = records::links(tree_state.store_, node_id)[0];
        }
        records::links(tree_state.store_, node_id) = {records::absent, records::absent};
        ++tree_state.used_;
        return node_id;
    }
};

/** Publish a checked path from the leaf up to the reserved root. */
template <>
struct materialization_traits<occupied_paths, linked_layout> {
private:
    template <class, std::size_t, class, class, class, class, class>
    friend class ::webcpp::intrusive::detail::sparse_impl;

    template <class Tree>
    static void publish(Tree& tree_state,
                        std::span<typename Tree::frame_type> work_space) noexcept {
        using records = storage_traits<typename Tree::storage_type>;
        using growth = growth_traits<keyed_growth, linked_layout>;
        auto& node_store = tree_state.store_;
        // Reserve slot zero for constant-time range entry, even after erasures.
        if (tree_state.root_ == records::absent) {
            work_space.front().previous = growth::acquire(tree_state);
        }
        auto next_child = records::absent;
        for (std::size_t level_count = Tree::workspace_size; level_count != 0;) {
            auto& next_frame = work_space[--level_count];
            auto slot_id = next_frame.previous;
            if (next_frame.occupied) {
                if (slot_id == records::absent) {
                    slot_id = growth::acquire(tree_state);
                }
                if (level_count != Tree::depth) {
                    records::links(node_store, slot_id)[next_frame.right] = next_child;
                }
                BOOST_ASSERT(next_frame.candidate.has_value());
                records::value(node_store, slot_id).emplace(std::move(*next_frame.candidate));
                next_child = slot_id;
            } else {
                records::value(node_store, slot_id).reset();
                records::links(node_store, slot_id)[0] = tree_state.first_free_;
                tree_state.first_free_ = slot_id;
                --tree_state.used_;
            }
        }
        tree_state.root_ = next_child;
        if (next_child == records::absent) {
            tree_state.first_free_ = records::absent;
            tree_state.watermark_ = 0;
        }
    }
};

/** Distinguish holes, live prefixes and terminal values during an arena scan. */
template <>
struct traversal_traits<occupied_paths, linked_layout> {
private:
    template <class, std::size_t, class, class, class, class, class>
    friend class ::webcpp::intrusive::detail::sparse_impl;

    template <class Store>
    [[nodiscard]] static bool live(Store& node_store, std::size_t slot_index,
                                   bool leaves_only) noexcept {
        using records = storage_traits<Store>;
        if (!records::value(node_store, slot_index)) {
            return false;
        }
        if (!leaves_only) {
            return true;
        }
        auto const& child_links = records::links(node_store, slot_index);
        return child_links[0] == records::absent && child_links[1] == records::absent;
    }
};

/** Preserve child order when ascending either edge of a prefix. */
template <>
struct reduction_traits<linked_layout> {
    /**
     Apply the caller's ordered parent operation.

     @tparam Parent Checked branch callback.
     @tparam T Commitment type.
     @param node_parent Callback receiving the parent height and two children.
     @param node_height Height of the parent, starting at one.
     @param right_child Whether the edited child occupies the right edge.
     @param child_value Staged commitment on the path.
     @param other_value Existing sibling or the appropriate empty value.
     @return The parent's commitment or the callback error.
    */
    template <class Parent, class T>
    [[nodiscard]] static boost::system::result<T> parent(Parent const& node_parent,
                                                         std::size_t node_height, bool right_child,
                                                         T const& child_value,
                                                         T const& other_value) {
        return node_parent(std::move(node_height), right_child ? other_value : child_value,
                           right_child ? child_value : other_value);
    }
};
}  // namespace trees

namespace detail {
// Explicit public pack_options protocol so that every nested option can be documented.
/// Select the number of binary decisions in a sparse path.
template <std::size_t Depth>
struct sparse_depth_option {
    /// Number of binary decisions.
    static constexpr std::size_t value = Depth;

    /// Override the depth while retaining all other named options.
    template <class Base>
    struct pack : Base {
        /// Selected path length.
        static constexpr std::size_t depth = Depth;
    };
};

/// Select the external arena.
template <class Store>
struct sparse_storage_option {
    /// Extend the previously resolved options.
    template <class Base>
    struct pack : Base {
        /// Selected external arena.
        using storage_type = Store;
    };
};

/// Select the key orientation.
template <class Bits>
struct sparse_bits_option {
    /// Extend the previously resolved options.
    template <class Base>
    struct pack : Base {
        /// Selected key orientation.
        using path_type = Bits;
    };
};

/// Select the empty commitment operation.
template <class Empty>
struct sparse_empty_option {
    /// Extend the previously resolved options.
    template <class Base>
    struct pack : Base {
        /// Selected empty commitment operation.
        using empty_type = Empty;
    };
};

/// Select the ordered parent operation.
template <class Parent>
struct sparse_parent_option {
    /// Extend the previously resolved options.
    template <class Base>
    struct pack : Base {
        /// Selected ordered parent operation.
        using parent_type = Parent;
    };
};
}  // namespace detail

/** Select the number of binary decisions on each complete path.

    Depth fixes both the proof length and the number of update frames. A depth of eight
    needs eight siblings and nine scratch frames.

    @tparam Depth Positive number of edges from the root to a leaf. Defaults to 256.
*/
template <std::size_t Depth>
using sparse_depth = detail::sparse_depth_option<Depth>;

/** Select physical slot access without changing the logical key path.

    Use this option to choose between interleaved records and split columns. The adapter
    selects the index width and reserves its largest value for absence.

    @tparam Store An exclusive arena such as sparse_aos or sparse_soa for the commitment type.
*/
template <class Store>
using sparse_storage = detail::sparse_storage_option<Store>;

/** Select the key type and root-first decision function.

    Depth zero is the first decision from the root. Use the same operation for editing and
    for independent verification. The default visits low bits first within each byte.

    @tparam Bits A function object with key_type and a Boolean call taking a key and depth.
*/
template <class Bits>
using sparse_bits = detail::sparse_bits_option<Bits>;

/** Select a canonical empty commitment for each height.

    Supply this option even when most keys are present. The empty leaf is reserved for
    absence. The values at higher levels must agree with the parent rule for two empty
    children.

    @tparam Empty A function object returning a Boost.System commitment result,
        with height zero denoting the empty leaf.
*/
template <class Empty>
using sparse_empty = detail::sparse_empty_option<Empty>;

/** Select the operation that commits to an ordered pair of children.

    The first parent above the leaves has height one. Preserve the order of the children.
    Return an error when combination fails so the tree can abandon a pending edit.

    @tparam Parent A function object taking the parent height, left commitment
        and right commitment and returning a Boost.System commitment result.
*/
template <class Parent>
using sparse_parent = detail::sparse_parent_option<Parent>;

namespace detail {
/// Default options before user overrides.
template <class T>
struct sparse_defaults {
    /// Number of active levels.
    static constexpr std::size_t depth = 256;
    /// Default interleaved slot access.
    using storage_type = sparse_aos<T>;
    /// Optional override of the key orientation.
    using path_type = void;
    /// Default projection when the supplied key is already a value.
    using key_of_value = std::identity;
};
/// Select explicit key access or the default low-bit-first interpretation.
template <class Pack>
using resolved_path = std::conditional_t<std::same_as<typename Pack::path_type, void>,
                                         lsb_path<Pack::depth>, typename Pack::path_type>;
/// Callback objects are constructed by value from constructor arguments.
template <class Op>
concept sparse_operation =
    std::is_object_v<Op> && requires { sizeof(Op); } && std::constructible_from<Op, Op>;

/// Resolved sparse traversal and storage types.
template <class T, class Pack>
concept sparse_config =
    (Pack::depth > 0 && Pack::depth < std::numeric_limits<std::size_t>::max()) &&
    std::same_as<typename Pack::storage_type::value_type, T> &&
    sparse_index<typename Pack::storage_type::index_type> &&
    arena_contract::satisfied<typename Pack::storage_type> && std::copyable<T> &&
    std::is_nothrow_move_constructible_v<T> && std::equality_comparable<T> &&
    sparse_operation<typename Pack::key_of_value> && sparse_operation<typename Pack::parent_type> &&
    sparse_operation<typename Pack::empty_type> && sparse_operation<resolved_path<Pack>> &&
    sparse_empties<typename Pack::empty_type, T> &&
    sparse_combiner<typename Pack::parent_type, T> &&
    sparse_path<resolved_path<Pack>, typename resolved_path<Pack>::key_type, Pack::depth>;

// Traverse decisions exactly once. Stage every change before touching a live slot.
template <class T, std::size_t Depth, class Store, class Bits, class Empty, class Parent,
          class Extract>
class sparse_impl {
public:
    /** Commitment stored at every live position. */
    using value_type = T;
    /** Storage handle, borrowed exclusively. */
    using storage_type = Store;
    /** Index in the backing store. */
    using index_type = Store::index_type;
    /** Logical path key. */
    using key_type = Bits::key_type;
    /** One candidate entry. Supply workspace_size entries per update. */
    using frame_type = sparse_frame<T, index_type>;
    /** Number of root-first decisions. */
    static constexpr std::size_t depth = Depth;
    /** One entry for each decision and the terminal leaf. */
    static constexpr std::size_t workspace_size = Depth + 1;

private:
    using records = trees::storage_traits<Store>;
    using addresses = trees::layout_traits<linked_layout>;
    using decisions = trees::topology_traits<binary_trie>;
    using traversal = trees::traversal_traits<occupied_paths, linked_layout>;
    using retention = trees::materialization_traits<occupied_paths, linked_layout>;
    friend struct trees::growth_traits<keyed_growth, linked_layout>;
    friend struct trees::materialization_traits<occupied_paths, linked_layout>;
    static constexpr index_type absent = records::absent;
    Store& store_;
    [[no_unique_address]] Empty empty_at_;
    [[no_unique_address]] Parent combine_;
    [[no_unique_address]] Bits bit_at_;
    [[no_unique_address]] Extract key_of_;
    boost::system::error_code status_;
    std::size_t used_ = 0, watermark_ = 0, leaves_ = 0;
    index_type root_ = absent, first_free_ = absent;

    [[nodiscard]] boost::system::result<T> read(index_type node_id, std::size_t node_height) const {
        if (node_id == absent) {
            return empty_at_(std::move(node_height));
        }
        auto const& node_slot = records::value(store_, node_id);
        if (!node_slot) {
            return error::invalid_state;
        }
        return *node_slot;
    }

    [[nodiscard]] boost::system::result<void> edit(key_type const& leaf_key, T const* leaf_value,
                                                   std::span<frame_type> work_space) {
        if (status_) {
            return status_;
        }
        if (work_space.size() < workspace_size) {
            return error::insufficient_capacity;
        }
        auto node_id = root_;
        std::size_t needed_slots = 0;
        for (std::size_t node_depth = 0; node_depth < Depth; ++node_depth) {
            auto& path_step = work_space[node_depth];
            path_step.previous = node_id;
            path_step.right = decisions::right(bit_at_, leaf_key, node_depth);
            needed_slots += (node_id == absent);
            node_id = addresses::child(store_, node_id, path_step.right);
        }
        bool const had_leaf = node_id != absent;
        bool const keep_leaf = leaf_value != nullptr;
        if (!keep_leaf && !had_leaf) {
            return {};
        }
        if (keep_leaf && needed_slots + static_cast<std::size_t>(!had_leaf) > capacity() - used_) {
            return error::insufficient_capacity;
        }
        auto empty_leaf = std::as_const(empty_at_)(std::size_t{0});
        if (!empty_leaf) {
            return empty_leaf.error();
        }
        if (keep_leaf && *leaf_value == *empty_leaf) {
            return error::invalid_parameters;
        }
        auto& terminal_frame = work_space[Depth];
        terminal_frame.previous = node_id;
        terminal_frame.occupied = keep_leaf;
        terminal_frame.candidate.emplace(keep_leaf ? *leaf_value : *empty_leaf);
        for (std::size_t node_depth = Depth; node_depth != 0; --node_depth) {
            auto& parent_frame = work_space[node_depth - 1];
            auto const& child_frame = work_space[node_depth];
            auto const sibling_id =
                addresses::child(store_, parent_frame.previous, !parent_frame.right);
            parent_frame.occupied = child_frame.occupied || sibling_id != absent;
            auto sibling_value = read(sibling_id, Depth - node_depth);
            if (!sibling_value) {
                return sibling_value.error();
            }
            // The terminal leaf or the previous ascent step staged this value.
            BOOST_ASSERT(child_frame.candidate.has_value());
            auto const& child_value = *child_frame.candidate;
            auto const& other_value = *sibling_value;
            auto combined_value = trees::reduction_traits<linked_layout>::parent(
                combine_, Depth - node_depth + 1, parent_frame.right, child_value, other_value);
            if (!combined_value) {
                return combined_value.error();
            }
            parent_frame.candidate.emplace(std::move(*combined_value));
        }
        retention::publish(*this, work_space);
        if (!had_leaf) {
            ++leaves_;
        }
        if (!keep_leaf) {
            --leaves_;
        }
        return {};
    }

    /** Physical traversal must skip free slots even when a lower slot is reused. */
    struct node_access {
        /** Dereferencing never copies the commitment. */
        using reference = T const&;
        /** The binding controls the lifetime of its records. */
        sparse_impl const* owner = nullptr;

        /** One past the largest allocated record. */
        [[nodiscard]] std::size_t limit() const noexcept { return owner->watermark_; }

        /** A live optional denotes an occupied prefix. */
        [[nodiscard]] bool live(std::size_t slot_id) const noexcept {
            return traversal::live(owner->store_, slot_id, false);
        }

        /** Borrow an occupied prefix. */
        [[nodiscard]] reference read(std::size_t slot_id) const noexcept {
            auto const& live_value = records::value(owner->store_, slot_id);
            BOOST_ASSERT(live_value.has_value());
            return *live_value;
        }

        /** Identify the same traversal domain. */
        bool operator==(node_access const&) const noexcept = default;
    };

    [[nodiscard]] auto entries(bool leaves_only) const {
        return std::views::iota(std::size_t{0}, watermark_) |
               std::views::filter([this, leaves_only](std::size_t slot_index) {
                   return traversal::live(store_, slot_index, leaves_only);
               }) |
               std::views::transform([this](std::size_t slot_index) -> T const& {
                   auto const& live_value = records::value(store_, slot_index);
                   BOOST_ASSERT(live_value.has_value());
                   return *live_value;
               });
    }

public:
    /** Claim one client arena, checking every slot. Inspect status() after construction.
        An unsuccessful binding never releases another instance's entries. */
    sparse_impl(Store& node_store, Empty empty_at, Parent node_parent, Bits path_bits = {},
                Extract key_of = {})
        : store_(node_store),
          empty_at_(std::move(empty_at)),
          combine_(std::move(node_parent)),
          bit_at_(std::move(path_bits)),
          key_of_(std::move(key_of)) {
        status_ = records::claim(store_);
    }

    /** The binding is unique and immobile. */
    sparse_impl(sparse_impl const&) = delete;
    /** The binding cannot be reseated. */
    sparse_impl& operator=(sparse_impl const&) = delete;

    /** End the lifetime of committed values and return the arena to the caller. */
    ~sparse_impl() {
        if (!status_) {
            clear();
            records::release(store_);
        }
    }

    /** Binding error, if any. */
    [[nodiscard]] boost::system::result<void> status() const {
        if (status_) {
            return status_;
        }
        return {};
    }

    /** Number of materialized positions, branches included. */
    [[nodiscard]] std::size_t size() const noexcept { return used_; }

    /** Whether the tree has no occupied keys. */
    [[nodiscard]] bool empty() const noexcept { return used_ == 0; }

    /** Maximum simultaneous materialized positions in this binding. */
    [[nodiscard]] std::size_t capacity() const noexcept { return status_ ? 0 : store_.capacity(); }

    /** Count of occupied keys, independent of shared prefixes. */
    [[nodiscard]] std::size_t leaf_count() const noexcept { return leaves_; }

    /** Read-only iterator into the primary sequence. */
    using const_iterator = tree_iterator<node_access>;
    /** Mutating the binding still requires the checked editing operations. */
    using iterator = const_iterator;
    /** Reverse traversal of the same elements. */
    using const_reverse_iterator = std::reverse_iterator<const_iterator>;
    /** Read-only traversal in reverse order. */
    using reverse_iterator = const_reverse_iterator;

    /// Locate the root or the end of the sequence in constant time.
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
    [[nodiscard]] const_iterator end() const& noexcept { return {{this}, watermark_}; }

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

    /** Read-only commitments in physical order. Invalidated by mutation. */
    [[nodiscard]] auto nodes() const& { return entries(false); }

    /** A temporary must not lend its nodes. */
    [[nodiscard]] auto nodes() const&& = delete;

    /** Read-only leaf commitments in physical order. Invalidated by mutation. */
    [[nodiscard]] auto leaves() const& { return entries(true); }

    /** A temporary must not lend its leaves. */
    [[nodiscard]] auto leaves() const&& = delete;

    /** Release all slots, invalidating views. Cost is linear in the high-water mark. */
    void clear() noexcept {
        for (std::size_t slot_index = 0; slot_index < watermark_; ++slot_index) {
            records::value(store_, slot_index).reset();
        }
        root_ = first_free_ = absent;
        used_ = leaves_ = watermark_ = 0;
    }

    /** Return the cached root or its canonical empty equivalent. */
    [[nodiscard]] boost::system::result<T> root() const {
        if (status_) {
            return status_;
        }
        return read(root_, Depth);
    }

    /** Return the stored value or the canonical empty leaf in O(Depth). */
    [[nodiscard]] boost::system::result<T> at(key_type const& leaf_key) const {
        if (status_) {
            return status_;
        }
        auto node_id = root_;
        for (std::size_t node_depth = 0; node_depth < Depth && node_id != absent; ++node_depth) {
            node_id =
                addresses::child(store_, node_id, decisions::right(bit_at_, leaf_key, node_depth));
        }
        return read(node_id, 0);
    }

    /** Emit exactly Depth siblings, nearest first. True indicates membership.
        Discard partial output on operation failure. Output must not alias the arena. */
    [[nodiscard]] boost::system::result<bool> prove(key_type const& leaf_key,
                                                    std::span<T> proof_out) const {
        if (status_) {
            return status_;
        }
        if (proof_out.size() < Depth) {
            return error::insufficient_capacity;
        }
        if (proof_out.size() != Depth) {
            return error::invalid_parameters;
        }
        auto node_id = root_;
        for (std::size_t node_depth = 0; node_depth < Depth; ++node_depth) {
            bool const take_right = decisions::right(bit_at_, leaf_key, node_depth);
            auto const node_height = Depth - 1 - node_depth;
            auto sibling_value = read(addresses::child(store_, node_id, !take_right), node_height);
            if (!sibling_value) {
                return sibling_value.error();
            }
            proof_out[node_height] = std::move(*sibling_value);
            node_id = addresses::child(store_, node_id, take_right);
        }
        return node_id != absent;
    }

    /** Publish one nonempty leaf atomically in O(Depth). Scratch must be exclusive
        and disjoint from inputs and storage. Failure may change scratch only. */
    [[nodiscard]] boost::system::result<void> insert_or_assign(key_type const& leaf_key,
                                                               T const& leaf_value,
                                                               std::span<frame_type> work_space) {
        return edit(leaf_key, std::addressof(leaf_value), work_space);
    }

    /** Extract a key and a commitment from a client record and publish as above. */
    template <class Record, class Projection>
        requires std::invocable<Extract const&, Record const&> &&
                 std::invocable<Projection&, Record const&> &&
                 std::convertible_to<std::invoke_result_t<Extract const&, Record const&>,
                                     key_type> &&
                 std::convertible_to<std::invoke_result_t<Projection&, Record const&>, T>
    [[nodiscard]] boost::system::result<void> insert_or_assign(Record const& input_record,
                                                               Projection project_value,
                                                               std::span<frame_type> work_space) {
        return insert_or_assign(std::invoke(std::as_const(key_of_), input_record),
                                std::invoke(project_value, input_record), work_space);
    }

    /** Remove a key and its unshared prefixes. Erasing an absent key succeeds.
        An error leaves the live tree unchanged. */
    [[nodiscard]] boost::system::result<void> erase(key_type const& leaf_key,
                                                    std::span<frame_type> work_space) {
        return edit(leaf_key, nullptr, work_space);
    }
};
}  // namespace detail

/// Resolve the implementation of a sparse tree at compile time.
///
/// Use `sparse_tree` in ordinary code. Use this metafunction to name the resolved type in
/// generic code. Supply `sparse_empty` and `sparse_parent`. If the operations or storage are
/// incompatible, no nested `type` is available.
///
/// @tparam T Type of the commitment.
/// @tparam Options Boost.Intrusive options resolved from left to right.
template <class T, class... Options>
struct make_sparse_tree {};

/// Resolve a complete compatible sparse configuration to its canonical implementation.
///
/// @tparam T Type of the commitment.
/// @tparam Options Named options for access, key extraction, depth and combination.

template <class T, class... Options>
    requires detail::sparse_config<
        T, typename boost::intrusive::pack_options<detail::sparse_defaults<T>, Options...>::type>
struct make_sparse_tree<T, Options...> {
private:
    using settings = boost::intrusive::pack_options<detail::sparse_defaults<T>, Options...>::type;

public:
    /// Canonical type.
    ///
    /// Incompatible final settings fail at this alias.
    using type =
        detail::sparse_impl<T, settings::depth, typename settings::storage_type,
                            detail::resolved_path<settings>, typename settings::empty_type,
                            typename settings::parent_type, typename settings::key_of_value>;
};

/// Keep commitments only on paths to occupied keys.
///
/// A bit of the key selects a child at each level. Keys that start with the same decisions
/// share ancestors. Missing branches use a canonical empty value for their height. The default
/// path reads the low bit of the first byte first and makes 256 decisions.
///
/// Construct from a storage adapter and the empty and parent operations. Check `status()`
/// before use. The binding is exclusive and immobile. The supplied storage and adapter must
/// outlive it. Destruction clears the records and releases the binding.
///
/// Use `insert_or_assign` or `erase` with a disjoint array of `workspace_size` frames. A
/// failed edit leaves the published tree unchanged. Read a commitment with `at` or `root`. To
/// distinguish membership, call `prove` with exactly `depth` sibling slots. A successful
/// result containing false reports an absent key.
///
/// @tparam T Type of the commitment.
/// @tparam Options Boost.Intrusive options resolved from left to right.
template <class T, class... Options>
using sparse_tree = make_sparse_tree<T, Options...>::type;

}  // namespace webcpp::intrusive
#endif
