// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Build and inspect immutable byte dictionaries in level order. */
#ifndef WEBCPP_INTRUSIVE_SUCCINCT_HPP
#define WEBCPP_INTRUSIVE_SUCCINCT_HPP

#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/bit_vector.hpp>
#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/trees/operations.hpp>
#include <webcpp/intrusive/trees/traits.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <boost/stl_interfaces/iterator_interface.hpp>
#include <boost/system/result.hpp>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>

namespace webcpp::intrusive {
/** Exact column lengths for an immutable byte dictionary. */
struct succinct_sizes {
    /** Packed 64-bit topology words, also the optional topology rank length. */
    std::size_t topology_words{};
    /** Byte count, one per edge. */
    std::size_t labels{};
    /** Packed 64-bit terminal words, also the optional terminal rank length. */
    std::size_t terminal_words{};
    /** Record ordinals, one per terminal. */
    std::size_t records{};
    /** Optional boundaries of leaf suffixes in terminal order. */
    std::size_t tail_offsets{};
    /** Literal suffix byte count. */
    std::size_t tails{};
};

/**
 Describe disjoint, typed external tables without owning their contents.

 The columns borrow native objects. The caller handles byte order,
 alignment and lifetime when adapting a persistent representation.
 @tparam ReadOnly Select constant columns for binding existing tables.
*/
template <bool ReadOnly>
struct basic_succinct_tables {
    /** One unsigned machine word per 64 bits. */
    using word_type = std::conditional_t<ReadOnly, std::uint64_t const, std::uint64_t>;
    /** One unsigned byte per symbol. */
    using byte_type = std::conditional_t<ReadOnly, std::uint8_t const, std::uint8_t>;
    /** One native ordinal per record, count or offset. */
    using index_type = std::conditional_t<ReadOnly, std::size_t const, std::size_t>;
    /** For each node in breadth-first order, a one per child and a zero. */
    std::span<word_type> topology{};
    /** Child labels in increasing byte order within each sibling group. */
    std::span<byte_type> labels{};
    /** One bit per node with the low bit first. */
    std::span<word_type> terminals{};
    /** Original record ordinals in breadth-first terminal order. */
    std::span<index_type> ids{};
    /** Optional counts preceding each topology word. */
    std::span<index_type> topology_rank{};
    /** Optional terminal counts preceding each word. */
    std::span<index_type> terminal_rank{};
    /** Optional offsets into tails, including a final end offset. */
    std::span<index_type> tail_offsets{};
    /** Optional literal bytes for terminal suffixes, including any zeros. */
    std::span<byte_type> tails{};
};

/** Supply writable capacities to the builder. */
using succinct_storage = basic_succinct_tables<false>;
/** Supply the exact read-only table extents to the validator. */
using succinct_tables = basic_succinct_tables<true>;

namespace detail {
/** Single narrow gate for tables that the builder or binder has established. */
struct succinct_access {
    /** Attach a validated count directory to a borrowed vector. */
    static constexpr bit_vector_view bits(std::span<std::uint64_t const> input_words,
                                          std::size_t bit_count,
                                          std::span<std::size_t const> rank_data) noexcept {
        bit_vector_view result_bits{input_words, bit_count};
        result_bits.ranks_ = rank_data;
        return result_bits;
    }
};

/** Last edge count whose encoded extent does not collide with the sentinel. */
inline constexpr std::size_t last_louds_edge_count = (bit_vector_view::npos / 2) - 1;

/** Number of unary degree bits, reserving npos for an unrepresentable topology. */
[[nodiscard]] constexpr std::size_t louds_bits(std::size_t edge_count) noexcept {
    constexpr auto limit = bit_vector_view::npos;
    return edge_count > last_louds_edge_count ? limit : (2 * edge_count) + 1;
}

/** One ordinal and three queue words per key. No multiple of four equals npos. */
[[nodiscard]] constexpr std::size_t succinct_work_words(std::size_t key_count) noexcept {
    constexpr auto limit = bit_vector_view::npos;
    return key_count > limit / 4 ? limit : 4 * key_count;
}

/** Validate scratch before constructing a permutation or queue. Overflow has priority. */
[[nodiscard]] constexpr std::optional<error> planning_error(std::size_t key_count,
                                                            std::size_t available_words) noexcept {
    auto const required_words = succinct_work_words(key_count);
    if (required_words == bit_vector_view::npos) {
        return error::overflow;
    }
    if (available_words < required_words) {
        return error::insufficient_capacity;
    }
    return {};
}

/** Validate a borrowed topology and its permutation scratch before reading any column. */
[[nodiscard]] constexpr std::optional<error> binding_error(std::size_t edge_count,
                                                           std::size_t record_count,
                                                           std::size_t available_words) noexcept {
    if (louds_bits(edge_count) == bit_vector_view::npos) {
        return error::overflow;
    }
    if (available_words < record_count) {
        return error::insufficient_capacity;
    }
    return {};
}

/** Checked plan using only numbers so no borrowed pointer escapes constant evaluation. */
struct succinct_plan {
    /** Exact lengths after a successful sizing pass. */
    succinct_sizes sizes{};
    /** Count even the empty root as a structural leaf. */
    std::size_t leaves{};
    /** Only a failed preparation carries an error. */
    std::optional<error> failure{};
};

/** Breadth-first batch of keys with an identical consumed prefix. */
struct key_interval {
    /** First key in sorted order. */
    std::size_t first{};
    /** Past the last key. */
    std::size_t last{};
    /** Number of bytes already consumed. */
    std::size_t depth{};
};

/** Iterate a bounded queue of disjoint key groups without recursion. */
class interval_queue {
    /** Three entries per group. */
    std::span<std::size_t> entries_;
    /** Next read position. */
    std::size_t head_{};
    /** Next write position. */
    std::size_t tail_{};
    /** Number of queued groups. */
    std::size_t count_{};

public:
    /** Bind an empty circular buffer. */
    explicit constexpr interval_queue(std::span<std::size_t> work_space) noexcept
        : entries_(work_space) {}

    /** Inspect pending groups. */
    [[nodiscard]] constexpr bool empty() const noexcept { return count_ == 0; }

    /** Add a disjoint, nonempty group. */
    constexpr void push(key_interval next_group) noexcept {
        entries_[tail_++] = next_group.first;
        entries_[tail_++] = next_group.last;
        entries_[tail_++] = next_group.depth;
        if (tail_ == entries_.size()) {
            tail_ = 0;
        }
        ++count_;
    }

    /** Remove the oldest group. */
    constexpr key_interval pop() noexcept {
        auto const next_group = key_interval{
            .first = entries_[head_],
            .last = entries_[head_ + 1],
            .depth = entries_[head_ + 2],
        };
        head_ += 3;
        if (head_ == entries_.size()) {
            head_ = 0;
        }
        --count_;
        return next_group;
    }
};

/** Fill a checked bit position in a previously cleared word. */
constexpr void mark_bit(std::span<std::uint64_t> word_data, std::size_t bit_index) noexcept {
    word_data[bit_index / 64] |= std::uint64_t{1} << (bit_index % 64);
}

/** Expose sorted key intervals and share enumeration between sizing and emission. */
class succinct_builder {
    /** Keys borrowed only until emission ends. */
    std::span<std::string_view const> keys_;
    /** Original ordinals, followed by queue workspace. */
    std::span<std::size_t> scratch_;
    /** Collapse remaining bytes after a unique prefix. */
    bool compact_;

    /** Return the next byte of a nonterminal key in a group. */
    [[nodiscard]] constexpr std::uint8_t label(std::size_t sorted_index,
                                               std::size_t byte_index) const noexcept {
        return trees::topology_traits<byte_trie>::symbol(keys_[scratch_[sorted_index]], byte_index);
    }

    /** Emit the terminal ordinal and optional tail of one physical node. */
    template <bool Write>
    constexpr void terminal(succinct_sizes& counts, succinct_storage const& output_tables,
                            key_interval& key_group, std::size_t node_index) const {
        auto const key_index = scratch_[key_group.first];
        auto const input_key = keys_[key_index];
        auto const singleton = compact_ && key_group.last - key_group.first == 1;
        if (!singleton && input_key.size() != key_group.depth) {
            return;
        }
        auto const suffix_size = input_key.size() - key_group.depth;
        if constexpr (Write) {
            mark_bit(output_tables.terminals, node_index);
            output_tables.ids[counts.records] = key_index;
            for (std::size_t byte_index = 0; byte_index < suffix_size; ++byte_index) {
                output_tables.tails[counts.tails + byte_index] =
                    static_cast<std::uint8_t>(input_key[key_group.depth + byte_index]);
            }
            if (compact_) {
                output_tables.tail_offsets[counts.records + 1] = counts.tails + suffix_size;
            }
        }
        ++counts.records;
        counts.tails += suffix_size;
        ++key_group.first;
    }

    /** Count or write one edge for every next-symbol equivalence class. */
    template <bool Write>
    constexpr bool children(succinct_plan& plan_data, succinct_storage const& output_tables,
                            key_interval key_group, std::size_t node_index,
                            interval_queue& pending_groups) const noexcept {
        auto& counts = plan_data.sizes;
        while (key_group.first < key_group.last) {
            // After terminal(), every remaining key extends this prefix. If just one
            // remains, its suffix is a chain with one terminal and one leaf. Only
            // emission needs to enqueue every intermediate node.
            bool const count_suffix = !Write && !compact_ && key_group.last - key_group.first == 1;
            auto const additional = count_suffix
                                        ? keys_[scratch_[key_group.first]].size() - key_group.depth
                                        : std::size_t{1};
            if (additional > last_louds_edge_count - counts.labels) {
                return false;
            }
            if (count_suffix) {
                counts.labels += additional;
                ++counts.records;
                ++plan_data.leaves;
                return true;
            }
            auto const next_label = label(key_group.first, key_group.depth);
            auto const group_start = key_group.first++;
            while (key_group.first < key_group.last &&
                   label(key_group.first, key_group.depth) == next_label) {
                ++key_group.first;
            }
            if constexpr (Write) {
                output_tables.labels[counts.labels] = next_label;
                mark_bit(output_tables.topology, counts.labels + node_index);
            }
            ++counts.labels;
            pending_groups.push(
                {.first = group_start, .last = key_group.first, .depth = key_group.depth + 1});
        }
        return true;
    }

    /** Only the emitting pass visits the interiors of unique suffixes. */
    template <bool Write>
    [[nodiscard]] constexpr succinct_plan walk(succinct_storage const& output_tables) const {
        succinct_plan plan_data;
        auto& node_sizes = plan_data.sizes;
        node_sizes.tail_offsets = compact_ ? keys_.size() + 1 : 0;
        interval_queue pending_groups(scratch_.subspan(keys_.size(), 3 * keys_.size()));
        if (keys_.empty()) {
            plan_data.leaves = 1;
        } else {
            pending_groups.push({.first = 0, .last = keys_.size(), .depth = 0});
        }
        std::size_t node_index = 0;
        while (!pending_groups.empty()) {
            auto next_group = pending_groups.pop();
            terminal<Write>(node_sizes, output_tables, next_group, node_index);
            if (next_group.first == next_group.last) {
                ++plan_data.leaves;
            } else if (!children<Write>(plan_data, output_tables, next_group, node_index,
                                        pending_groups)) {
                return {.failure = error::overflow};
            }
            ++node_index;
        }
        node_sizes.topology_words = bit_vector_view::word_count(louds_bits(node_sizes.labels));
        node_sizes.terminal_words = bit_vector_view::word_count(node_sizes.labels + 1);
        return plan_data;
    }

    /** Fill one optional prefix directory. */
    static constexpr void ranks(std::span<std::uint64_t> word_data,
                                std::span<std::size_t> rank_output) noexcept {
        std::size_t total_count = 0;
        for (std::size_t word_index = 0; word_index < rank_output.size(); ++word_index) {
            rank_output[word_index] = total_count;
            total_count += static_cast<std::size_t>(std::popcount(word_data[word_index]));
        }
    }

public:
    /** Borrow keys and scratch without modifying the source keys. */
    constexpr succinct_builder(std::span<std::string_view const> input_keys,
                               std::span<std::size_t> work_space, bool compress_tails) noexcept
        : keys_(input_keys), scratch_(work_space), compact_(compress_tails) {}

    /** Prepare a sorted permutation, reject repeats and bound all count arithmetic. */
    [[nodiscard]] constexpr succinct_plan prepare() const {
        if (auto const issue = planning_error(keys_.size(), scratch_.size())) {
            return {.failure = issue};
        }
        auto const key_order = scratch_.first(keys_.size());
        std::size_t total_bytes = 0;
        for (std::size_t key_index = 0; key_index < keys_.size(); ++key_index) {
            if (keys_[key_index].size() > bit_vector_view::npos - total_bytes) {
                return {.failure = error::overflow};
            }
            total_bytes += keys_[key_index].size();
            key_order[key_index] = key_index;
        }
        auto const less_key = [&](std::size_t left_index, std::size_t right_index) {
            return keys_[left_index] < keys_[right_index];
        };
        if (!key_order.empty() && !std::ranges::is_sorted(key_order, less_key)) {
            std::ranges::make_heap(key_order, less_key);
            std::ranges::sort_heap(key_order, less_key);
        }
        for (std::size_t key_index = 1; key_index < key_order.size(); ++key_index) {
            if (keys_[key_order[key_index - 1]] == keys_[key_order[key_index]]) {
                return {.failure = error::conflict};
            }
        }
        return walk<false>({});
    }

    /** Trim checked output capacities and publish all columns without further fallible operations.
     */
    [[nodiscard]] constexpr succinct_tables emit(succinct_sizes const& node_sizes,
                                                 succinct_storage output_tables) const {
        output_tables.topology = output_tables.topology.first(node_sizes.topology_words);
        output_tables.labels = output_tables.labels.first(node_sizes.labels);
        output_tables.terminals = output_tables.terminals.first(node_sizes.terminal_words);
        output_tables.ids = output_tables.ids.first(node_sizes.records);
        if (!output_tables.topology_rank.empty()) {
            output_tables.topology_rank =
                output_tables.topology_rank.first(node_sizes.topology_words);
        }
        if (!output_tables.terminal_rank.empty()) {
            output_tables.terminal_rank =
                output_tables.terminal_rank.first(node_sizes.terminal_words);
        }
        output_tables.tail_offsets = output_tables.tail_offsets.first(node_sizes.tail_offsets);
        output_tables.tails = output_tables.tails.first(node_sizes.tails);
        std::ranges::fill(output_tables.topology, 0);
        std::ranges::fill(output_tables.terminals, 0);
        if (compact_) {
            output_tables.tail_offsets[0] = 0;
        }
        static_cast<void>(walk<true>(output_tables));
        ranks(output_tables.topology, output_tables.topology_rank);
        ranks(output_tables.terminals, output_tables.terminal_rank);
        return {
            .topology = output_tables.topology,
            .labels = output_tables.labels,
            .terminals = output_tables.terminals,
            .ids = output_tables.ids,
            .topology_rank = output_tables.topology_rank,
            .terminal_rank = output_tables.terminal_rank,
            .tail_offsets = output_tables.tail_offsets,
            .tails = output_tables.tails,
        };
    }
};

/** Confirm all optional and mandatory columns before publication. */
constexpr bool fits(succinct_storage output_tables, succinct_sizes const& required_sizes) noexcept {
    return output_tables.topology.size() >= required_sizes.topology_words &&
           output_tables.labels.size() >= required_sizes.labels &&
           output_tables.terminals.size() >= required_sizes.terminal_words &&
           output_tables.ids.size() >= required_sizes.records &&
           (output_tables.topology_rank.empty() ||
            output_tables.topology_rank.size() >= required_sizes.topology_words) &&
           (output_tables.terminal_rank.empty() ||
            output_tables.terminal_rank.size() >= required_sizes.terminal_words) &&
           output_tables.tail_offsets.size() >= required_sizes.tail_offsets &&
           output_tables.tails.size() >= required_sizes.tails;
}

/** Check exact word counts, canonical high bits and the optional rank column. */
constexpr bool checked_words(std::span<std::uint64_t const> word_data,
                             std::span<std::size_t const> rank_data,
                             std::size_t bit_count) noexcept {
    if (word_data.size() != bit_vector_view::word_count(bit_count)) {
        return false;
    }
    if (bit_count % 64 != 0 && (word_data.back() >> (bit_count % 64)) != 0) {
        return false;
    }
    if (rank_data.empty()) {
        return true;
    }
    if (rank_data.size() != word_data.size()) {
        return false;
    }
    std::size_t total_bits = 0;
    for (std::size_t word_index = 0; word_index < word_data.size(); ++word_index) {
        if (rank_data[word_index] != total_bits) {
            return false;
        }
        total_bits += static_cast<std::size_t>(std::popcount(word_data[word_index]));
    }
    return true;
}

/** Establish exact extents and a one-to-one mapping to external records. */
constexpr bool checked_records(succinct_tables const& input_tables, std::size_t key_count,
                               std::span<std::size_t> seen_records) noexcept {
    auto const node_count = input_tables.labels.size() + 1;
    if (input_tables.ids.size() != key_count || key_count > node_count ||
        !checked_words(input_tables.topology, input_tables.topology_rank,
                       louds_bits(input_tables.labels.size())) ||
        !checked_words(input_tables.terminals, input_tables.terminal_rank, node_count)) {
        return false;
    }
    std::ranges::fill(seen_records, 0);
    for (auto const input_id : input_tables.ids) {
        if (input_id >= key_count || seen_records[input_id] != 0) {
            return false;
        }
        seen_records[input_id] = 1;
    }
    auto const offsets_view = input_tables.tail_offsets;
    if (offsets_view.empty()) {
        return input_tables.tails.empty();
    }
    return offsets_view.size() == key_count + 1 && offsets_view[0] == 0 &&
           offsets_view.back() == input_tables.tails.size() && std::ranges::is_sorted(offsets_view);
}

/** Consume one group of strictly ordered sibling labels. */
constexpr bool checked_children(bit_vector_view const& node_degrees,
                                std::span<std::uint8_t const> input_labels, std::size_t node_index,
                                std::size_t& edge_index) noexcept {
    auto const first_edge = edge_index;
    while (node_degrees.test(node_index + edge_index)) {
        if (edge_index == input_labels.size()) {
            return false;
        }
        if (edge_index != first_edge && input_labels[edge_index - 1] >= input_labels[edge_index]) {
            return false;
        }
        ++edge_index;
    }
    return true;
}

/** Validate the queue at every node, rather than merely counting the ones. */
constexpr bool checked_shape(succinct_tables const& input_tables,
                             std::size_t& leaf_total) noexcept {
    auto const edge_count = input_tables.labels.size();
    bit_vector_view const node_degrees{input_tables.topology, louds_bits(edge_count)};
    bit_vector_view const terminal_flags{input_tables.terminals, edge_count + 1};
    std::size_t edge_index = 0;
    std::size_t terminal_id = 0;
    for (std::size_t node_index = 0; node_index <= edge_count; ++node_index) {
        if (node_index > edge_index) {
            return false;
        }
        auto const first_edge = edge_index;
        if (!checked_children(node_degrees, input_tables.labels, node_index, edge_index)) {
            return false;
        }
        auto const is_leaf = first_edge == edge_index;
        if (is_leaf) {
            ++leaf_total;
        }
        if (terminal_flags.test(node_index)) {
            if (terminal_id == input_tables.ids.size()) {
                return false;
            }
            if (!is_leaf && !input_tables.tail_offsets.empty() &&
                input_tables.tail_offsets[terminal_id] !=
                    input_tables.tail_offsets[terminal_id + 1]) {
                return false;
            }
            ++terminal_id;
        } else if (is_leaf && node_index != 0) {
            return false;
        }
    }
    // Reaching node E requires at least E edges. checked_children rejects any excess.
    // Keep the final equality as a consistency check alongside the terminal count.
    return edge_index == edge_count && terminal_id == input_tables.ids.size();
}
}  // namespace detail

/**
 Size the ordinal permutation and iterative breadth-first queue.
 @param key_count Number of input records.
 @return Four size entries per record or an overflow error.
*/
[[nodiscard]] inline boost::system::result<std::size_t> succinct_workspace_size(
    std::size_t key_count) noexcept {
    auto const required_words = detail::succinct_work_words(key_count);
    if (required_words == bit_vector_view::npos) {
        return error::overflow;
    }
    return required_words;
}

/**
 Plan exact table lengths without moving input records.

 Sorted keys take linear time in their byte count plus their number.
 Otherwise add O(N log N) key comparisons on a permutation of N ordinals.
 @pre Workspace does not overlap the input.
 @param input_keys Distinct byte strings in record order.
 @param work_space Scratch entries given by `succinct_workspace_size`.
 @param compress_tails Save the remaining bytes of a unique key in the tail pool.
 @return Required column lengths or a conflict, capacity or overflow error.
*/
[[nodiscard]] inline boost::system::result<succinct_sizes> succinct_requirements(
    std::span<std::string_view const> input_keys, std::span<std::size_t> work_space,
    bool compress_tails = false) {
    auto const plan_data =
        detail::succinct_builder(input_keys, work_space, compress_tails).prepare();
    if (plan_data.failure.has_value()) {
        return *plan_data.failure;
    }
    return plan_data.sizes;
}

namespace trees {
/** Translate a validated unary degree sequence with no artificial parent. */
template <>
struct layout_traits<louds_layout> {
    /**
     Enumerate a node's children using at most two zero selects.
     @pre The vector encodes a valid tree containing the node.
     @param node_degrees Topology bits.
     @param node_index Zero-based breadth-first position.
     @return Half-open interval of child positions.
    */
    [[nodiscard]] static constexpr std::pair<std::size_t, std::size_t> children(
        bit_vector_view const& node_degrees, std::size_t node_index) noexcept {
        auto const begin_bit = node_index == 0 ? 0 : node_degrees.select0(node_index - 1) + 1;
        auto const end_bit = node_degrees.select0(node_index);
        return {begin_bit - node_index + 1, end_bit - node_index + 1};
    }

    /**
     Find a parent using one set-bit select.
     @pre The vector encodes a valid tree containing the nonroot node.
     @param node_degrees Topology bits.
     @param node_index Nonzero breadth-first position.
     @return Parent position.
    */
    [[nodiscard]] static constexpr std::size_t parent(bit_vector_view const& node_degrees,
                                                      std::size_t node_index) noexcept {
        return node_degrees.select1(node_index - 1) - (node_index - 1);
    }
};

/** Map a retained terminal to an input record. */
template <>
struct storage_traits<succinct_storage> {
    /**
     Read the input ordinal at a known terminal.
     @pre The node is terminal in the validated bitmap.
     @param terminal_flags One bit per node.
     @param input_ids Input ordinals in terminal order.
     @param node_index Breadth-first node position.
     @return Original record ordinal.
    */
    [[nodiscard]] static constexpr std::size_t record_id(bit_vector_view const& terminal_flags,
                                                         std::span<std::size_t const> input_ids,
                                                         std::size_t node_index) noexcept {
        return input_ids[terminal_flags.rank1(node_index)];
    }
};
}  // namespace trees

/** An immutable index over borrowed records and validated byte tables. */
template <class T>
class basic_succinct_trie_view;

namespace detail {
template <class T>
class succinct_cursor;

/** Supply forward traversal operators usable during constant evaluation. */
template <class T>
using succinct_iterator_interface =
    boost::stl_interfaces::v1::iterator_interface<succinct_cursor<T>, std::forward_iterator_tag,
                                                  std::remove_cv_t<T>, T const&, T const*>;

/** Multipass traversal of a subtree or ancestors matching a prefix. */
template <class T>
class succinct_cursor : public succinct_iterator_interface<T> {
    /** Named view retained for traversal. */
    basic_succinct_trie_view<T> const* owner_{};
    /** Current terminal or candidate. */
    std::size_t node_{};
    /** Subtree bound for enumeration or current query depth. */
    std::size_t boundary_{};
    /** Input bytes borrowed only by common-prefix iteration. */
    std::string_view query_{};
    /** Walk down one path instead of enumerating all descendants. */
    bool ancestors_{};

    /** Advance a preorder traversal within the selected subtree. */
    constexpr bool preorder_step() noexcept {
        using layout_ops = trees::layout_traits<louds_layout>;
        auto const node_children = layout_ops::children(owner_->degrees_, node_);
        if (node_children.first != node_children.second) {
            node_ = node_children.first;
            return true;
        }
        while (node_ != boundary_) {
            auto const edge_bit = owner_->degrees_.select1(node_ - 1);
            if (owner_->degrees_.test(edge_bit + 1)) {
                ++node_;
                return true;
            }
            node_ = edge_bit - (node_ - 1);
        }
        return false;
    }

    /** Follow the next byte along the requested search path. */
    constexpr bool ancestor_step() noexcept {
        if (boundary_ == query_.size()) {
            return false;
        }
        node_ = owner_->child(node_, trees::topology_traits<byte_trie>::symbol(query_, boundary_));
        ++boundary_;
        return node_ != bit_vector_view::npos;
    }

    /** Search forward until reaching a matching terminal or the end. */
    constexpr void seek(bool skip_current) noexcept {
        do {
            if (!skip_current && owner_->flags_.test(node_) &&
                (!ancestors_ || owner_->matches(node_, query_.substr(boundary_), false))) {
                return;
            }
            skip_current = false;
        } while (ancestors_ ? ancestor_step() : preorder_step());
        owner_ = nullptr;
    }

public:
    /** Retain the interface's postfix operation alongside prefix increment. */
    using succinct_iterator_interface<T>::operator++;
    /** End position. */
    constexpr succinct_cursor() = default;

    /** Start at one subtree or along a query path. */
    constexpr succinct_cursor(basic_succinct_trie_view<T> const& input_view, std::size_t root_index,
                              std::string_view search_key, bool ancestors_only) noexcept
        : owner_(std::addressof(input_view)),
          node_(root_index),
          boundary_(root_index),
          query_(search_key),
          ancestors_(ancestors_only) {
        seek(false);
    }

    /** Read an original record. */
    constexpr T const& operator*() const noexcept { return *owner_->record(node_); }

    /** Retain constexpr member access even when the interface's pointer helper is runtime only. */
    constexpr T const* operator->() const noexcept { return owner_->record(node_); }

    /** Advance to a matching terminal. */
    constexpr succinct_cursor& operator++() noexcept {
        seek(true);
        return *this;
    }

    /** Compare positions within a range or two end iterators. */
    constexpr bool operator==(succinct_cursor const& other_cursor) const noexcept {
        return owner_ == other_cursor.owner_ &&
               ((owner_ == nullptr) || node_ == other_cursor.node_);
    }
};
}  // namespace detail

/**
 Inspect a static set of byte strings using level-order unary degree sequences.

 Borrowed tables and records must remain unchanged and alive. Iterators
 additionally borrow this view. A record can represent a prefix with children.
 All records are visited in unsigned byte order. Readers need no shared scratch.

 @tparam T External record, never copied or default-constructed by this view.
*/
template <class T>
class basic_succinct_trie_view : public std::ranges::view_interface<basic_succinct_trie_view<T>> {
    friend class detail::succinct_cursor<T>;
    template <auto const&, bool>
    friend class static_trie;
    friend struct detail::succinct_access;
    /** Validated table extents. */
    succinct_tables tables_;
    /** Records in original input order. */
    std::span<T const> records_;
    /** One run per node. */
    bit_vector_view degrees_;
    /** Terminal flags. */
    bit_vector_view flags_;
    /** Number of structural leaves. */
    std::size_t leaves_;

    /** Adopt arrays from the builder or validator. */
    constexpr basic_succinct_trie_view(succinct_tables input_tables,
                                       std::span<T const> input_records,
                                       std::size_t leaf_count) noexcept
        : tables_(input_tables),
          records_(input_records),
          degrees_(detail::succinct_access::bits(input_tables.topology,
                                                 detail::louds_bits(input_tables.labels.size()),
                                                 input_tables.topology_rank)),
          flags_(detail::succinct_access::bits(
              input_tables.terminals, input_tables.labels.size() + 1, input_tables.terminal_rank)),
          leaves_(leaf_count) {}

    /** Navigation of a checked topology. */
    using layout_ops = trees::layout_traits<louds_layout>;
    /** Byte interpretation is independent of the physical layout. */
    using topology_ops = trees::topology_traits<byte_trie>;
    /** No node in a well-formed tree can have this index. */
    static constexpr std::size_t absent = bit_vector_view::npos;

    /** Find the first child with the requested symbol. */
    [[nodiscard]] constexpr std::size_t child(std::size_t node_index,
                                              std::uint8_t next_label) const noexcept {
        auto const [first_node, last_node] = layout_ops::children(degrees_, node_index);
        auto low_node = first_node;
        auto high_node = last_node;
        while (low_node < high_node) {
            auto const mid_node = low_node + ((high_node - low_node) / 2);
            auto const edge_label = tables_.labels[mid_node - 1];
            if (edge_label == next_label) {
                return mid_node;
            }
            if (edge_label < next_label) {
                low_node = mid_node + 1;
            } else {
                high_node = mid_node;
            }
        }
        return absent;
    }

    /** Return any remaining literal bytes for this terminal. */
    [[nodiscard]] constexpr std::span<std::uint8_t const> tail(
        std::size_t node_index) const noexcept {
        if (tables_.tail_offsets.empty()) {
            return {};
        }
        auto const terminal_id = flags_.rank1(node_index);
        auto const first_byte = tables_.tail_offsets[terminal_id];
        return tables_.tails.subspan(first_byte,
                                     tables_.tail_offsets[terminal_id + 1] - first_byte);
    }

    /** Check a literal suffix against the corresponding query slice. */
    [[nodiscard]] constexpr bool matches(std::size_t node_index, std::string_view query_rest,
                                         bool partial_tail) const noexcept {
        auto const tail_bytes = tail(node_index);
        if (!partial_tail && tail_bytes.size() > query_rest.size()) {
            return false;
        }
        auto const byte_count = (std::min)(query_rest.size(), tail_bytes.size());
        for (std::size_t byte_index = 0; byte_index < byte_count; ++byte_index) {
            if (tail_bytes[byte_index] != topology_ops::symbol(query_rest, byte_index)) {
                return false;
            }
        }
        return true;
    }

    /** Locate an original record for a known terminal. */
    [[nodiscard]] constexpr T const* record(std::size_t node_index) const noexcept {
        auto const input_id =
            trees::storage_traits<succinct_storage>::record_id(flags_, tables_.ids, node_index);
        return std::addressof(records_[input_id]);
    }

public:
    /** Original record type, including its qualifiers. */
    using stored_type = T;
    /** Value of a terminal record in lexical order. */
    using value_type = std::remove_cv_t<stored_type>;
    /** Keys are byte sequences, including any embedded zeros. */
    using key_type = std::string_view;
    /** Counts and indices. */
    using size_type = std::size_t;
    /** Independent forward read access. */
    using const_iterator = detail::succinct_cursor<T>;
    /** The immutable view has only constant iterators. */
    using iterator = const_iterator;
    /** Signed distance between terminal positions. */
    using difference_type = std::iter_difference_t<const_iterator>;
    /** Read-only reference to a stored record. */
    using reference = std::iter_reference_t<iterator>;
    /** A constant binding exposes the same records. */
    using const_reference = reference;
    /** A terminal sequence referring to the view. */
    using range_type = std::ranges::subrange<const_iterator>;

    /**
     Build a dictionary over externally owned records.

     This uses the same sizing pass as `succinct_requirements`. No destination
     changes on failure. Scratch can change even on failure.
     @pre Writable spans are disjoint from each other and all inputs.
     @param input_keys Distinct unsigned byte strings.
     @param input_records Corresponding records in input order.
     @param output_tables Buffers, with nonempty optional columns requesting their construction.
     @param work_space Scratch measured by `succinct_workspace_size`.
     @return A borrowed view or an input, conflict, overflow or capacity error.
    */
    [[nodiscard]] static boost::system::result<basic_succinct_trie_view> build(
        std::span<key_type const> input_keys, std::span<T const> input_records,
        succinct_storage output_tables, std::span<std::size_t> work_space) {
        if (input_keys.size() != input_records.size()) {
            return error::invalid_parameters;
        }
        detail::succinct_builder const tree_builder(input_keys, work_space,
                                                    !output_tables.tail_offsets.empty());
        auto const plan_data = tree_builder.prepare();
        if (plan_data.failure.has_value()) {
            return *plan_data.failure;
        }
        if (!detail::fits(output_tables, plan_data.sizes)) {
            return error::insufficient_capacity;
        }
        return basic_succinct_trie_view(tree_builder.emit(plan_data.sizes, output_tables),
                                        input_records, plan_data.leaves);
    }

    /**
     Validate and borrow exact native table extents in linear time.
     @pre Writable scratch does not overlap any input.
     @param input_records Records in original order.
     @param input_tables Exact read-only spans, possibly with rank and tail columns.
     @param work_space At least one scratch index per record to check the permutation.
     @return A view or a capacity, overflow or invalid state error.
    */
    [[nodiscard]] static boost::system::result<basic_succinct_trie_view> bind(
        std::span<T const> input_records, succinct_tables input_tables,
        std::span<std::size_t> work_space) noexcept {
        if (auto const issue = detail::binding_error(input_tables.labels.size(),
                                                     input_records.size(), work_space.size())) {
            return *issue;
        }
        std::size_t leaf_total = 0;
        if (!detail::checked_records(input_tables, input_records.size(),
                                     work_space.first(input_records.size())) ||
            !detail::checked_shape(input_tables, leaf_total)) {
            return error::invalid_state;
        }
        return basic_succinct_trie_view(input_tables, input_records, leaf_total);
    }

    /** Recover the exact table extents.
     @return Borrowed table descriptors.
    */
    [[nodiscard]] constexpr succinct_tables tables() const noexcept { return tables_; }

    /** Count terminal records.
     @return Number of input keys.
    */
    [[nodiscard]] constexpr size_type size() const noexcept { return records_.size(); }

    /** Inspect the fixed extent.
     @return Number of input keys.
    */
    [[nodiscard]] constexpr size_type capacity() const noexcept { return size(); }

    /** Inspect dictionary emptiness.
     @return Whether the root represents an empty dictionary.
    */
    [[nodiscard]] constexpr bool empty() const noexcept { return records_.empty(); }

    /** Count physical nodes.
     @return Number of nodes including the root.
    */
    [[nodiscard]] constexpr size_type node_count() const noexcept { return flags_.size(); }

    /** Count childless physical nodes.
     @return Number of leaves, including the empty root if present.
    */
    [[nodiscard]] constexpr size_type leaf_count() const noexcept { return leaves_; }

    /** Match an entire byte sequence.
     @param input_key Bytes to look up.
     @return A borrowed record or null.
    */
    [[nodiscard]] constexpr T const* find(key_type input_key) const noexcept {
        std::size_t node_index = 0;
        for (std::size_t byte_index = 0;; ++byte_index) {
            if (flags_.test(node_index)) {
                auto const suffix_size = tail(node_index).size();
                if (suffix_size != 0 || byte_index == input_key.size()) {
                    auto const query_rest = input_key.substr(byte_index);
                    return query_rest.size() == suffix_size &&
                                   matches(node_index, query_rest, false)
                               ? record(node_index)
                               : nullptr;
                }
            }
            if (byte_index == input_key.size()) {
                return nullptr;
            }
            node_index = child(node_index, topology_ops::symbol(input_key, byte_index));
            if (node_index == absent) {
                return nullptr;
            }
        }
    }

    /** Find the longest stored prefix.
     @param input_key Bytes to search.
     @return A borrowed record or null.
    */
    [[nodiscard]] constexpr T const* longest_prefix(key_type input_key) const noexcept {
        T const* last_hit = nullptr;
        for (auto const& input_record : common_prefixes(input_key)) {
            last_hit = std::addressof(input_record);
        }
        return last_hit;
    }

    /** Recover a key in caller storage.
     @param record_index Original input ordinal.
     @param key_output Disjoint destination for the exact bytes without a terminator.
     @return A view into the output or an error without changing the output.
    */
    [[nodiscard]] boost::system::result<key_type> reverse_lookup(
        size_type record_index, std::span<char> key_output) const noexcept {
        if (record_index >= size()) {
            return error::invalid_parameters;
        }
        auto const found_id = std::ranges::find(tables_.ids, record_index);
        auto const terminal_id = static_cast<std::size_t>(found_id - tables_.ids.begin());
        auto const node_index = flags_.select1(terminal_id);
        auto const tail_bytes = tail(node_index);
        std::size_t path_size = 0;
        for (auto node_id = node_index; node_id != 0;
             node_id = layout_ops::parent(degrees_, node_id)) {
            ++path_size;
        }
        if (path_size > key_output.size() || tail_bytes.size() > key_output.size() - path_size) {
            return error::insufficient_capacity;
        }
        auto next_byte = path_size;
        for (auto node_id = node_index; node_id != 0;
             node_id = layout_ops::parent(degrees_, node_id)) {
            key_output[--next_byte] = static_cast<char>(tables_.labels[node_id - 1]);
        }
        next_byte = path_size;
        for (auto const input_byte : tail_bytes) {
            key_output[next_byte++] = static_cast<char>(input_byte);
        }
        if (next_byte == 0) {
            return key_type{};
        }
        return key_type{key_output.data(), next_byte};
    }

    /** Enumerate stored keys extending a prefix.
     @param input_key Byte prefix consumed immediately.
     @return A range in unsigned byte order borrowing this view.
    */
    [[nodiscard]] constexpr range_type prefix_range(key_type input_key) const& noexcept {
        std::size_t node_index = 0;
        for (std::size_t byte_index = 0; byte_index < input_key.size(); ++byte_index) {
            if (flags_.test(node_index) && !tail(node_index).empty()) {
                auto const query_rest = input_key.substr(byte_index);
                if (tail(node_index).size() < query_rest.size() ||
                    !matches(node_index, query_rest, true)) {
                    return {};
                }
                break;
            }
            node_index = child(node_index, topology_ops::symbol(input_key, byte_index));
            if (node_index == absent) {
                return {};
            }
        }
        return range_type{const_iterator{*this, node_index, {}, false}, end()};
    }

    /** Enumerate stored prefixes of a query.
     @param input_key Bytes that must outlive the range.
     @return A shortest-first range borrowing the query and this view.
    */
    [[nodiscard]] constexpr range_type common_prefixes(key_type input_key) const& noexcept {
        return range_type{const_iterator{*this, 0, input_key, true}, end()};
    }

    /** Begin lexical enumeration.
     @return The first terminal or end.
    */
    [[nodiscard]] constexpr const_iterator begin() const& noexcept {
        return const_iterator{*this, 0, {}, false};
    }

    /** Finish lexical enumeration.
     @return The past-the-end position.
    */
    [[nodiscard]] constexpr const_iterator end() const& noexcept { return {}; }

    /** Begin lexical enumeration.
     @return The first terminal or end.
    */
    [[nodiscard]] constexpr const_iterator cbegin() const& noexcept { return begin(); }

    /** Finish lexical enumeration.
     @return The past-the-end position.
    */
    [[nodiscard]] constexpr const_iterator cend() const& noexcept { return end(); }

    /** Prevent borrowing a temporary view. */
    [[nodiscard]] range_type prefix_range(key_type) const&& = delete;
    /** Prevent borrowing a temporary view. */
    [[nodiscard]] range_type common_prefixes(key_type) const&& = delete;
    /** Prevent borrowing a temporary view. */
    [[nodiscard]] const_iterator begin() const&& = delete;
    /** Prevent borrowing a temporary view. */
    [[nodiscard]] const_iterator end() const&& = delete;
    /** Prevent borrowing a temporary view. */
    [[nodiscard]] const_iterator cbegin() const&& = delete;
    /** Prevent borrowing a temporary view. */
    [[nodiscard]] const_iterator cend() const&& = delete;
};

namespace detail {
/** Bind only the immutable byte trie option pack. */
template <class T, class Pack, class... Options>
    requires configuration<Pack, byte_trie, compact_nodes, immutable_growth> &&
             std::same_as<effective_choice<typename Pack::layout_type, louds_layout>,
                          louds_layout> &&
             std::same_as<effective_choice<typename Pack::storage_type, succinct_storage>,
                          succinct_storage> &&
             (common_option<Options> && ...)
struct tree_choice<T, Pack, Options...> {
    /** Canonical read-only type. */
    using type = basic_succinct_trie_view<T>;
};

/** Expose the immutable selection to generic tree traits. */
template <class T>
struct tree_model<basic_succinct_trie_view<T>> {
    /** Unsigned byte decisions. */
    using topology_type = byte_trie;
    /** Retained topology bits and terminal references. */
    using materialization_type = compact_nodes;
    /** Construction precedes binding. */
    using growth_type = immutable_growth;
    /** Unary degrees in breadth-first order. */
    using layout_type = louds_layout;
    /** Independent typed spans. */
    using store_type = succinct_storage;
    /** Effective native table format. */
    using storage_type = store_type;
    /** No commitment function. */
    using reduction_type = void;
};
}  // namespace detail

/**
 Keep exact native arrays for a compile-time dictionary without self-references.

 A named image can lend views to readers. Copies own independent arrays.
 Construct the view from the copy to refer to its records.

 @tparam Keys Reference to a constant array of distinct string views.
 @tparam CompressTails Keep literal singleton suffixes.
*/
template <auto const& Keys, bool CompressTails>
class static_trie {
    // The array is borrowed during constant evaluation. No input is copied into the image.
    /** Constant input for both planning and table emission. */
    static constexpr auto const& source_keys = Keys;
    static constexpr auto work_words = detail::succinct_work_words(source_keys.size());
    static_assert(work_words != bit_vector_view::npos, "Dictionary workspace size overflow");
    /** The queue and permutation exist only while compiling. */
    using scratch_type = std::array<std::size_t, work_words>;
    /** Compile the exact dimensions before declaring any data members. */
    static constexpr auto plan_data = [] {
        scratch_type work_space{};
        return detail::succinct_builder(source_keys, work_space, CompressTails).prepare();
    }();
    static_assert(!plan_data.failure.has_value(),
                  "Static dictionary requires unique keys and representable sizes");
    /** One word per group of topology bits. */
    std::array<std::uint64_t, plan_data.sizes.topology_words> degrees_{};
    /** Symbols of the physical transitions. */
    std::array<std::uint8_t, plan_data.sizes.labels> labels_{};
    /** Terminal flags. */
    std::array<std::uint64_t, plan_data.sizes.terminal_words> terminals_{};
    /** Map terminal order to input order. */
    std::array<std::size_t, source_keys.size()> ids_{};
    /** Topology prefix directory. */
    std::array<std::size_t, plan_data.sizes.topology_words> topology_rank_{};
    /** Terminal prefix directory. */
    std::array<std::size_t, plan_data.sizes.terminal_words> terminal_rank_{};
    /** Optional boundaries of literal suffixes. */
    std::array<std::size_t, plan_data.sizes.tail_offsets> tail_offsets_{};
    /** Optional remaining bytes at childless nodes. */
    std::array<std::uint8_t, plan_data.sizes.tails> tails_{};
    /** Original ordinals, addressable just like borrowed payloads. */
    std::array<std::size_t, source_keys.size()> records_{};

public:
    /** Generate all bytes and ordinal mappings during translation. */
    consteval static_trie() {
        scratch_type work_space{};
        detail::succinct_builder const tree_builder(source_keys, work_space, CompressTails);
        auto const prepared_plan = tree_builder.prepare();
        succinct_storage const output_tables{
            .topology = degrees_,
            .labels = labels_,
            .terminals = terminals_,
            .ids = ids_,
            .topology_rank = topology_rank_,
            .terminal_rank = terminal_rank_,
            .tail_offsets = tail_offsets_,
            .tails = tails_,
        };
        static_cast<void>(tree_builder.emit(prepared_plan.sizes, output_tables));
        for (std::size_t input_id = 0; input_id < records_.size(); ++input_id) {
            records_[input_id] = input_id;
        }
    }

    /**
     Lend a view of this instance in constant time.
     @return A dictionary whose records are the zero-based input positions.
    */
    [[nodiscard]] constexpr basic_succinct_trie_view<std::size_t> view() const& noexcept {
        succinct_tables const input_tables{
            .topology = degrees_,
            .labels = labels_,
            .terminals = terminals_,
            .ids = ids_,
            .topology_rank = topology_rank_,
            .terminal_rank = terminal_rank_,
            .tail_offsets = tail_offsets_,
            .tails = tails_,
        };
        return basic_succinct_trie_view<std::size_t>(input_tables, records_, plan_data.leaves);
    }

    /** A temporary image cannot lend its arrays. */
    [[nodiscard]] basic_succinct_trie_view<std::size_t> view() const&& = delete;
};

/**
 Compile a fixed dictionary with input ordinals as records.
 @tparam Keys Reference to a constant array of distinct string views.
 @tparam CompressTails Retain the literal remainder of singleton paths.
 @return An exact, relocatable object with an lvalue `view()` member.
*/
template <auto const& Keys, bool CompressTails = false>
[[nodiscard]] consteval auto make_static_trie() {
    return static_trie<Keys, CompressTails>{};
}
}  // namespace webcpp::intrusive
#endif
