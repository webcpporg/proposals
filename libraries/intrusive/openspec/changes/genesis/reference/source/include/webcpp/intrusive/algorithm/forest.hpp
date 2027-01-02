// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_INTRUSIVE_ALGORITHM_FOREST_HPP
#define WEBCPP_INTRUSIVE_ALGORITHM_FOREST_HPP

#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/error.hpp>

#include <boost/system/result.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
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
/** Compare occupancy before values, without invoking an overload on the wrapper. */
template <class T>
[[nodiscard]] constexpr bool same_peak(std::optional<T> const& left_slot,
                                       std::optional<T> const& right_slot) {
    if (left_slot.has_value() != right_slot.has_value()) {
        return false;
    }
    return !left_slot.has_value() || *left_slot == *right_slot;
}
}  // namespace detail

/**
 Addresses a subtree by its height and horizontal offset in a binary forest.

 The leaf row has height zero. Each row starts at offset zero on the left. A node at height h and
 offset j belongs to the allocated shape when j is less than the historical leaf count shifted
 right by h. A promoted commitment can occupy a position above the leaf row.

 This coordinate is independent of the row ceiling chosen for numeric labels. Use `forest_encode`
 and `forest_decode` for a row-major label or the mountain range algorithms for a postorder number.
*/
struct forest_position {
    /** Height of the position above the original leaf row. */
    unsigned height{};
    /** Zero-based horizontal offset in the row at this height. */
    std::uint64_t offset{};
    /**
     Orders positions by increasing height and then by increasing offset.

     @return The comparison of heights, breaking ties by the left-to-right offset.
    */
    constexpr auto operator<=>(forest_position const&) const = default;
};

/**
 Decodes a row-major label in the numbering space of a complete binary tree.

 The leaf row occupies the first 2^top_row numbers. Every higher row occupies half as many numbers
 as the preceding row. For a ceiling of two, labels zero through three are leaves, four and five
 are their parents and six is the root.

 This calculation checks representability only. Check the position against the actual forest before
 using it as a claim. Decoding visits at most top_row + 1 rows and uses constant space.

 @param top_row Height of the numbering space, from zero through 63.
 @param node_label Zero-based row-major number within that space.
 @return The height and offset, or `error::invalid_parameters` for an invalid ceiling or a label
 outside the space.
*/
[[nodiscard]] inline boost::system::result<forest_position> forest_decode(
    unsigned top_row, std::uint64_t node_label) {
    if (top_row > 63) {
        return error::invalid_parameters;
    }
    auto row_size = std::uint64_t{1} << top_row;
    for (unsigned row_index = 0; row_size > 0; ++row_index, row_size >>= 1u) {
        if (node_label < row_size) {
            return forest_position{.height = row_index, .offset = node_label};
        }
        node_label -= row_size;
    }
    return error::invalid_parameters;
}

/**
 Encodes a height and offset as a zero-based row-major label.

 The ceiling must match the one used by the recipient. A local ceiling and a fixed ceiling can
 assign different labels to the same internal node. Encoding counts the rows below the position and
 uses constant space. It does not consult a snapshot or test occupancy.

 @param top_row Height of the complete numbering space, at most 63.
 @param node_address Height above the leaf row and offset within that row.
 @return The label or `error::invalid_parameters` if the ceiling, height or offset lies outside the
 representable geometry.
*/
[[nodiscard]] inline boost::system::result<std::uint64_t> forest_encode(
    unsigned top_row, forest_position node_address) {
    if (top_row > 63 || node_address.height > top_row ||
        node_address.offset >= (std::uint64_t{1} << (top_row - node_address.height))) {
        return error::invalid_parameters;
    }
    auto node_label = node_address.offset;
    for (unsigned row_index = 0; row_index < node_address.height; ++row_index) {
        node_label += std::uint64_t{1} << (top_row - row_index);
    }
    return node_label;
}

/**
 Stores the historical leaf count and the ordered roots of a binary forest.

 Each set bit in the count selects one peak height. For example, a count of thirteen selects
 heights three, two and zero in that order. Deleting a whole mountain leaves its slot disengaged
 and preserves the count. A stored all-zero commitment remains an occupied slot.

 The stump owns its count and peak values. It contains no descendants. Supplying a witness allows
 verification and updates without a database of all nodes.

 @tparam T Commitment for a present peak, including any metadata compared during verification.
*/
template <class T>
struct forest_stump {
    /**
     Number of leaves ever appended, including subsequently deleted leaves.

     Valid states have a count strictly below 2^63. Deletions never decrement this field.
    */
    std::uint64_t allocated{};
    /**
     Storage for the active root slots in descending height order.

     Only the prefix returned by `roots()` belongs to the state. Slot indices enumerate the set
     bits of the count from highest to lowest.
    */
    std::array<std::optional<T>, 64> peaks{};

    /**
     Borrows writable peak slots for restoring an authenticated snapshot.

     Set the historical count first, then fill its active slots in descending height order. This
     constant-time operation does not verify the supplied state. Reacquire the span after changing
     the count.

     @return A mutable span of `popcount(allocated)` optional commitments, including any vacant
     peaks.
     @pre Keep the stump alive and prevent concurrent mutations while writing its values.
    */
    [[nodiscard]] constexpr auto roots() & noexcept {
        return std::span(peaks).first(static_cast<std::size_t>(std::popcount(allocated)));
    }

    /**
     Borrows the active peak slots in descending height order in constant time.

     The view includes vacant peaks. It refers to this stump and can observe later changes to the
     slots. Reacquire it when the count changes.

     @return A read-only span of `popcount(allocated)` optional commitments, valid while the stump
     lives.
    */
    [[nodiscard]] constexpr auto roots() const& noexcept {
        return std::span(peaks).first(static_cast<std::size_t>(std::popcount(allocated)));
    }

    /** Prevents obtaining a span into a temporary stump. */
    [[nodiscard]] auto roots() const&& = delete;

    /**
     Compares the historical extent and the active peak slots of two stumps.

     The operation compares at most 63 slots and ignores unused backing storage.

     @param other_state Snapshot to compare with this stump.
     @return True if the counts, occupancy and values of all active slots agree.
    */
    [[nodiscard]] bool operator==(forest_stump const& other_state) const {
        return allocated == other_state.allocated &&
               std::ranges::equal(roots(), other_state.roots(), detail::same_peak<T>);
    }
};

/**
 Associates a claimed commitment with its current forest coordinate.

 Supply the position in the snapshot being proved. After deletions the same commitment can occupy a
 higher row because unary paths are contracted. The claim is a value record and does not borrow its
 source.

 @tparam T Commitment type compared with the reconstructed peak values.
*/
template <class T>
struct forest_claim {
    /** Current location of the claimed subtree in the snapshot. */
    forest_position at;
    /** Commitment asserted at this position. */
    T value;
    /**
     Compares both parts of two positioned claims.

     @return True when the positions and complete commitments match.
    */
    bool operator==(forest_claim const&) const = default;
};

/**
 Borrows positioned claims and the siblings needed to reconstruct their peaks.

 Targets may arrive in any order. The verifier sorts copies, keeping each value attached to its
 position. The sibling sequence omits nodes already disclosed by targets or derivable from them.
 Its positions follow from the targets and historical leaf count.

 A witness with both spans empty makes no claims. To prove a complete peak, the sibling span for
 that peak can be empty even when there are targets. Keep both spans live and unchanged throughout
 use.

 @tparam T Commitment shared by the claimed nodes and auxiliary siblings.
*/
template <class T>
struct forest_witness {
    /** Distinct, nonoverlapping claims at positions in the original forest. */
    std::span<forest_claim<T> const> targets{};
    /** Missing sibling commitments in ascending height and then ascending row offset. */
    std::span<T const> siblings{};
};

namespace detail {
/** First unsupported historical leaf count. */
inline constexpr std::uint64_t forest_limit = std::uint64_t{1} << 63u;
/** Sentinel for a missing child. */
inline constexpr std::size_t no_link = std::numeric_limits<std::size_t>::max();

/** Ordered combination of surviving children in a forest. */
template <class Parent, class T>
concept forest_combiner = std::copyable<T> && std::equality_comparable<T> &&
                          requires(Parent const& node_parent, T const& child_value) {
                              {
                                  node_parent(child_value, child_value)
                              } -> std::same_as<boost::system::result<T>>;
                          };

/** Child locations within the forest workspace. */
struct forest_links {
    /** Left child position. */
    std::size_t left = no_link;
    /** Right child position. */
    std::size_t right = no_link;
    /** Commitment promoted after a deletion. */
    std::size_t survivor = no_link;
    /** Whether both child links participate in the staged tree. */
    bool expanded = false;
    /** Whether a retained proof needs this node. */
    bool watched = false;
};
}  // namespace detail

/**
 Holds one caller-owned work record for a forest proof or update.

 During computation the algorithm owns the contents of the supplied cells. After a successful
 update, inspect only the returned span and select records by their flags. A record may have more
 than one role. A successful verification alone produces no reusable trace.

 Use `origin` for removal and absorption records and `where` for surviving additions, targets and
 siblings. The fields are meaningful only for the indicated roles.

 @tparam T Commitment carried through authentication, contraction and insertion.
*/
template <class T>
struct forest_cell {
    /** Original address of a deletion-path entry or absorbed empty peak. */
    forest_position origin{};
    /** Position of the surviving node in the resulting forest. */
    forest_position where{};
    /** Staged commitment, disengaged when the subtree is empty after contraction. */
    std::optional<T> value{};
    /** Marks a removed target or a parent affected by a removal. */
    bool deleted{};
    /** Marks an insertion, a resulting parent or a peak consumed by an insertion carry. */
    bool added{};
    /** Marks a vacant peak absorbed during a carry. */
    bool destroyed{};
    /** Marks a surviving retained claim or a newly selected insertion. */
    bool target{};
    /** Marks a sibling needed to authenticate the refreshed target set. */
    bool sibling{};
    /** Temporary links used by the algorithm while constructing the candidate. */
    detail::forest_links links{};
};

/**
 Returns an independent stump and a borrowed record of the transition.

 To retain a proof, copy the cells marked `target` as position-value pairs and copy the cells
 marked `sibling` in ascending order of `where`. For a removal trace, select the cells marked
 `deleted` and order them by `origin`. Workspace order is not a proof encoding.

 Copying this object copies the stump and shares the span. Reusing the workspace invalidates the
 trace but leaves the resulting stump usable.

 @tparam T Commitment type of both snapshots and their trace.
*/
template <class T>
struct forest_change {
    /** Resulting count and peak values, owned independently of both input and scratch. */
    forest_stump<T> after{};
    /** Read-only prefix of the caller's workspace, valid until reuse or destruction. */
    std::span<forest_cell<T> const> cells{};
};

/**
 Computes a conservative scratch capacity for forest verification or a batch update.

 Use the target and sibling counts of each witness before merging shared paths. For a single proof,
 pass its counts in the first two arguments and zero for the other three. When generating a proof,
 the auxiliary output capacity can bound the sibling count.

 The returned size counts `forest_cell<T>` objects. It reserves twice the total input count plus
 126 cells for existing peaks and carries. This constant-time bound may exceed the space actually
 used.

 @param removed_count Number of positioned claims in the removal witness.
 @param removal_siblings Number of auxiliary commitments in that witness.
 @param retained_count Number of old claims whose proofs are being refreshed.
 @param retained_siblings Number of auxiliary commitments in the retained witness.
 @param addition_count Number of new leaf commitments to append.
 @return The sufficient number of cells or `error::overflow` if the bound exceeds `size_t`.
*/
[[nodiscard]] inline boost::system::result<std::size_t> forest_workspace(
    std::size_t removed_count, std::size_t removal_siblings, std::size_t retained_count,
    std::size_t retained_siblings, std::size_t addition_count) {
    std::size_t cell_count = 126;
    for (auto const item_count :
         {removed_count, removal_siblings, retained_count, retained_siblings, addition_count}) {
        if (item_count > (std::numeric_limits<std::size_t>::max() - cell_count) / 2) {
            return error::overflow;
        }
        cell_count += item_count * 2;
    }
    return cell_count;
}

/**
 Appends one precomputed leaf to a stump and publishes the resulting peaks.

 Each trailing one bit of the old count consumes one prior peak. A present peak is the left child
 and the running carry is the right child. A vacant peak promotes the carry unchanged. Publication
 occurs only after all fallible combinations succeed.

 The operation uses constant scratch space and at most one combination per trailing one bit. This
 gives logarithmic worst-case and amortized constant work over a sequence of appends.

 @tparam T Copyable, equality-comparable commitment with nonthrowing move construction.
 @tparam Parent Const callable returning `boost::system::result<T>` for two present children.
 @param old_state Stump to advance, with a historical count below 2^63.
 @param new_leaf Application-supplied leaf commitment.
 @param node_parent Combines the earlier and later subtrees in left-to-right order.
 @return Success, `error::overflow` if the count cannot advance, or the first combination error.
 @post On failure the stump retains its previous count and peak values.
*/
template <class T, class Parent>
    requires detail::forest_combiner<Parent, T> && std::is_nothrow_move_constructible_v<T>
[[nodiscard]] boost::system::result<void> append_forest(forest_stump<T>& old_state,
                                                        std::type_identity_t<T> new_leaf,
                                                        Parent const& node_parent) {
    if (old_state.allocated >= detail::forest_limit - 1) {
        return error::overflow;
    }
    auto const root_slots = old_state.roots();
    auto remaining_count = root_slots.size();
    auto carry_bits = old_state.allocated;
    while ((carry_bits & 1u) != 0) {
        auto const& left_value = root_slots[--remaining_count];
        if (left_value) {
            auto next_value = node_parent(*left_value, std::as_const(new_leaf));
            if (!next_value.has_value()) {
                return next_value.error();
            }
            new_leaf = std::move(*next_value);
        }
        carry_bits >>= 1u;
    }
    for (auto& used_slot : root_slots.subspan(remaining_count)) {
        used_slot.reset();
    }
    old_state.peaks[remaining_count].emplace(std::move(new_leaf));
    ++old_state.allocated;
    return {};
}

/**
 Appends projected leaf commitments from a single-pass iterator and sentinel.

 Each attempted element is projected once. If an append fails, earlier successful appends remain
 visible. To publish a whole batch atomically, append to a candidate copy and replace the original
 only on success.

 For n accepted leaves and p original peaks, at most n + p carries are needed. The operation uses
 constant auxiliary space and retains no iterators.

 @tparam T Copyable, equality-comparable commitment with nonthrowing move construction.
 @tparam Input Input iterator whose reference can be projected to a commitment.
 @tparam Sentinel End sentinel, which may differ from the iterator type.
 @tparam Parent Fallible operation on two present child commitments.
 @tparam Projection Callable producing a value from which T can be constructed.
 @param old_state Stump receiving the accepted prefix.
 @param input_first Iterator to the first record to project.
 @param input_last Sentinel delimiting the ordered input.
 @param node_parent Combines the earlier peak with the new carry in that order.
 @param project_leaf Converts each input reference to a leaf commitment.
 @return Success or the first append error, with the failing leaf unpublished.
 @pre The input is disjoint from the stump and remains valid during traversal.
*/
template <class T, std::input_iterator Input, std::sentinel_for<Input> Sentinel, class Parent,
          class Projection = std::identity>
    requires detail::forest_combiner<Parent, T> && std::is_nothrow_move_constructible_v<T> &&
             std::constructible_from<
                 T, std::invoke_result_t<Projection&, std::iter_reference_t<Input>>>
[[nodiscard]] boost::system::result<void> append_forest_range(forest_stump<T>& old_state,
                                                              Input input_first,
                                                              Sentinel input_last,
                                                              Parent const& node_parent,
                                                              Projection project_leaf = {}) {
    for (; input_first != input_last; ++input_first) {
        auto const append_result =
            append_forest(old_state, T(std::invoke(project_leaf, *input_first)), node_parent);
        if (!append_result) {
            return append_result.error();
        }
    }
    return {};
}

/**
 Appends the projected elements of an ordered input range to a stump.

 The range is visited once. No reference or iterator escapes. The operation uses constant scratch
 space and O(n + p) work for n attempted leaves and p initial peaks, in addition to callback costs.

 @tparam T Copyable, equality-comparable commitment with nonthrowing move construction.
 @tparam Range Single-pass range providing the input records.
 @tparam Parent Fallible ordered operation for present child pairs.
 @tparam Projection Callable producing a value from which T can be constructed.
 @param old_state Stump receiving each successfully projected and appended leaf.
 @param leaf_range Records in the order in which they enter the forest.
 @param node_parent Combines the existing peak on the left with the carry on the right.
 @param project_leaf Projection applied once to each attempted record.
 @return Success or the first append error. Earlier successful appends remain in the stump.
 @pre The input range does not overlap the stump.
*/
template <class T, std::ranges::input_range Range, class Parent, class Projection = std::identity>
    requires detail::forest_combiner<Parent, T> && std::is_nothrow_move_constructible_v<T> &&
             std::constructible_from<
                 T, std::invoke_result_t<Projection&, std::ranges::range_reference_t<Range>>>
[[nodiscard]] boost::system::result<void> append_forest_range(forest_stump<T>& old_state,
                                                              Range&& leaf_range,
                                                              Parent const& node_parent,
                                                              Projection project_leaf = {}) {
    return append_forest_range(old_state, std::ranges::begin(leaf_range),
                               std::ranges::end(leaf_range), node_parent, std::ref(project_leaf));
}

namespace detail {

// Merge a sorted stream of original claims with a FIFO of derived parents.
// Parents are already in row order. Auxiliary nodes stay in the transaction
// for a subsequent overlay but never enter either input stream.
/** Workspace shared by verification and updates. */
template <class T>
struct forest_work {
    /** Borrowed slots backing this index. */
    std::span<forest_cell<T>> slots;
    /** Number of occupied slots. */
    std::size_t used = 0;

    /** Add a record after checking capacity. */
    [[nodiscard]] bool push(forest_cell<T> new_entry) {
        if (used == slots.size()) {
            return false;
        }
        slots[used++] = std::move(new_entry);
        return true;
    }

    /** Merges pending claims with the queue of derived parent positions. */
    struct witness_cursor {
        /** Unconsumed claim in the sorted prefix. */
        std::size_t next_input{};
        /** One past the final claim. */
        std::size_t input_end{};
        /** Start of the remaining parent queue. */
        std::size_t next_parent{};

        /** Skip auxiliary records and return the smaller of the two stream heads. */
        [[nodiscard]] std::size_t peek(forest_work const& ledger) {
            while (next_parent < ledger.used && !ledger.slots[next_parent].links.expanded) {
                ++next_parent;
            }
            if (next_input == input_end) {
                return next_parent;
            }
            if (next_parent == ledger.used ||
                ledger.slots[next_input].origin <= ledger.slots[next_parent].origin) {
                return next_input;
            }
            return next_parent;
        }

        /** Advance only the stream that supplied the selected record. */
        void consume(std::size_t node_index) {
            if (node_index < input_end) {
                ++next_input;
            } else {
                ++next_parent;
            }
        }
    };

    // Construct each supplied commitment in place. Converting T to optional<T>
    // could invoke an application conversion that discards a present value.
    /** Validate and sort one batch of original claims without disturbing earlier batches. */
    [[nodiscard]] boost::system::result<void> stage_claims(
        forest_stump<T> const& trusted_state, std::span<forest_claim<T> const> input_nodes,
        bool mark_delete) {
        if (trusted_state.allocated >= forest_limit) {
            return error::overflow;
        }
        auto const first_input = used;
        for (auto const& input_node : input_nodes) {
            auto const node_address = input_node.at;
            if (node_address.height >= 63 ||
                node_address.offset >= (trusted_state.allocated >> node_address.height)) {
                return error::invalid_parameters;
            }
            if (!push({
                    .origin = node_address,
                    .value = std::optional<T>{std::in_place, input_node.value},
                    .deleted = mark_delete,
                    .target = !mark_delete,
                })) {
                return error::insufficient_capacity;
            }
        }
        std::ranges::sort(slots.subspan(first_input, input_nodes.size()), {},
                          &forest_cell<T>::origin);
        return {};
    }

    /** Consume a disclosed sibling once or read the next auxiliary commitment. */
    template <class Source>
    [[nodiscard]] boost::system::result<std::size_t> take_sibling(
        witness_cursor& pending_nodes, forest_position const& opposite_side, Source& next_sibling) {
        auto const sibling_id = pending_nodes.peek(*this);
        if (sibling_id != used && slots[sibling_id].origin == opposite_side) {
            pending_nodes.consume(sibling_id);
            auto const following_index = pending_nodes.peek(*this);
            if (following_index != used && slots[following_index].origin == opposite_side) {
                return error::conflict;
            }
            return sibling_id;
        }
        auto sibling_value = next_sibling(opposite_side);
        if (!sibling_value.has_value()) {
            return sibling_value.error();
        }
        auto const new_index = used;
        if (!push({
                .origin = opposite_side,
                .value = std::optional<T>{std::in_place, std::move(*sibling_value)},
            })) {
            return error::insufficient_capacity;
        }
        return new_index;
    }

    /** Authenticate the input witness before editing. */
    template <class Parent, class Source>
    [[nodiscard]] boost::system::result<bool> authenticate(
        forest_stump<T> const& trusted_state, std::span<forest_claim<T> const> input_nodes,
        bool mark_delete, Parent const& node_parent, Source&& next_sibling) {
        auto const first_input = used;
        if (auto const staged_nodes = stage_claims(trusted_state, input_nodes, mark_delete);
            !staged_nodes) {
            return staged_nodes.error();
        }
        witness_cursor pending_nodes{
            .next_input = first_input,
            .input_end = used,
            .next_parent = used,
        };
        bool root_match = true;
        while (true) {
            auto const node_index = pending_nodes.peek(*this);
            if (node_index == used) {
                return root_match;
            }
            pending_nodes.consume(node_index);
            auto const& current_node = slots[node_index];
            auto const node_position = current_node.origin;
            auto const other_index = pending_nodes.peek(*this);
            if (other_index != used && slots[other_index].origin == node_position) {
                return error::conflict;
            }
            auto const row_width = trusted_state.allocated >> node_position.height;
            if ((row_width & 1u) != 0 && node_position.offset == row_width - 1) {
                auto const peak_rank = static_cast<std::size_t>(std::popcount(row_width >> 1u));
                bool const peak_matches =
                    detail::same_peak(trusted_state.peaks[peak_rank], current_node.value);
                root_match = root_match && peak_matches;
                continue;
            }
            forest_position const opposite_side{
                .height = node_position.height,
                .offset = node_position.offset ^ 1u,
            };
            auto sibling_id = take_sibling(pending_nodes, opposite_side, next_sibling);
            if (!sibling_id) {
                return sibling_id.error();
            }
            bool const on_right = (node_position.offset & 1u) != 0;
            auto const& first_node = on_right ? slots[*sibling_id] : current_node;
            auto const& second_node = on_right ? current_node : slots[*sibling_id];
            if (!first_node.value.has_value() || !second_node.value.has_value()) {
                return error::missing_node;
            }
            auto parent_value = node_parent(*first_node.value, *second_node.value);
            if (!parent_value.has_value()) {
                return parent_value.error();
            }
            forest_position const above_node{node_position.height + 1, node_position.offset / 2};
            if (!push({
                    .origin = above_node,
                    .value = std::optional<T>{std::in_place, std::move(*parent_value)},
                    .links = {.expanded = true},
                })) {
                return error::insufficient_capacity;
            }
        }
    }

    /** Check the complete witness against the earlier root. */
    template <class Parent>
    [[nodiscard]] boost::system::result<bool> verify(forest_stump<T> const& trusted_state,
                                                     forest_witness<T> input_proof,
                                                     bool mark_delete, Parent const& node_parent) {
        auto accepted_result =
            authenticate(trusted_state, input_proof.targets, mark_delete, node_parent,
                         [&](forest_position) -> boost::system::result<T> {
                             if (input_proof.siblings.empty()) {
                                 return error::invalid_parameters;
                             }
                             auto sibling_value = input_proof.siblings.front();
                             input_proof.siblings = input_proof.siblings.subspan(1);
                             return sibling_value;
                         });
        if (!accepted_result) {
            return accepted_result.error();
        }
        if (!input_proof.siblings.empty()) {
            return error::invalid_parameters;
        }
        return *accepted_result;
    }
};
}  // namespace detail

/**
 Checks every targeted peak of an independently trusted forest.

 The algorithm sorts copies of the claims, reconstructs only the affected paths and requires exact
 consumption of the sibling sequence. The empty witness succeeds without authenticating any
 position. The caller must check that the claimed positions and values answer its query.

 For k disclosed records, verification uses O(k log(k + 1)) comparisons and O(k) ordered
 combinations. The workspace can be sized using `forest_workspace` with the counts of one proof. It
 may be reused immediately on return.

 @tparam T Copyable commitment whose equality covers all authenticated fields.
 @tparam Parent Const callable returning a fallible commitment for two children.
 @param trusted_state Independently established historical count and ordered peak slots.
 @param input_proof Borrowed target records and exactly the required ordered siblings.
 @param work_space Exclusive cell storage disjoint from the trusted state and proof.
 @param node_parent Combines present children in left-to-right order.
 @return True if all reconstructed peaks agree and false for a well-formed mismatch. Invalid
 positions, overlaps, missing or extra evidence, overflow, capacity failures and parent errors are
 reported as errors.
*/
template <class T, class Parent>
    requires detail::forest_combiner<Parent, T>
[[nodiscard]] boost::system::result<bool> verify_forest_proof(
    forest_stump<T> const& trusted_state, std::type_identity_t<forest_witness<T>> input_proof,
    std::span<std::type_identity_t<forest_cell<T>>> work_space, Parent const& node_parent) {
    return detail::forest_work<T>{work_space}.verify(trusted_state, input_proof, false,
                                                     node_parent);
}

/**
 Builds and authenticates a forest witness by reading only missing siblings.

 The source provides each missing position once. Already disclosed claims or reconstructed parents
 supply the other siblings. The resulting commitments are written in ascending height and row
 offset. Pair the original targets with just the written prefix to form a `forest_witness`.

 A bound of 62 siblings per target suffices since a valid peak has height at most 62. Shared paths
 can use fewer. Check arithmetic before sizing a buffer and use `forest_workspace` for cell
 storage. For k disclosed records the algorithm takes O(k log(k + 1)) comparisons and O(k) reads
 and combinations.

 @tparam T Copyable, equality-comparable commitment stored at each disclosed position.
 @tparam Parent Fallible ordered operation combining two present children.
 @tparam Source Callable returning `boost::system::result<T>` for a forest position.
 @param trusted_state Historical count and peak slots against which to check the result.
 @param input_nodes Distinct, nonoverlapping claims in any order.
 @param work_space Exclusive scratch cells, reusable after return.
 @param output_nodes Destination for the ordered auxiliary commitments alone.
 @param read_node Reads the requested subtree from the same stable snapshot.
 @param node_parent Computes each missing ancestor from its ordered children.
 @return The number of siblings written, `error::conflict` on a peak mismatch, or a structural,
 capacity, read or combination error.
 @pre The writable spans are disjoint from each other, the source and all inputs.
 @note Discard partial output on failure.
*/
template <class T, class Parent, class Source>
    requires detail::forest_combiner<Parent, T> &&
             requires(Source& read_node, forest_position node_at) {
                 { read_node(node_at) } -> std::same_as<boost::system::result<T>>;
             }
[[nodiscard]] boost::system::result<std::size_t> make_forest_proof(
    forest_stump<T> const& trusted_state,
    std::span<std::type_identity_t<forest_claim<T>> const> input_nodes,
    std::span<std::type_identity_t<forest_cell<T>>> work_space,
    std::span<std::type_identity_t<T>> output_nodes, Source&& read_node,
    Parent const& node_parent) {
    std::size_t written_count = 0;
    auto root_match = detail::forest_work<T>{work_space}.authenticate(
        trusted_state, input_nodes, false, node_parent,
        [&](forest_position required_position) -> boost::system::result<T> {
            if (written_count == output_nodes.size()) {
                return error::insufficient_capacity;
            }
            auto const found_node = read_node(required_position);
            if (found_node) {
                output_nodes[written_count++] = *found_node;
            }
            return found_node;
        });
    if (!root_match) {
        return root_match.error();
    }
    if (!*root_match) {
        return error::conflict;
    }
    return written_count;
}

namespace detail {

// The authenticated paths may expose different parts of the same peak.
// Coalesce coincident disclosures before deriving any replacement commitment.
/** Candidate stump and pending witness changes. */
template <class T>
struct forest_transaction {
    /** Workspace record tracking a position and its values. */
    using cell_type = forest_cell<T>;
    /** Caller-owned records used by the current transition. */
    forest_work<T> ledger;
    /** Tentative peak values before publication. */
    std::array<std::size_t, 63> peaks{};
    /** Historical leaf extent, including deleted records. */
    std::uint64_t allocated = 0;

    /** Coalesces overlapping disclosures and adds the original peak slots to the candidate. */
    [[nodiscard]] boost::system::result<void> overlay(forest_stump<T> const& trusted_state) {
        allocated = trusted_state.allocated;
        auto peak_index = trusted_state.roots().size();
        for (unsigned node_height = 0; node_height < 63; ++node_height) {
            auto const row_width = allocated >> node_height;
            if ((row_width & 1u) != 0 && !ledger.push({
                                             .origin = {node_height, row_width - 1},
                                             .value = trusted_state.peaks[--peak_index],
                                         })) {
                return error::insufficient_capacity;
            }
        }
        auto const path_nodes = ledger.slots.first(ledger.used);
        std::ranges::sort(path_nodes, {}, &cell_type::origin);
        ledger.used = 0;
        for (auto const& source_cell : path_nodes) {
            if (ledger.used > 0 && ledger.slots[ledger.used - 1].origin == source_cell.origin) {
                auto& prior_cell = ledger.slots[ledger.used - 1];
                if (!detail::same_peak(prior_cell.value, source_cell.value)) {
                    return error::conflict;
                }
                prior_cell.target |= source_cell.target;
                prior_cell.deleted |= source_cell.deleted;
                prior_cell.links.expanded |= source_cell.links.expanded;
                if (prior_cell.links.expanded && (prior_cell.target || prior_cell.deleted)) {
                    return error::conflict;
                }
            } else {
                if (std::addressof(ledger.slots[ledger.used]) != std::addressof(source_cell)) {
                    ledger.slots[ledger.used] = source_cell;
                }
                ++ledger.used;
            }
        }
        return {};
    }

    /** Locate a workspace record by position. */
    [[nodiscard]] std::size_t find(forest_position node_position) const {
        auto const all_nodes = ledger.slots.first(ledger.used);
        auto const found_node =
            std::ranges::lower_bound(all_nodes, node_position, {}, &cell_type::origin);
        if (found_node == all_nodes.end() || found_node->origin != node_position) {
            return no_link;
        }
        return static_cast<std::size_t>(found_node - all_nodes.begin());
    }

    /** Link surviving children, promoting a single child or recomputing a changed pair. */
    template <class Parent>
    [[nodiscard]] boost::system::result<void> contract_parent(cell_type& active_node,
                                                              Parent const& node_parent) {
        auto const& node_slots = ledger.slots;
        auto& node_links = active_node.links;
        auto const original_at = active_node.origin;
        auto const left_id = find({original_at.height - 1, original_at.offset * 2});
        auto const right_id = find({original_at.height - 1, (original_at.offset * 2) + 1});
        if (left_id == no_link || right_id == no_link) {
            return error::missing_node;
        }
        active_node.deleted = node_slots[left_id].deleted || node_slots[right_id].deleted;
        node_links.left = node_slots[left_id].links.survivor;
        node_links.right = node_slots[right_id].links.survivor;
        auto const& first_node = node_slots[node_links.left];
        auto const& second_node = node_slots[node_links.right];
        if (!first_node.value.has_value() || !second_node.value.has_value()) {
            if (first_node.value) {
                node_links.survivor = node_links.left;
            } else if (second_node.value) {
                node_links.survivor = node_links.right;
            }
            active_node.value = first_node.value ? first_node.value : second_node.value;
            node_links.expanded = false;
        } else if (active_node.deleted) {
            auto next_value = node_parent(*first_node.value, *second_node.value);
            if (!next_value.has_value()) {
                return next_value.error();
            }
            active_node.value = std::move(*next_value);
        }
        return {};
    }

    // Old positions are retained for the deletion trace. A separate survivor
    // index bypasses unary branches, including entire runs of promotions.
    /** Apply verified removals and promote surviving siblings. */
    template <class Parent>
    [[nodiscard]] boost::system::result<void> contract(Parent const& node_parent) {
        auto const& node_slots = ledger.slots;
        for (std::size_t slot_index = 0; slot_index < ledger.used; ++slot_index) {
            auto& active_node = node_slots[slot_index];
            auto const original_at = active_node.origin;
            auto& node_links = active_node.links;
            node_links.survivor = slot_index;
            if (active_node.deleted) {
                active_node.target = false;
                active_node.value.reset();
            } else if (node_links.expanded) {
                if (auto const contracted_node = contract_parent(active_node, node_parent);
                    !contracted_node) {
                    return contracted_node.error();
                }
            }
            if (original_at.offset + 1 == (allocated >> original_at.height)) {
                peaks[original_at.height] = node_links.survivor;
            }
        }
        return {};
    }

    /** Append staged leaves using ordered carries. */
    template <class Parent>
    [[nodiscard]] boost::system::result<void> extend(std::span<T const> new_leaves,
                                                     std::span<std::size_t const> keep_indices,
                                                     Parent const& node_parent) {
        auto const first_leaf = ledger.used;
        for (auto const& new_leaf : new_leaves) {
            if (!ledger.push({.value = std::optional<T>{std::in_place, new_leaf}, .added = true})) {
                return error::insufficient_capacity;
            }
        }
        for (auto const keep_index : keep_indices) {
            if (keep_index >= new_leaves.size()) {
                return error::invalid_parameters;
            }
            auto& keep_flag = ledger.slots[first_leaf + keep_index].target;
            if (keep_flag) {
                return error::conflict;
            }
            keep_flag = true;
        }
        for (std::size_t leaf_index = 0; leaf_index < new_leaves.size(); ++leaf_index) {
            auto current_id = first_leaf + leaf_index;
            unsigned node_height = 0;
            while (((allocated >> node_height) & 1u) != 0) {
                auto const prior_id = peaks[node_height++];
                auto& prior_peak = ledger.slots[prior_id];
                if (!prior_peak.value.has_value()) {
                    prior_peak.destroyed = true;
                    continue;
                }
                auto const& new_peak = ledger.slots[current_id];
                if (!new_peak.value.has_value()) {
                    return error::missing_node;
                }
                auto joined_value = node_parent(std::as_const(*prior_peak.value), *new_peak.value);
                if (!joined_value.has_value()) {
                    return joined_value.error();
                }
                prior_peak.added = true;
                if (!ledger.push({
                        .value = std::optional<T>{std::in_place, std::move(*joined_value)},
                        .added = true,
                        .links = {.left = prior_id, .right = current_id, .expanded = true},
                    })) {
                    return error::insufficient_capacity;
                }
                current_id = ledger.used - 1;
            }
            peaks[node_height] = current_id;
            ++allocated;
        }
        return {};
    }

    // Referenced children precede the parent. Propagate demand upwards first,
    // then assign addresses downwards without recursion or a second arena.
    /** Assigns final positions and marks the boundary of the retained proof. */
    [[nodiscard]] forest_change<T> finish() {
        auto node_slots = ledger.slots.first(ledger.used);
        for (auto& next_node : node_slots) {
            auto& node_links = next_node.links;
            node_links.watched = next_node.target;
            if (!node_links.expanded) {
                continue;
            }
            auto& first_node = node_slots[node_links.left];
            auto& second_node = node_slots[node_links.right];
            node_links.watched = first_node.links.watched || second_node.links.watched;
            if (node_links.watched) {
                first_node.sibling = !first_node.links.watched;
                second_node.sibling = !second_node.links.watched;
            }
        }
        forest_change<T> result_state{};
        result_state.after.allocated = allocated;
        result_state.cells = node_slots;
        auto output_slot = result_state.after.roots().size();
        for (unsigned node_height = 0; node_height < 63; ++node_height) {
            auto const row_width = allocated >> node_height;
            if ((row_width & 1u) == 0) {
                continue;
            }
            auto& peak_node = node_slots[peaks[node_height]];
            peak_node.where = {node_height, row_width - 1};
            result_state.after.peaks[--output_slot] = peak_node.value;
        }
        for (auto const& next_node : std::views::reverse(node_slots)) {
            if (!next_node.links.expanded) {
                continue;
            }
            auto const node_position = next_node.where;
            node_slots[next_node.links.left].where = {
                node_position.height - 1,
                node_position.offset * 2,
            };
            node_slots[next_node.links.right].where = {
                node_position.height - 1,
                (node_position.offset * 2) + 1,
            };
        }
        return result_state;
    }
};
}  // namespace detail

/**
 Verifies a forest transition and produces a candidate stump with refreshed proof records.

 The operation authenticates the removal and retained witnesses against the same original state. It
 combines their disclosures, removes the selected subtrees, promotes lone survivors and appends the
 new leaves in order. A retained target that is also removed does not survive. The historical count
 advances only by the number of additions.

 For k disclosed and inserted records, the cost is O(k log(k + 1)) comparisons plus O(k)
 combinations and bounded bookkeeping for up to 63 peak heights. Use `forest_workspace` with both
 input witnesses and the addition count. Copy any retained proof records before reusing the
 workspace.

 @tparam T Copyable commitment whose equality covers the full authenticated value.
 @tparam Parent Const callable returning a fallible commitment for an ordered pair.
 @param trusted_state Original verified snapshot, left unchanged on every return.
 @param removals Claims to erase and their ordered auxiliary commitments.
 @param new_leaves Ready leaf commitments to append after contraction.
 @param retained Previously authenticated claims and siblings to refresh.
 @param keep_indices Distinct zero-based indices into the additions to include in the refreshed
 proof.
 @param work_space Exclusive transaction cells for authentication, updates and the returned trace.
 @param node_parent Combines two present children in left-to-right order.
 @return An owned candidate stump and a trace borrowing the workspace. A mismatched witness or
 contradictory claim gives `error::conflict`. Invalid indices, exhausted capacity, count overflow
 and provider failures return errors.
 @pre Keep the inputs stable and disjoint from the writable workspace.
 @note On failure discard the workspace contents. On success only the trace depends on their
 continued lifetime.
*/
template <class T, class Parent>
    requires detail::forest_combiner<Parent, T>
[[nodiscard]] boost::system::result<forest_change<T>> update_forest(
    forest_stump<T> const& trusted_state, std::type_identity_t<forest_witness<T>> removals,
    std::span<std::type_identity_t<T> const> new_leaves,
    std::type_identity_t<forest_witness<T>> retained, std::span<std::size_t const> keep_indices,
    std::span<std::type_identity_t<forest_cell<T>>> work_space, Parent const& node_parent) {
    if (trusted_state.allocated >= detail::forest_limit ||
        new_leaves.size() >= detail::forest_limit - trusted_state.allocated) {
        return error::overflow;
    }
    detail::forest_transaction<T> candidate_state{{work_space}};
    for (bool const mark_delete : {true, false}) {
        auto auth_result = candidate_state.ledger.verify(
            trusted_state, mark_delete ? removals : retained, mark_delete, node_parent);
        if (!auth_result) {
            return auth_result.error();
        }
        if (!*auth_result) {
            return error::conflict;
        }
    }
    if (auto const merged_result = candidate_state.overlay(trusted_state); !merged_result) {
        return merged_result.error();
    }
    if (auto const contracted_result = candidate_state.contract(node_parent); !contracted_result) {
        return contracted_result.error();
    }
    if (auto const added_result = candidate_state.extend(new_leaves, keep_indices, node_parent);
        !added_result) {
        return added_result.error();
    }
    return candidate_state.finish();
}
}  // namespace webcpp::intrusive
#endif
