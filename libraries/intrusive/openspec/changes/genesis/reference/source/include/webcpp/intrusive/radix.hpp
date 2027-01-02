// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Compressed binary prefix index with external slots and payloads. */
#ifndef WEBCPP_INTRUSIVE_RADIX_HPP
#define WEBCPP_INTRUSIVE_RADIX_HPP

#include <webcpp/intrusive/config.hpp>

#include <algorithm>
#include <array>
#include <boost/iterator/iterator_facade.hpp>
#include <boost/system/result.hpp>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <ranges>
#include <span>
#include <type_traits>
#include <utility>
#include <webcpp/intrusive/algorithm/prefix.hpp>
#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/trees/operations.hpp>
#include <webcpp/intrusive/trees/traits.hpp>

namespace webcpp::intrusive {
/**
    Store a binary prefix of variable length in a fixed-width byte buffer.

    The default order visits the high bit first. Bits after `bits` do not participate in
   comparisons, even in a partial byte. A zero-length key matches every query in a longest-prefix
   search.

    @tparam Bytes Storage width in bytes. Eight times this width must fit in `std::size_t`.
*/
template <std::size_t Bytes>
struct radix_key {
    static_assert(Bytes <= std::numeric_limits<std::size_t>::max() / 8);
    std::array<std::uint8_t, Bytes> data{};  ///< Prefix bytes, including leading zeros.
    std::size_t bits = 0;                    ///< Number of significant bits, at most 8 * Bytes.
};

/**
    Hold one terminal, split point or free slot of a compressed binary radix index.

    An occupied slot stores the entire prefix. Its links are indices for zero and one branches, with
    the largest `Index` reserved for an absent branch. A terminal can have descendants. A free
    slot uses its first link for the next free index.

    @tparam T Type of the caller-owned record.
    @tparam Bytes Width of the prefix buffer in bytes.
    @tparam Index Unsigned link type with an all-ones sentinel.
*/
template <class T, std::size_t Bytes, std::unsigned_integral Index = std::size_t>
    requires(!std::same_as<Index, bool> && std::same_as<Index, std::remove_cv_t<Index>>)
struct radix_slot {
    radix_key<Bytes> prefix;       ///< Complete prefix of this occupied slot.
    std::array<Index, 2> links{};  ///< Child indices for zero and one bits.
    T* record = nullptr;           ///< Borrowed terminal value or null at an internal split.
};

/**
 Copy a byte range into a bounded key.
 @tparam Bytes Maximum width in octets.
 @tparam Range Random-access range of octets.
 @param key_data Significant input bytes, including embedded zero bytes.
 @return Copied full-byte label or a capacity error.
*/
template <std::size_t Bytes, detail::octets Range>
[[nodiscard]] boost::system::result<radix_key<Bytes>> make_radix_key(Range const& key_data) {
    auto const byte_count = std::ranges::size(key_data);
    if (byte_count > Bytes) {
        return error::insufficient_capacity;
    }
    radix_key<Bytes> path_key{};
    for (std::size_t byte_id = 0; byte_id < byte_count; ++byte_id) {
        path_key.data[byte_id] = detail::octet_at(key_data, byte_id);
    }
    path_key.bits = static_cast<std::size_t>(byte_count) * 8;
    return path_key;
}

/**
 Bound the slots for distinct labels with no reserved root.
 @tparam Index Unsigned link type.
 @param terminal_count Maximum records to index.
 @return Zero or twice the count less one, checked against the sentinel.
*/
template <std::unsigned_integral Index = std::size_t>
    requires(!std::same_as<Index, bool> && std::same_as<Index, std::remove_cv_t<Index>>)
[[nodiscard]] boost::system::result<std::size_t> radix_capacity(
    std::size_t terminal_count) noexcept {
    constexpr auto max_count = static_cast<std::size_t>(std::numeric_limits<Index>::max());
    if (terminal_count == 0) {
        return 0u;
    }
    if (terminal_count > (max_count / 2) + 1) {
        return error::overflow;
    }
    return terminal_count + (terminal_count - 1);
}

/**
 Bind an array of prefix records.
 @tparam T Borrowed value type.
 @tparam Bytes Label width.
 @tparam Index Unsigned link type.
*/
template <class T, std::size_t Bytes, std::unsigned_integral Index = std::size_t>
    requires(!std::same_as<Index, bool> && std::same_as<Index, std::remove_cv_t<Index>>)
struct radix_aos {
    /** Physical link. */
    using index_type = Index;
    /** Maximum key bytes. */
    static constexpr std::size_t width = Bytes;
    /** Exclusive slot array. */
    std::span<radix_slot<T, Bytes, Index>> slots;

    /**
 Report the slot count.
 @return Number of slots in the span.
*/
    [[nodiscard]] constexpr std::size_t size() const noexcept { return slots.size(); }

    /**
 A single span always has consistent field lengths.
 @return True for every row binding.
*/
    [[nodiscard]] constexpr bool valid() const noexcept { return true; }
};

/**
 Bind disjoint columns of equal length.
 @tparam T Borrowed value type.
 @tparam Bytes Label width.
 @tparam Index Unsigned link type.
*/
template <class T, std::size_t Bytes, std::unsigned_integral Index = std::size_t>
    requires(!std::same_as<Index, bool> && std::same_as<Index, std::remove_cv_t<Index>>)
struct radix_soa {
    /** Physical link. */
    using index_type = Index;
    /** Maximum key bytes. */
    static constexpr std::size_t width = Bytes;
    /** Copied labels. */
    std::span<radix_key<Bytes>> prefixes;
    /** Zero and one links. */
    std::span<std::array<Index, 2>> links;
    /** Borrowed records. */
    std::span<T*> records;

    /**
 Report the label count.
 @return Size of the prefix column.
*/
    [[nodiscard]] constexpr std::size_t size() const noexcept { return prefixes.size(); }

    /**
 Check that all columns have the same extent.
 @return True if all three spans have equal size.
*/
    [[nodiscard]] constexpr bool valid() const noexcept {
        return links.size() == size() && records.size() == size();
    }
};

namespace detail {
/** Writable references into either slot organization. */
template <class T, std::size_t Bytes, class Index>
struct radix_fields {
    /** Label of a live slot. */
    radix_key<Bytes>& prefix;
    /** Outgoing edges or a free link. */
    std::array<Index, 2>& links;
    /** Address of a live terminal. */
    T*& record;
};
}  // namespace detail

namespace trees {
/** Access the fields of one row without copying its label. */
template <class T, std::size_t Bytes, class Index>
struct storage_traits<radix_aos<T, Bytes, Index>> {
    /**
     Borrow writable fields.
     @param node_store Exclusive arena.
     @param slot_id Existing slot.
     @return References to the corresponding fields.
    */
    static constexpr auto at(radix_aos<T, Bytes, Index> node_store, Index slot_id) noexcept {
        auto& slot_ref = node_store.slots[slot_id];
        return webcpp::intrusive::detail::radix_fields<T, Bytes, Index>{
            slot_ref.prefix,
            slot_ref.links,
            slot_ref.record,
        };
    }
};

/** Access three columns without constructing a node. */
template <class T, std::size_t Bytes, class Index>
struct storage_traits<radix_soa<T, Bytes, Index>> {
    /**
     Borrow writable fields.
     @param node_store Exclusive arena.
     @param slot_id Existing slot.
     @return References to the corresponding fields.
    */
    static constexpr auto at(radix_soa<T, Bytes, Index> node_store, Index slot_id) noexcept {
        return webcpp::intrusive::detail::radix_fields<T, Bytes, Index>{
            node_store.prefixes[slot_id],
            node_store.links[slot_id],
            node_store.records[slot_id],
        };
    }
};

/** Address adjacent child links independently of the slot arrangement. */
template <>
struct layout_traits<compressed_layout> {
    /**
     Access a child link.
     @tparam Links Pair of zero and one edges.
     @param edge_pair Links belonging to a live node.
     @param right_edge True for the one edge.
     @return A reference to the incoming link of the child.
    */
    template <class Links>
    static constexpr auto& child(Links& edge_pair, bool right_edge) noexcept {
        return edge_pair[static_cast<std::size_t>(right_edge)];
    }
};

/** Retain terminal paths and fork points. */
template <>
struct materialization_traits<compressed_paths, compressed_layout> {
    /**
     Inspect both outgoing links.
     @tparam Index Physical index.
     @param edge_pair Child links.
     @return True for a structural leaf.
    */
    template <class Index>
    static constexpr bool leaf(std::array<Index, 2> const& edge_pair) noexcept {
        constexpr auto no_link = std::numeric_limits<Index>::max();
        return edge_pair[0] == no_link && edge_pair[1] == no_link;
    }
};

/** Preflight edge splits in a compressed index. */
template <>
struct growth_traits<keyed_growth, compressed_layout> {
    /**
     Count slots needed when the new label diverges before an existing label ends.
     @param matching_bits Length in common with the current node.
     @param label_bits Length of the new key.
     @return One for a new ancestor, two for a split and its terminal.
    */
    static constexpr std::size_t split_size(std::size_t matching_bits,
                                            std::size_t label_bits) noexcept {
        return matching_bits == label_bits ? 1u : 2u;
    }
};

/** Determine the extremal subtree in bitwise order. */
template <>
struct traversal_traits<compressed_paths, compressed_layout> {
    /**
     Follow the preferred child or its sibling when only one is present.
     @tparam Index Link type.
     @param edge_pair Child links.
     @param reverse_order True to select the last child.
     @return Preferred child or the absence sentinel at a leaf.
    */
    template <class Index>
    static constexpr Index extreme(std::array<Index, 2> const& edge_pair,
                                   bool reverse_order) noexcept {
        constexpr auto no_link = std::numeric_limits<Index>::max();
        return edge_pair[reverse_order] != no_link ? edge_pair[reverse_order]
                                                   : edge_pair[!reverse_order];
    }
};
}  // namespace trees

/**
    Index borrowed records by variable-length binary prefixes in external storage.

    A search follows only materialized prefixes. A common run of bits needs no intermediate slots.
    For example, two distinct full-length keys that first diverge in the final bit require two
    terminals and a single split. Inserting their shared prefix turns that split into a terminal
    without using another slot.

    The index copies prefix labels and keeps pointers to the original records. Keep records alive at
    stable addresses while indexed. Slot storage is exclusive to this index for its lifetime.
    Erasure and destruction release associations without destroying the records.

    Counts take constant time. Lookup and erasure take time linear in the significant query length
    plus one. Insertion can also copy up to two fixed-width labels into slots. All searches are
    iterative and need no additional slots for a path stack.

    @tparam T Type of externally owned record.
    @tparam Store Caller-provided records or columns.
    @tparam Bits Stateless orientation.
    @tparam Extract Optional projection of the terminal label.
*/
template <class T, class Store, class Bits, class Extract>
class radix_binding {
    static constexpr auto label_bytes = Store::width;
    using index_type = Store::index_type;
    using slot_type = radix_slot<T, label_bytes, index_type>;
    using label_type = radix_key<label_bytes>;
    static constexpr auto none = std::numeric_limits<index_type>::max();
    Store table_;
    index_type root_ = none, free_ = none;
    std::size_t used_ = 0, items_ = 0, leaves_ = 0;
    using access = trees::storage_traits<Store>;

    [[nodiscard]] auto slot_at(index_type slot_id) const noexcept {
        return access::at(table_, slot_id);
    }

    static std::size_t bit_at(label_type const& key_value, std::size_t bit_id) noexcept {
        return trees::topology_traits<binary_trie>::right(Bits{}, key_value.data, bit_id);
    }

    static std::size_t matched(label_type const& first_key, label_type const& other_key,
                               std::size_t prefix_bits) noexcept {
        return detail::match_bits(first_key.data, other_key.data, Bits{}, prefix_bits,
                                  (std::min)(first_key.bits, other_key.bits));
    }

    static bool is_leaf(auto const& node_slot) noexcept {
        return trees::materialization_traits<compressed_paths, compressed_layout>::leaf(
            node_slot.links);
    }

    index_type allocate_slot(label_type const& path_key, T* new_value) noexcept {
        auto const next_id = free_;
        auto free_slot = slot_at(next_id);
        free_ = free_slot.links[0];
        ++used_;
        free_slot.prefix = path_key;
        free_slot.links = {none, none};
        free_slot.record = new_value;
        return next_id;
    }

    void collapse(index_type& slot_id) noexcept {
        auto active_slot = slot_at(slot_id);
        if (active_slot.record || (active_slot.links[0] != none && active_slot.links[1] != none)) {
            return;
        }
        auto const old_id = slot_id;
        slot_id = active_slot.links[0] == none ? active_slot.links[1] : active_slot.links[0];
        active_slot.links[0] = free_;
        free_ = old_id;
        --used_;
    }

    [[nodiscard]] T* lookup(label_type const& path_key, bool longest_match) const noexcept {
        if (path_key.bits > 8 * label_bytes) {
            return nullptr;
        }
        T* last_value = nullptr;
        std::size_t known_bits = 0;
        for (auto slot_id = root_; slot_id != none;) {
            auto const& node_slot = slot_at(slot_id);
            known_bits = matched(node_slot.prefix, path_key, known_bits);
            if (known_bits != node_slot.prefix.bits) {
                break;
            }
            if (node_slot.record) {
                last_value = node_slot.record;
            }
            if (known_bits == path_key.bits) {
                return longest_match ? last_value : node_slot.record;
            }
            slot_id = trees::layout_traits<compressed_layout>::child(node_slot.links,
                                                                     bit_at(path_key, known_bits));
        }
        return longest_match ? last_value : nullptr;
    }

public:
    /** Externally owned record, including its qualifiers. */
    using stored_type = T;
    /** Value of a terminal in the primary sequence. */
    using value_type = std::remove_cv_t<stored_type>;
    /** Number of indexed terminals. */
    using size_type = std::size_t;
    /** Prefix type accepted by searches and updates. */
    using key_type = label_type;

    /**
        Initialize a free list in the caller-provided slots.

        @param index_slots Exclusive storage that must remain valid until index destruction. An
            empty span gives zero capacity.
        @post The index is empty after one pass over the slots.
    */
    explicit radix_binding(std::span<slot_type> index_slots) noexcept
        requires std::constructible_from<Store, std::span<slot_type>>
        : table_{index_slots} {
        clear();
    }

    /**
     Initialize the selected external arena in linear time.
     @param node_store Exclusive adapter with stable disjoint buffers.
    */
    explicit radix_binding(Store node_store) noexcept : table_(node_store) { clear(); }

    /**
     Check column lengths and link capacity without touching records.
     @return A capacity or shape error for an unusable binding.
    */
    [[nodiscard]] boost::system::result<void> status() const noexcept {
        if (!table_.valid()) {
            return error::invalid_parameters;
        }
        if (table_.size() > none) {
            return error::overflow;
        }
        return {};
    }

    /**
     Count terminals with no child.
     @return Number of structural leaves in constant time.
    */
    [[nodiscard]] std::size_t leaf_count() const noexcept { return leaves_; }

    /** A free list has one mutable handle. */
    radix_binding(radix_binding const&) = delete;
    /** Disallow sharing the same free list by assignment. */
    radix_binding& operator=(radix_binding const&) = delete;

    /**
        Release all associations in time linear in the slot capacity.

        The index leaves the records and the storage itself with their owner.
    */
    ~radix_binding() { clear(); }

    /**
        Count indexed prefixes in constant time.

        @return The number of terminals, including those that also have children.
    */
    [[nodiscard]] std::size_t size() const noexcept { return items_; }

    /**
        Measure physical storage in use.

        @return The number of occupied slots, including splits with no terminal record.
    */
    [[nodiscard]] std::size_t node_count() const noexcept { return used_; }

    /**
        Report the fixed slot budget.

        @return The number of slots supplied at construction. A new terminal may require an
            additional split slot.
    */
    [[nodiscard]] std::size_t capacity() const noexcept {
        return table_.valid() && table_.size() <= none ? table_.size() : 0;
    }

    /**
        Test for an empty index.

        @return True exactly when `size()` is zero.
    */
    [[nodiscard]] bool empty() const noexcept { return items_ == 0u; }

    /**
        Remove every association and rebuild the free list.

        This takes one pass over the full capacity. All record pointers are cleared. Prefix bytes
        can remain in unused slots.

        @post Both `size()` and `node_count()` are zero. Capacity is unchanged.
    */
    void clear() noexcept {
        root_ = free_ = none;
        used_ = items_ = leaves_ = 0;
        for (std::size_t slot_id = capacity(); slot_id > 0; --slot_id) {
            auto node_slot = slot_at(static_cast<index_type>(slot_id - 1));
            node_slot.record = nullptr;
            node_slot.links = {free_, none};
            free_ = static_cast<index_type>(slot_id - 1);
        }
    }

    /**
        Find a record with exactly the requested significant bits and length.

        @param path_key Prefix to look up.
        @return The borrowed record, or null for a miss or an excessive bit count. A shorter
            matching prefix alone gives a miss.
    */
    [[nodiscard]] T const* find(key_type const& path_key) const noexcept {
        return lookup(path_key, false);
    }

    /**
        Find the most specific indexed prefix of a key.

        An exact match wins. A zero-length terminal provides a fallback when no longer prefix
        matches.

        @param path_key Query whose significant bits are searched from the first byte.
        @return The borrowed record at the longest match, or null on a miss or an excessive bit
            count.
    */
    [[nodiscard]] T const* longest_prefix(key_type const& path_key) const noexcept {
        return lookup(path_key, true);
    }

private:
    void account_erasure(auto const& node_slot, index_type const* parent_link) noexcept {
        if (is_leaf(node_slot)) {
            --leaves_;
            if (parent_link != nullptr) {
                auto parent_slot = slot_at(*parent_link);
                if (parent_slot.record &&
                    (parent_slot.links[0] == none || parent_slot.links[1] == none)) {
                    ++leaves_;
                }
            }
        }
    }

    struct reservation {
        index_type* incoming_link;
        std::size_t common_bits;
        std::size_t slot_count;
        bool extends_leaf;
    };

    boost::system::result<void> locate(key_type const& path_key, reservation& edit_plan) noexcept {
        if (auto const check_result = status(); !check_result) {
            return check_result.error();
        }
        if (path_key.bits > 8 * label_bytes) {
            return error::invalid_parameters;
        }
        auto* current_link = &root_;
        std::size_t common_bits = 0;
        bool extends_leaf = false;
        while (*current_link != none) {
            auto node_slot = slot_at(*current_link);
            common_bits = matched(path_key, node_slot.prefix, common_bits);
            if (common_bits < node_slot.prefix.bits) {
                edit_plan = {
                    current_link,
                    common_bits,
                    trees::growth_traits<keyed_growth, compressed_layout>::split_size(
                        common_bits, path_key.bits),
                    false,
                };
                return {};
            }
            if (common_bits == path_key.bits) {
                if (node_slot.record) {
                    return error::conflict;
                }
                edit_plan = {current_link, common_bits, 0, false};
                return {};
            }
            extends_leaf = is_leaf(node_slot);
            current_link = &trees::layout_traits<compressed_layout>::child(
                node_slot.links, bit_at(path_key, common_bits));
        }
        edit_plan = {current_link, common_bits, 1, extends_leaf};
        return {};
    }

public:
    /**
     Predict extra slots without reserving them.
     @param path_key Label proposed for insertion.
     @return Zero, one, two or a binding, conflict or length error.
    */
    [[nodiscard]] boost::system::result<std::size_t> insertion_size(
        key_type const& path_key) noexcept {
        reservation edit_plan{};
        if (auto const planned_result = locate(path_key, edit_plan); !planned_result) {
            return planned_result.error();
        }
        return edit_plan.slot_count;
    }

    /**
     Extract a bounded label from a record before linking it.
     @param user_value Stable record with a projected key.
     @return The result of inserting the label and record.
    */
    [[nodiscard]] boost::system::result<void> insert(T& user_value)
        requires requires(T const& value_ref) {
            { Extract{}(value_ref) } -> std::convertible_to<key_type>;
        }
    {
        return insert(Extract{}(std::as_const(user_value)), user_value);
    }

    /**
        Associate a borrowed record with a new prefix.

        An existing split at the requested prefix needs no free slot. An extension on an empty
        branch or a new terminal above an existing subtree needs one. Divergence inside a compressed
        path needs two, one for the split and one for the new terminal. The index checks the entire
        requirement before changing links.

        @param path_key Prefix to copy. Only its significant bits determine uniqueness.
        @param user_value Record that remains alive at the same address while associated.
        @return Success, `error::invalid_parameters` for an excessive bit count, `error::conflict`
            for an existing terminal, or `error::insufficient_capacity` if the free list is too
            short.
        @post A reported error leaves all associations and counts unchanged.
    */
    [[nodiscard]] boost::system::result<void> insert(key_type const& path_key,
                                                     T& user_value) noexcept {
        if (path_key.bits > label_bytes * 8) {
            return error::invalid_parameters;
        }
        reservation edit_plan{};
        if (auto const planned_result = locate(path_key, edit_plan); !planned_result) {
            return planned_result.error();
        }
        auto [current_link, common_bits, required_count, extends_leaf] = edit_plan;
        if (required_count > capacity() - used_) {
            return error::insufficient_capacity;
        }
        if (required_count == 0) {
            slot_at(*current_link).record = std::addressof(user_value);
        } else if (*current_link == none) {
            *current_link = allocate_slot(path_key, std::addressof(user_value));
            if (!extends_leaf) {
                ++leaves_;
            }
        } else {
            auto const node_slot = slot_at(*current_link);
            bool const is_terminal = required_count == 1;
            auto parent_key = path_key;
            parent_key.bits = common_bits;
            auto const split_id =
                allocate_slot(parent_key, is_terminal ? std::addressof(user_value) : nullptr);
            auto& links_pair = slot_at(split_id).links;
            links_pair[bit_at(node_slot.prefix, common_bits)] = *current_link;
            if (!is_terminal) {
                links_pair[bit_at(path_key, common_bits)] =
                    allocate_slot(path_key, std::addressof(user_value));
            }
            *current_link = split_id;
            if (!is_terminal) {
                ++leaves_;
            }
        }
        ++items_;
        return {};
    }

    /**
        Remove one exact prefix while preserving longer matches.

        The index recycles the terminal slot when possible and collapses a redundant parent split.
        This operation never destroys a record.

        @param path_key Prefix to remove.
        @return True if a terminal was removed. An invalid length, an absent path or a split without
            a terminal returns false without changing the index.
    */
    bool erase(key_type const& path_key) noexcept {
        if (path_key.bits > label_bytes * 8) {
            return false;
        }
        auto* current_link = &root_;
        index_type* parent_link = nullptr;
        std::size_t common_bits = 0;
        while (*current_link != none) {
            auto node_slot = slot_at(*current_link);
            common_bits = matched(path_key, node_slot.prefix, common_bits);
            if (common_bits != node_slot.prefix.bits) {
                return false;
            }
            if (common_bits == path_key.bits) {
                if (!node_slot.record) {
                    return false;
                }
                account_erasure(node_slot, parent_link);
                node_slot.record = nullptr;
                --items_;
                collapse(*current_link);
                if (parent_link != nullptr) {
                    collapse(*parent_link);
                }
                return true;
            }
            parent_link = current_link;
            current_link = &trees::layout_traits<compressed_layout>::child(
                node_slot.links, bit_at(path_key, common_bits));
        }
        return false;
    }

private:
    [[nodiscard]] index_type after(index_type slot_id) const noexcept {
        auto const& path_key = slot_at(slot_id).prefix;
        auto pending_id = none;
        for (auto next_id = root_; next_id != slot_id;) {
            auto node_slot = slot_at(next_id);
            auto const side_id = bit_at(path_key, node_slot.prefix.bits);
            if (!side_id && node_slot.links[1] != none) {
                pending_id = node_slot.links[1];
            }
            next_id = node_slot.links[side_id];
        }
        return pending_id;
    }

    [[nodiscard]] index_type next_node(index_type slot_id) const noexcept {
        auto const node_slot = slot_at(slot_id);
        auto const child_id = trees::traversal_traits<compressed_paths, compressed_layout>::extreme(
            node_slot.links, false);
        if (child_id != none) {
            return child_id;
        }
        return after(slot_id);
    }

    // Descend from a nonempty root or an existing left sibling. Every nonleaf
    // has at least one child, so a valid descent stops at a leaf.
    [[nodiscard]] index_type last_node(index_type slot_id) const noexcept {
        while (slot_id != none) {
            auto const node_slot = slot_at(slot_id);
            if (is_leaf(node_slot)) {
                break;
            }
            slot_id = trees::traversal_traits<compressed_paths, compressed_layout>::extreme(
                node_slot.links, true);
        }
        return slot_id;
    }

    [[nodiscard]] index_type previous_node(index_type slot_id) const noexcept {
        if (slot_id == none) {
            return last_node(root_);
        }
        auto const& path_key = slot_at(slot_id).prefix;
        auto prior_id = none;
        for (auto next_id = root_; next_id != slot_id;) {
            auto node_slot = slot_at(next_id);
            auto const side_id = bit_at(path_key, node_slot.prefix.bits);
            prior_id = next_id;
            next_id = node_slot.links[side_id];
            if (next_id == slot_id && side_id && node_slot.links[0] != none) {
                return last_node(node_slot.links[0]);
            }
        }
        return prior_id;
    }

    /** Structural positions yield prefix labels, terminals yield borrowed records. */
    template <bool Nodes>
    using cursor_element = std::conditional_t<Nodes, label_type, T>;

    template <bool Nodes>
    class cursor : public boost::iterator_facade<cursor<Nodes>, cursor_element<Nodes> const,
                                                 std::bidirectional_iterator_tag> {
        friend class radix_binding;
        friend class boost::iterator_core_access;
        radix_binding const* owner_ = nullptr;
        index_type slot_ = none;

        void skip() noexcept {
            if constexpr (!Nodes) {
                while (slot_ != none && !owner_->slot_at(slot_).record) {
                    slot_ = owner_->next_node(slot_);
                }
            }
        }

        cursor(radix_binding const& tree_ref, index_type slot_id) noexcept
            : owner_(&tree_ref), slot_(slot_id) {
            skip();
        }

        /** Read the current element of the unchanged index. */
        [[nodiscard]] cursor_element<Nodes> const& dereference() const noexcept {
            if constexpr (Nodes) {
                return owner_->slot_at(slot_).prefix;
            } else {
                return *owner_->slot_at(slot_).record;
            }
        }

        /** Advance to the next element. */
        void increment() noexcept {
            slot_ = owner_->next_node(slot_);
            skip();
        }

        /**
         Move to the preceding element, skipping structural splits for a record cursor.
         @pre The unchanged range has a predecessor for this position. Only a nonempty
              range permits decrementing its end.
        */
        void decrement() noexcept {
            do {
                slot_ = owner_->previous_node(slot_);
            } while (!Nodes && slot_ != none && !owner_->slot_at(slot_).record);
        }

        /** Compare owner and slot even when two prefixes share one record. */
        [[nodiscard]] bool equal(cursor const& other_it) const noexcept {
            return owner_ == other_it.owner_ && slot_ == other_it.slot_;
        }

    public:
        /** Unqualified label or terminal record. */
        using value_type = std::remove_cv_t<cursor_element<Nodes>>;
        /** Construct a singular iterator. */
        cursor() = default;
    };

    using node_iterator = cursor<true>;

    [[nodiscard]] auto positions() const noexcept {
        return std::ranges::subrange(node_iterator(*this, root_), node_iterator(*this, none));
    }

public:
    /** Prevent iterator escape from a temporary. */
    void begin() const&& = delete;
    /** Prevent iterator escape from a temporary. */
    void end() const&& = delete;
    /** Prevent iterator escape from a temporary. */
    void cbegin() const&& = delete;
    /** Prevent iterator escape from a temporary. */
    void cend() const&& = delete;
    /** A record view requires a live index. */
    void terminals() const&& = delete;
    /** A label view requires a live index. */
    void nodes() const&& = delete;
    /** A leaf view requires a live index. */
    void leaves() const&& = delete;
    /** An ancestor view requires a live index. */
    void common_prefixes(key_type const&) const&& = delete;
    /** A descendant view requires a live index. */
    void prefix_range(key_type const&) const&& = delete;
    /** Independent iterator over borrowed records in prefix order. */
    using const_iterator = cursor<false>;
    /** Mutation through an iterator is unavailable. */
    using iterator = const_iterator;
    /** Signed distance between terminal positions. */
    using difference_type = std::iter_difference_t<const_iterator>;
    /** Read-only reference to a stored record. */
    using reference = std::iter_reference_t<iterator>;
    /** A constant binding exposes the same records. */
    using const_reference = reference;

    /**
 Find the first terminal.
 @return Iterator to the first record or the end.
*/
    [[nodiscard]] const_iterator begin() const& noexcept { return const_iterator(*this, root_); }

    /**
 Mark the end of the terminal sequence.
 @return Past-the-end iterator.
*/
    [[nodiscard]] const_iterator end() const& noexcept { return const_iterator(*this, none); }

    /**
 Find the first terminal through a constant binding.
 @return Iterator to the first record or the end.
*/
    [[nodiscard]] const_iterator cbegin() const& noexcept { return begin(); }

    /**
 Mark the constant end position.
 @return Past-the-end iterator.
*/
    [[nodiscard]] const_iterator cend() const& noexcept { return end(); }

    /**
 Borrow all terminal records, including those with children.
 @return A bidirectional range over the primary sequence.
*/
    [[nodiscard]] auto terminals() const& noexcept { return std::ranges::subrange(begin(), end()); }

    /**
 Borrow all occupied prefix labels in preorder.
 @return A range of references into slot storage.
*/
    [[nodiscard]] auto nodes() const& noexcept { return positions(); }

    /**
 Borrow records with no descendant.
 @return A filtered range of borrowed leaf records.
*/
    [[nodiscard]] auto leaves() const& noexcept { return leaf_range(); }

    /** Forward iterator owning its query and following only matching edges. */
    class ancestor_iterator
        : public boost::iterator_facade<ancestor_iterator, T const, std::forward_iterator_tag> {
        friend class radix_binding;
        friend class boost::iterator_core_access;
        radix_binding const* owner_ = nullptr;
        index_type current_ = none;
        label_type query_{};
        std::size_t depth_ = 0;

        void seek() noexcept {
            while (current_ != none) {
                auto const node_slot = owner_->slot_at(current_);
                depth_ = matched(node_slot.prefix, query_, depth_);
                if (depth_ != node_slot.prefix.bits) {
                    current_ = none;
                    return;
                }
                if (node_slot.record) {
                    return;
                }
                descend();
            }
        }

        void descend() noexcept {
            current_ = depth_ == query_.bits
                           ? none
                           : owner_->slot_at(current_).links[bit_at(query_, depth_)];
        }

        ancestor_iterator(radix_binding const& tree_ref, label_type const& input_key) noexcept
            : owner_(&tree_ref),
              current_(input_key.bits <= label_bytes * 8 ? tree_ref.root_ : none),
              query_(input_key) {
            seek();
        }

        /** Borrow the terminal record while the index stays unchanged. */
        [[nodiscard]] T const& dereference() const noexcept {
            return *owner_->slot_at(current_).record;
        }

        /** Continue down the private query path. */
        void increment() noexcept {
            descend();
            seek();
        }

        /** Match the same terminal position or two end positions. */
        [[nodiscard]] bool equal(ancestor_iterator const& other_it) const noexcept {
            return current_ == other_it.current_ && (current_ == none || owner_ == other_it.owner_);
        }

    public:
        /** Unqualified terminal record. */
        using value_type = radix_binding::value_type;
        /** Construct an end position. */
        ancestor_iterator() = default;
    };

    /**
     Enumerate terminal prefixes from shortest to longest in one descent.
     @param input_key Query copied into each iterator.
     @return A forward range borrowing the binding and records.
    */
    [[nodiscard]] auto common_prefixes(key_type const& input_key) const& noexcept {
        return std::ranges::subrange(ancestor_iterator(*this, input_key), ancestor_iterator{});
    }

    /**
     Restrict traversal to records with a given prefix, even inside an edge.
     @param input_key Significant prefix.
     @return Borrowed terminal range or an empty range for an invalid prefix.
    */
    [[nodiscard]] auto prefix_range(key_type const& input_key) const& noexcept {
        if (input_key.bits <= 8 * label_bytes) {
            std::size_t known_bits = 0;
            for (auto slot_id = root_; slot_id != none;) {
                auto node_slot = slot_at(slot_id);
                known_bits = matched(node_slot.prefix, input_key, known_bits);
                if (known_bits == input_key.bits) {
                    return std::ranges::subrange(const_iterator(*this, slot_id),
                                                 const_iterator(*this, after(slot_id)));
                }
                if (known_bits != node_slot.prefix.bits) {
                    break;
                }
                slot_id = node_slot.links[bit_at(input_key, known_bits)];
            }
        }
        return std::ranges::subrange(end(), end());
    }

private:
    [[nodiscard]] auto leaf_range() const noexcept {
        return std::views::iota(node_iterator(*this, root_), node_iterator(*this, none)) |
               std::views::filter(
                   [this](node_iterator node_it) { return is_leaf(slot_at(node_it.slot_)); }) |
               std::views::transform([this](node_iterator node_it) -> T const& {
                   return *slot_at(node_it.slot_).record;
               });
    }
};

/**
 Index variable-length high-first prefixes in borrowed native-width slots.

 This class retains the original two-parameter interface. Its base implements
 ordered traversal, insertion, lookup and erasure. Supply slots and records
 that remain at stable addresses while linked. Use a configured tree when
 the slot index width, column storage or bit order must change.

 @tparam T Borrowed record.
 @tparam Bytes Maximum label width.
*/
template <class T, std::size_t Bytes>
class radix_index : public radix_binding<T, radix_aos<T, Bytes>, high_bit_first, detail::inferred> {
    using base_type = radix_binding<T, radix_aos<T, Bytes>, high_bit_first, detail::inferred>;

public:
    /**
     Initialize an exclusive free list.
     @param index_slots Unshared slots kept alive through destruction.
    */
    explicit radix_index(std::span<radix_slot<T, Bytes>> index_slots) noexcept
        : base_type(index_slots) {}
};
}  // namespace webcpp::intrusive
#endif
