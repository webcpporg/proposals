// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_INTRUSIVE_SNAPSHOT_HPP
#define WEBCPP_INTRUSIVE_SNAPSHOT_HPP

#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/error.hpp>

#include <boost/assert.hpp>
#include <boost/system/result.hpp>

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <type_traits>
#include <utility>

namespace webcpp::intrusive {

/// Reserve storage for one immutable leaf or branch.
///
/// Default-initialize a table of these slots and keep it in place for the pool's lifetime. The
/// pool constructs a commitment only when publishing a node. The commitment type need not have
/// a default constructor.
///
/// @tparam T Type of the commitment.
template <class T>
class snapshot_slot {
    template <class>
    friend class snapshot_pool;
    std::optional<T> value_;
    std::size_t left_ = 0;
    std::size_t right_ = 0;
    std::size_t next_ = 0;
    std::uint64_t generation_ = 0;
    unsigned height_ = 0;
    bool marked_ = false;

    // Only a validated identity or an edge from a live branch can reach this slot.
    [[nodiscard]] T const& commitment() const noexcept {
        BOOST_ASSERT(value_.has_value());
        return *value_;
    }
};

namespace detail {
/// Check physical space and the lifetime supply of distinct slot generations.
[[nodiscard]] constexpr std::optional<error> reservation_error(std::size_t requested,
                                                               std::size_t available,
                                                               std::uint64_t generation) noexcept {
    if (requested > available) {
        return error::insufficient_capacity;
    }
    if (requested > std::numeric_limits<std::uint64_t>::max() - generation) {
        return error::overflow;
    }
    return {};
}

/// Ordered operation for a new snapshot branch.
template <class Parent, class T>
concept snapshot_combiner = requires(Parent const& node_parent, T const& node_value) {
    { node_parent(node_value, node_value) } -> std::same_as<boost::system::result<T>>;
};
}  // namespace detail

/// Keep several versions of a perfect binary tree in one fixed pool.
///
/// Build the first root with `leaf` and `join`. Call `replace` to create a new root while
/// readers keep the previous one. The two versions share untouched subtrees. A change in a
/// four-leaf tree therefore costs three new slots, one for the leaf and two for its ancestors.
///
/// Copying a root identity does not protect it from reclamation. Pass every root you still
/// need to `collect`. Keep the pool and its exclusive slot array in place. Never overlap pools
/// or collect while an operation uses the pool.
///
/// @tparam T Type of the commitment.
template <class T>
class snapshot_pool {
    static_assert(std::is_nothrow_move_constructible_v<T>,
                  "Publishing the staged path requires nonthrowing commitment moves");
    using slot_type = snapshot_slot<T>;
    static constexpr std::size_t end_slot = std::numeric_limits<std::size_t>::max();
    std::span<slot_type> slots_;
    std::size_t free_head_ = end_slot;
    std::size_t live_count_ = 0;
    std::uint64_t version_ = 0;
    bool publishing_ = false;

    struct publication_guard {
        bool& active_flag;

        explicit publication_guard(bool& user_flag) noexcept : active_flag(user_flag) {
            active_flag = true;
        }

        ~publication_guard() { active_flag = false; }
    };

public:
    /** Opaque identity valid only within the lifetime of its original pool. */
    class id_type {
        friend class snapshot_pool;
        snapshot_pool const* owner_ = nullptr;
        std::size_t index_ = 0;
        std::uint64_t generation_ = 0;

        id_type(snapshot_pool const* pool_ptr, std::size_t slot_index,
                std::uint64_t slot_version) noexcept
            : owner_(pool_ptr), index_(slot_index), generation_(slot_version) {}

    public:
        /** Construct a null descriptor. */
        id_type() = default;
        /// Test whether two descriptors identify the same allocation.
        ///
        /// Reusing a slot changes its generation. Comparing descriptors does not inspect
        /// commitments or establish that either node is still live.
        ///
        /// @return True if pool, slot and generation all match.
        bool operator==(id_type const&) const = default;
    };

private:
    [[nodiscard]] id_type identity(std::size_t slot_index) const noexcept {
        return {this, slot_index, slots_[slot_index].generation_};
    }

    [[nodiscard]] bool valid(id_type node_id) const noexcept {
        return node_id.owner_ == this && node_id.index_ < slots_.size() &&
               slots_[node_id.index_].value_.has_value() &&
               slots_[node_id.index_].generation_ == node_id.generation_;
    }

    [[nodiscard]] boost::system::result<void> reserve_slots(std::size_t slot_count) const {
        if (publishing_) {
            return error::invalid_state;
        }
        if (auto const failure =
                detail::reservation_error(slot_count, slots_.size() - live_count_, version_)) {
            return *failure;
        }
        return {};
    }

    // replace constructs every row before reading it or moving it to its final slot.
    [[nodiscard]] static T& staged(std::optional<T>& staged_slot) noexcept {
        BOOST_ASSERT(staged_slot.has_value());
        return *staged_slot;
    }

    [[nodiscard]] id_type publish(T&& node_value, unsigned node_height, std::size_t left_slot,
                                  std::size_t right_slot) noexcept {
        auto const slot_index = free_head_;
        auto& new_node = slots_[slot_index];
        free_head_ = new_node.next_;
        new_node.left_ = left_slot;
        new_node.right_ = right_slot;
        new_node.height_ = node_height;
        new_node.generation_ = ++version_;
        new_node.value_.emplace(std::move(node_value));
        ++live_count_;
        return identity(slot_index);
    }

public:
    /// Initialize the free list in the caller's slot array.
    ///
    /// Supply an exclusive span of empty slots. Construction visits each slot once. Keep the
    /// array in place until the pool has destroyed its last commitment.
    ///
    /// @param node_slots Exclusive array of empty records.
    explicit snapshot_pool(std::span<slot_type> node_slots) noexcept : slots_(node_slots) {
        for (std::size_t slot_count = slots_.size(); slot_count != 0;) {
            --slot_count;
            slots_[slot_count].next_ = free_head_;
            free_head_ = slot_count;
        }
    }

    /** Identities may not be copied to a second pool. */
    snapshot_pool(snapshot_pool const&) = delete;
    /** Keep the binding stable. */
    snapshot_pool& operator=(snapshot_pool const&) = delete;

    /** Destroy the remaining commitments without releasing caller storage. */
    ~snapshot_pool() {
        for (auto& node_slot : slots_) {
            node_slot.value_.reset();
        }
    }

    /// Count allocated nodes in all versions.
    ///
    /// A shared subtree counts once. Dropping the last copy of an identity does not free its
    /// slot. Reclaim unreachable nodes with `collect`.
    ///
    /// @return The occupied slot count in constant time.
    [[nodiscard]] std::size_t size() const noexcept { return live_count_; }

    /// Read the fixed limit on simultaneously allocated nodes.
    ///
    /// Subtract `size()` to budget a new path. Collect unreachable nodes before an update if
    /// the remaining space is too small.
    ///
    /// @return The length of the bound array.
    [[nodiscard]] std::size_t capacity() const noexcept { return slots_.size(); }

    /// Borrow the immutable commitment of a live node.
    ///
    /// Keep a root reaching this node in every collection while using the reference.
    /// Reclamation or pool destruction ends the value's lifetime.
    ///
    /// @param node_id Position within the current geometry.
    /// @return A constant reference, or `stale` for an invalid or foreign identity.
    [[nodiscard]] boost::system::result<T const&> at(id_type node_id) const {
        if (!valid(node_id)) {
            return error::stale;
        }
        return slots_[node_id.index_].commitment();
    }

    /// Inspect the two children of a live branch.
    ///
    /// The identities preserve left-to-right order. Use them in this pool only. No commitment
    /// is copied.
    ///
    /// @param node_id Position within the current geometry.
    /// @return Two identities, `missing_node` for a leaf or `stale` for an invalid identity.
    [[nodiscard]] boost::system::result<std::array<id_type, 2>> children(id_type node_id) const {
        if (!valid(node_id)) {
            return error::stale;
        }
        auto const& node_slot = slots_[node_id.index_];
        if (!node_slot.height_) {
            return error::missing_node;
        }
        return std::array{identity(node_slot.left_), identity(node_slot.right_)};
    }

    /// Allocate one immutable leaf.
    ///
    /// A successful call consumes one slot in constant time. The value can serve as a one-leaf
    /// snapshot or as a child of a new branch. A full pool reports `insufficient_capacity`.
    ///
    /// @param leaf_value The leaf value.
    /// @return A new identity, or a reservation error.
    [[nodiscard]] boost::system::result<id_type> leaf(T leaf_value) {
        if (auto const checked_slots = reserve_slots(1); !checked_slots) {
            return checked_slots.error();
        }
        publication_guard const publish_scope(publishing_);
        return publish(std::move(leaf_value), 0, end_slot, end_slot);
    }

    /// Join two live roots of equal height into a larger tree.
    ///
    /// The callback receives the left commitment first. Success consumes one slot and
    /// preserves both children. A failed callback publishes nothing. Nested publication and
    /// collection are rejected during the callback.
    ///
    /// Foreign or expired identities produce `stale`. Unequal heights produce
    /// `invalid_parameters`. A parent above height 63 produces `depth_exceeded`.
    ///
    /// @tparam Parent Function combining ordered child commitments.
    /// @param left_id Left subtree in this pool.
    /// @param right_id Right subtree in this pool.
    /// @param node_parent Ordered parent operation for two children.
    /// @return The new parent identity, or the first validation, capacity or callback error.
    template <class Parent>
        requires detail::snapshot_combiner<Parent, T>
    [[nodiscard]] boost::system::result<id_type> join(id_type left_id, id_type right_id,
                                                      Parent const& node_parent) {
        if (!valid(left_id) || !valid(right_id)) {
            return error::stale;
        }
        auto const& left_node = slots_[left_id.index_];
        auto const& right_node = slots_[right_id.index_];
        if (left_node.height_ != right_node.height_) {
            return error::invalid_parameters;
        }
        if (left_node.height_ >= 63) {
            return error::depth_exceeded;
        }
        if (auto const checked_slots = reserve_slots(1); !checked_slots) {
            return checked_slots.error();
        }
        publication_guard const publish_scope(publishing_);
        auto parent_value = node_parent(left_node.commitment(), right_node.commitment());
        if (!parent_value.has_value()) {
            return parent_value.error();
        }
        return publish(std::move(*parent_value), left_node.height_ + 1, left_id.index_,
                       right_id.index_);
    }

    /// Publish a new version by copying a single path.
    ///
    /// For a root of height h, provide h plus one free slots and at least that many optional
    /// scratch values. Scratch must be disjoint from the pool and live inputs. The operation
    /// takes time proportional to the path length plus the cost of the combinations.
    ///
    /// Success preserves the original root and shares every unmodified subtree. On error the
    /// pool is unchanged and scratch may contain partial results.
    ///
    /// @tparam Parent Function combining ordered child commitments.
    /// @param root_id The root id.
    /// @param leaf_index Zero-based leaf ordinal.
    /// @param new_value The new value.
    /// @param work_space Exclusive scratch space for this operation.
    /// @param node_parent Ordered parent operation for two children.
    /// @return A new root identity, or the first validation, capacity or callback error.
    template <class Parent>
        requires detail::snapshot_combiner<Parent, T>
    [[nodiscard]] boost::system::result<id_type> replace(id_type root_id, std::uint64_t leaf_index,
                                                         T new_value,
                                                         std::span<std::optional<T>> work_space,
                                                         Parent const& node_parent) {
        if (!valid(root_id)) {
            return error::stale;
        }
        auto const tree_height = slots_[root_id.index_].height_;
        if (leaf_index >= (std::uint64_t{1} << tree_height)) {
            return error::invalid_parameters;
        }
        if (work_space.size() <= tree_height) {
            return error::insufficient_capacity;
        }
        if (auto const checked_slots = reserve_slots(tree_height + 1); !checked_slots) {
            return checked_slots.error();
        }
        publication_guard const publish_scope(publishing_);
        std::array<std::size_t, 63> sibling_slots{};
        auto path_slot = root_id.index_;
        for (auto row_index = tree_height; row_index != 0;) {
            --row_index;
            auto const& path_node = slots_[path_slot];
            bool const take_right = ((leaf_index >> row_index) & 1u) != 0;
            sibling_slots[row_index] = take_right ? path_node.left_ : path_node.right_;
            path_slot = take_right ? path_node.right_ : path_node.left_;
        }
        work_space.front().emplace(std::move(new_value));
        for (unsigned row_index = 0; row_index < tree_height; ++row_index) {
            auto const& path_value = staged(work_space[row_index]);
            auto const& other_value = slots_[sibling_slots[row_index]].commitment();
            bool const take_right = ((leaf_index >> row_index) & 1u) != 0;
            auto parent_value = node_parent(take_right ? other_value : path_value,
                                            take_right ? path_value : other_value);
            if (!parent_value.has_value()) {
                return parent_value.error();
            }
            work_space[row_index + 1].emplace(std::move(*parent_value));
        }
        // Each row was staged above. No fallible work remains after the first publish.
        auto fresh_id = publish(std::move(staged(work_space.front())), 0, end_slot, end_slot);
        for (unsigned row_index = 0; row_index < tree_height; ++row_index) {
            auto const other_slot = sibling_slots[row_index];
            bool const take_right = ((leaf_index >> row_index) & 1u) != 0;
            fresh_id = publish(std::move(staged(work_space[row_index + 1])), row_index + 1,
                               take_right ? other_slot : fresh_id.index_,
                               take_right ? fresh_id.index_ : other_slot);
        }
        return fresh_id;
    }

    /// Compare versions by walking only their unshared paths.
    ///
    /// Equal identities skip an entire subtree. The visitor receives differing leaves in
    /// increasing ordinal order. Work is proportional to visited position pairs. Shared nodes
    /// may appear at exponentially many positions in unrelated trees.
    ///
    /// The visitor may add versions, but must keep the compared nodes live and immutable. Do
    /// not collect during the walk.
    ///
    /// @tparam Sink Callback receiving the leaf index and both commitments.
    /// @param first_root The first root.
    /// @param second_root The second root.
    /// @param emit_change Visitor receiving a changed leaf and its previous and current values.
    /// @return The number of examined position pairs, or the first error.
    template <class Sink>
        requires std::equality_comparable<T> && requires(Sink& emit_change, T const& leaf_value) {
            {
                emit_change(std::uint64_t{}, leaf_value, leaf_value)
            } -> std::same_as<boost::system::result<void>>;
        }
    [[nodiscard]] boost::system::result<std::uint64_t> diff(id_type first_root, id_type second_root,
                                                            Sink&& emit_change) const {
        if (!valid(first_root) || !valid(second_root)) {
            return error::stale;
        }
        if (slots_[first_root.index_].height_ != slots_[second_root.index_].height_) {
            return error::invalid_parameters;
        }

        struct comparison {
            std::size_t first_slot;
            std::size_t second_slot;
            std::uint64_t offset;
        };

        std::array<comparison, 64> pending_pairs{};
        pending_pairs[0] = {first_root.index_, second_root.index_, 0};
        std::size_t pair_count = 1;
        std::uint64_t visited_count = 0;
        while (pair_count) {
            auto const next_pair = pending_pairs[--pair_count];
            ++visited_count;
            if (next_pair.first_slot == next_pair.second_slot) {
                continue;
            }
            auto const& first_node = slots_[next_pair.first_slot];
            auto const& second_node = slots_[next_pair.second_slot];
            if (first_node.height_ == 0) {
                if (first_node.commitment() != second_node.commitment()) {
                    auto const emit_result =
                        emit_change(std::uint64_t{next_pair.offset}, first_node.commitment(),
                                    second_node.commitment());
                    if (!emit_result) {
                        return emit_result.error();
                    }
                }
            } else {
                pending_pairs[pair_count++] = {
                    first_node.right_,
                    second_node.right_,
                    (next_pair.offset * 2) + 1,
                };
                pending_pairs[pair_count++] = {
                    first_node.left_,
                    second_node.left_,
                    next_pair.offset * 2,
                };
            }
        }
        return visited_count;
    }

    /// Reclaim every slot unreachable from the supplied roots.
    ///
    /// Pass all roots to keep, including older versions still in use. An empty span releases
    /// every node. A stale identity stops collection before marking. New allocations cannot
    /// revive a reclaimed identity.
    ///
    /// The work is linear in pool capacity plus the number of supplied roots. References into
    /// reclaimed nodes expire immediately.
    ///
    /// @param live_roots The live roots.
    /// @return The number of freed slots, or an error before reclamation.
    [[nodiscard]] boost::system::result<std::size_t> collect(std::span<id_type const> live_roots) {
        if (publishing_) {
            return error::invalid_state;
        }
        publication_guard const publish_scope(publishing_);
        for (auto const root_id : live_roots) {
            if (!valid(root_id)) {
                return error::stale;
            }
        }
        auto next_slot = end_slot;
        auto const mark_slot = [&](std::size_t slot_index) {
            auto& node_slot = slots_[slot_index];
            if (node_slot.marked_) {
                return;
            }
            node_slot.marked_ = true;
            node_slot.next_ = next_slot;
            next_slot = slot_index;
        };
        for (auto const root_id : live_roots) {
            mark_slot(root_id.index_);
        }
        while (next_slot != end_slot) {
            auto const& node_slot = slots_[next_slot];
            next_slot = node_slot.next_;
            if (node_slot.height_) {
                mark_slot(node_slot.left_);
                mark_slot(node_slot.right_);
            }
        }
        auto const prior_count = live_count_;
        for (std::size_t slot_index = 0; slot_index < slots_.size(); ++slot_index) {
            auto& node_slot = slots_[slot_index];
            if (!node_slot.value_.has_value()) {
                continue;
            }
            if (std::exchange(node_slot.marked_, false)) {
                continue;
            }
            node_slot.value_.reset();
            node_slot.next_ = free_head_;
            free_head_ = slot_index;
            --live_count_;
        }
        return prior_count - live_count_;
    }
};
}  // namespace webcpp::intrusive
#endif
