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
#include <boost/system/result.hpp>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <span>
#include <webcpp/intrusive/error.hpp>

namespace webcpp::intrusive {
/**
    Store a binary prefix of variable length in a fixed-width byte buffer.

    Bit zero is the high bit of the first byte. Bits after `bits` do not participate in comparisons,
    even in a partial byte. A zero-length key matches every query in a longest-prefix search.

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
    the largest `std::size_t` reserved for an absent branch. A terminal can have descendants. A free
    slot uses its first link for the next free index.

    @tparam T Type of the caller-owned record.
    @tparam Bytes Width of the prefix buffer in bytes.
*/
template <class T, std::size_t Bytes>
struct radix_slot {
    radix_key<Bytes> prefix;             ///< Complete prefix of this occupied slot.
    std::array<std::size_t, 2> links{};  ///< Child indices for zero and one bits.
    T* record = nullptr;                 ///< Borrowed terminal value or null at an internal split.
};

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
    @tparam Bytes Maximum key width in bytes.
*/
template <class T, std::size_t Bytes>
class radix_index {
    using slot_type = radix_slot<T, Bytes>;
    using label_type = radix_key<Bytes>;
    static constexpr auto none = std::numeric_limits<std::size_t>::max();
    std::span<slot_type> table_;
    std::size_t root_ = none, free_ = none, used_ = 0, items_ = 0;

    static std::size_t bit_at(label_type const& key_value, std::size_t bit_id) noexcept {
        return (key_value.data[bit_id / 8] >> (7 - (bit_id % 8))) & 1u;
    }

    static std::size_t matched(label_type const& first_key, label_type const& other_key,
                               std::size_t prefix_bits) noexcept {
        auto end_bit = (std::min)(first_key.bits, other_key.bits);
        while (prefix_bits < end_bit &&
               bit_at(first_key, prefix_bits) == bit_at(other_key, prefix_bits)) {
            ++prefix_bits;
        }
        return prefix_bits;
    }

    std::size_t allocate_slot(label_type const& path_key, T* new_value) noexcept {
        auto next_id = free_;
        auto& free_slot = table_[next_id];
        free_ = free_slot.links[0];
        ++used_;
        free_slot = {path_key, {none, none}, new_value};
        return next_id;
    }

    void collapse(std::size_t& slot_id) noexcept {
        auto& active_slot = table_[slot_id];
        if (active_slot.record || (active_slot.links[0] != none && active_slot.links[1] != none)) {
            return;
        }
        auto const old_id = slot_id;
        slot_id = active_slot.links[0] == none ? active_slot.links[1] : active_slot.links[0];
        active_slot.links[0] = free_;
        free_ = old_id;
        --used_;
    }

    T* lookup(label_type const& path_key, bool longest_match) const noexcept {
        if (path_key.bits > 8 * Bytes) {
            return nullptr;
        }
        T* last_value = nullptr;
        std::size_t known_bits = 0;
        for (auto slot_id = root_; slot_id != none;) {
            auto const& node_slot = table_[slot_id];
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
            slot_id = node_slot.links[bit_at(path_key, known_bits)];
        }
        return longest_match ? last_value : nullptr;
    }

public:
    /** Prefix type accepted by searches and updates. */
    using key_type = label_type;

    /**
        Initialize a free list in the caller-provided slots.

        @param index_slots Exclusive storage that must remain valid until index destruction. An
            empty span gives zero capacity.
        @post The index is empty after one pass over the slots.
    */
    explicit radix_index(std::span<slot_type> index_slots) noexcept : table_(index_slots) {
        clear();
    }

    /** A free list has one mutable handle. */
    radix_index(radix_index const&) = delete;
    /** Disallow sharing the same free list by assignment. */
    radix_index& operator=(radix_index const&) = delete;

    /**
        Release all associations in time linear in the slot capacity.

        The index leaves the records and the storage itself with their owner.
    */
    ~radix_index() { clear(); }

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
    [[nodiscard]] std::size_t capacity() const noexcept { return table_.size(); }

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
        used_ = items_ = 0;
        for (std::size_t slot_id = capacity(); slot_id > 0; --slot_id) {
            auto& node_slot = table_[slot_id - 1];
            node_slot.record = nullptr;
            node_slot.links = {free_, none};
            free_ = slot_id - 1;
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
        if (path_key.bits > Bytes * 8) {
            return error::invalid_parameters;
        }
        auto* current_link = &root_;
        std::size_t common_bits = 0;
        while (*current_link != none) {
            auto& node_slot = table_[*current_link];
            common_bits = matched(path_key, node_slot.prefix, common_bits);
            if (common_bits < node_slot.prefix.bits) {
                bool is_terminal = common_bits == path_key.bits;
                if (capacity() - used_ < (is_terminal ? 1u : 2u)) {
                    return error::insufficient_capacity;
                }
                auto parent_key = path_key;
                parent_key.bits = common_bits;
                auto split_id =
                    allocate_slot(parent_key, is_terminal ? std::addressof(user_value) : nullptr);
                auto& links_pair = table_[split_id].links;
                links_pair[bit_at(node_slot.prefix, common_bits)] = *current_link;
                if (!is_terminal) {
                    links_pair[bit_at(path_key, common_bits)] =
                        allocate_slot(path_key, std::addressof(user_value));
                }
                *current_link = split_id;
                ++items_;
                return {};
            }
            if (common_bits == path_key.bits) {
                if (node_slot.record) {
                    return error::conflict;
                }
                node_slot.record = std::addressof(user_value);
                ++items_;
                return {};
            }
            current_link = &node_slot.links[bit_at(path_key, common_bits)];
        }
        if (free_ == none) {
            return error::insufficient_capacity;
        }
        *current_link = allocate_slot(path_key, std::addressof(user_value));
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
        if (path_key.bits > Bytes * 8) {
            return false;
        }
        auto* current_link = &root_;
        std::size_t* parent_link = nullptr;
        std::size_t common_bits = 0;
        while (*current_link != none) {
            auto& node_slot = table_[*current_link];
            common_bits = matched(path_key, node_slot.prefix, common_bits);
            if (common_bits != node_slot.prefix.bits) {
                return false;
            }
            if (common_bits == path_key.bits) {
                if (!node_slot.record) {
                    return false;
                }
                node_slot.record = nullptr;
                --items_;
                collapse(*current_link);
                if (parent_link != nullptr) {
                    collapse(*parent_link);
                }
                return true;
            }
            parent_link = current_link;
            current_link = &node_slot.links[bit_at(path_key, common_bits)];
        }
        return false;
    }
};
}  // namespace webcpp::intrusive
#endif
