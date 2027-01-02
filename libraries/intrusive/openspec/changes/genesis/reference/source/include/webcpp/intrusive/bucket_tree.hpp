// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Experimental burst dictionaries over borrowed byte strings and externally owned records. */
#ifndef WEBCPP_INTRUSIVE_BUCKET_TREE_HPP
#define WEBCPP_INTRUSIVE_BUCKET_TREE_HPP

#include <webcpp/intrusive/bit_vector.hpp>
#include <webcpp/intrusive/config.hpp>
#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/trees/operations.hpp>
#include <webcpp/intrusive/trees/options.hpp>
#include <webcpp/intrusive/trees/traits.hpp>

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
#include <string_view>
#include <type_traits>
#include <utility>

namespace webcpp::intrusive {
/** Address a present child by the rank of its symbol in a bitmap. */
struct bitmap_layout {};

/** Address a child directly in a 256-entry row. */
struct dense_byte_layout {};

/** Compare occupied slots in insertion order within each bucket. */
struct linear_bucket {};

/** Keep each bucket ordered by its remaining byte strings. */
struct ordered_bucket {};

/** Probe a table of twice the burst limit by the hash of the remaining substring. */
struct hash_bucket {};

/**
 Split a bucket on the first insertion that exceeds its threshold.
 @tparam Limit Positive maximum occupancy, chosen by the caller.
*/
template <std::size_t Limit>
struct burst_growth {
    /** Maximum number of entries kept before splitting a bucket. */
    static constexpr std::size_t limit = Limit;
};

/**
 Provide mutable working memory for one branch or one bucket.
 @tparam Index Unsigned node identifier with the largest value reserved for absence.
*/
template <class Index>
struct bucket_node {
    std::array<std::uint64_t, 4>
        symbols{};          ///< Present outgoing byte labels, least significant bit first.
    std::size_t count{};    ///< Child count for branches or record count for buckets.
    Index parent{};         ///< Parent ID or next free node.
    Index first{};          ///< Beginning of the packed child array for a branch.
    std::uint8_t symbol{};  ///< Incoming byte, unused at the root.
    bool branch{};          ///< True after a successful split.
};

/**
 Describe an association without owning either operand.
 @tparam T Externally owned record.
*/
template <class T>
struct bucket_entry {
    std::string_view key{};  ///< Whole immutable key identifying this mapping.
    T const* value{};        ///< Stable borrowed address or null for an empty slot.
};

/**
 Bind four caller-owned, mutually disjoint buffers.
 @tparam T Borrowed record type.
 @tparam Index Unsigned node identifier of 16, 32 or 64 bits.
 @tparam Order Linear, ordered or hash lookup within a bucket.
*/
template <class T, class Index = std::uint32_t, class Order = linear_bucket>
struct bucket_arena {
    /** Type of every borrowed terminal record. */
    using value_type = T;
    /** Child identifier. */
    using index_type = Index;
    /** Bucket search strategy. */
    using order_type = Order;
    std::span<bucket_node<Index>> nodes{};  ///< Physical branches, buckets and free list.
    std::span<bucket_entry<T>> entries{};   ///< Fixed stride of mapping descriptors per node.
    std::span<Index> links{};               ///< Packed child IDs or direct addressing rows.
    std::span<bucket_entry<T>>
        scratch{};  ///< Temporary descriptors used only during redistribution.
};

/** Element counts returned by the bucket sizing operation. */
struct bucket_sizes {
    std::size_t nodes{};    ///< Branch and bucket records.
    std::size_t entries{};  ///< Association slots, including reserved space.
    std::size_t links{};    ///< Child IDs in the selected layout.
    std::size_t scratch{};  ///< Extra association descriptors required for a split.
};

namespace detail {
/** Identify supported arena configurations before instantiating a binding. */
template <class T, class Store>
inline constexpr bool bucket_store = false;
template <class T, class Index, class Order>
inline constexpr bool bucket_store<T, bucket_arena<T, Index, Order>> =
    std::unsigned_integral<Index> && std::same_as<Index, std::remove_cv_t<Index>> &&
    (std::numeric_limits<Index>::digits == 16 || std::numeric_limits<Index>::digits == 32 ||
     std::numeric_limits<Index>::digits == 64) &&
    (std::same_as<Order, linear_bucket> || std::same_as<Order, ordered_bucket> ||
     std::same_as<Order, hash_bucket>);

}  // namespace detail

namespace trees {
/** Translate a symbol into an offset in a packed child slice. */
template <>
struct layout_traits<bitmap_layout> {
    /**
     Count outgoing labels smaller than the requested symbol.
     @tparam Index Unsigned child identifier.
     @param node_ref Branch holding the bitmap and its starting offset.
     @param byte_value Unsigned label, which can be absent.
     @return Offset of the child or its insertion point in the arena.
    */
    template <class Index>
    [[nodiscard]] static constexpr std::size_t offset(bucket_node<Index> const& node_ref,
                                                      std::uint8_t byte_value) noexcept {
        return node_ref.first + bit_vector_view(node_ref.symbols, 256).rank1(byte_value);
    }
};

/** Direct-address the row reserved for a byte branch. */
template <>
struct layout_traits<dense_byte_layout> {
    /**
     Select one of 256 cells without computing rank.
     @param node_id Physical branch with a valid row.
     @param byte_value Unsigned label.
     @return Position in the child array.
    */
    [[nodiscard]] static constexpr std::size_t offset(std::size_t node_id,
                                                      std::uint8_t byte_value) noexcept {
        return (node_id * 256) + byte_value;
    }
};

/**
 Search a contiguous suffix bucket according to its storage option.

 The arena type selects an unsigned child identifier and either linear,
 ordered or open-addressed lookup. Each entry borrows a terminal record.

 @tparam T Bucket arena with a valid index width and suffix search strategy.
*/
template <class T>
    requires ::webcpp::intrusive::detail::bucket_store<typename T::value_type, T>
struct storage_traits<T> {
    /**
     Locate the requested suffix in one bucket.
     @pre The keys share the initial prefix and have at least prefix_size bytes.
          Linear and ordered records occupy the first used_count slots. A hash
          bucket has a nonempty table with at most half its slots in use.
     @param slots_view All slots in the block.
     @param used_count Occupied slots in the block.
     @param input_key Complete key.
     @param prefix_size Number of bytes consumed before entering this bucket.
     @return Matching position or the insertion position for a new entry.
    */
    [[nodiscard]] static std::size_t locate(
        std::span<bucket_entry<typename T::value_type> const> slots_view, std::size_t used_count,
        std::string_view input_key, std::size_t prefix_size) noexcept {
        auto const suffix_key = input_key.substr(prefix_size);
        if constexpr (std::same_as<typename T::order_type, hash_bucket>) {
            auto slot_id = std::hash<std::string_view>{}(suffix_key) % slots_view.size();
            while (slots_view[slot_id].value &&
                   slots_view[slot_id].key.substr(prefix_size) != suffix_key) {
                if (++slot_id == slots_view.size()) {
                    slot_id = 0;
                }
            }
            return slot_id;
        } else if constexpr (std::same_as<typename T::order_type, ordered_bucket>) {
            auto const lower_it =
                std::lower_bound(slots_view.begin(), slots_view.begin() + used_count, suffix_key,
                                 [prefix_size](auto const& entry_ref, auto suffix_bytes) {
                                     return entry_ref.key.substr(prefix_size) < suffix_bytes;
                                 });
            return static_cast<std::size_t>(lower_it - slots_view.begin());
        } else {
            for (std::size_t slot_id = 0; slot_id < used_count; ++slot_id) {
                if (slots_view[slot_id].key.substr(prefix_size) == suffix_key) {
                    return slot_id;
                }
            }
            return used_count;
        }
    }
};
}  // namespace trees

namespace detail {
/** Match only an explicit positive burst limit. */
template <class Growth>
inline constexpr bool burst_option = false;
/** Reject a limit that would overflow the hash stride. */
template <std::size_t Limit>
inline constexpr bool burst_option<burst_growth<Limit>> =
    Limit > 0 && Limit <= std::numeric_limits<std::size_t>::max() / 2;

/** Resolve an omitted arena to linear suffix storage. */
template <class T, class Pack>
using bucket_store_t = effective_choice<typename Pack::storage_type, bucket_arena<T>>;
/** Resolve an omitted layout to packed child links. */
template <class Pack>
using bucket_layout_t = effective_choice<typename Pack::layout_type, bitmap_layout>;

/** Counts shared by the allocation plan and the insertion checks. */
template <std::size_t Limit, class Layout, class Store>
struct bucket_sizing {
    /** Unsigned type of an arena link. */
    using index_type = Store::index_type;
    /** One borrowed key and record binding. */
    using entry_type = bucket_entry<typename Store::value_type>;
    /** Whether each nonroot node needs just one incoming link slot. */
    static constexpr bool packed = std::same_as<Layout, bitmap_layout>;
    /** Whether a bucket reserves space for open addressing. */
    static constexpr bool hashed = std::same_as<typename Store::order_type, hash_bucket>;
    /** Number of record slots reserved per bucket. */
    static constexpr std::size_t stride = hashed ? 2 * Limit : Limit;
    /** Upper bound on the number of link slots charged to each node. */
    static constexpr std::size_t link_stride = packed ? 1 : 256;
    /** Largest representable byte or element count. */
    static constexpr auto size_limit = std::numeric_limits<std::size_t>::max();
    /** Exclusive upper bound on slot IDs, reserving the all-ones index for absence. */
    static constexpr std::size_t index_limit =
        (std::min<std::uintmax_t>)(std::numeric_limits<index_type>::max(), size_limit);
    /** Whether a complete split buffer fits in the address space. */
    static constexpr bool scratch_fits = Limit <= size_limit / sizeof(entry_type);
    /** Maximum node count allowed by the index and each individual column. */
    static constexpr auto node_limit = (std::min)({
        index_limit,
        size_limit / sizeof(bucket_node<index_type>),
        (size_limit / sizeof(entry_type)) / stride,
        (size_limit / sizeof(index_type)) / link_stride,
    });

    /** Count incoming links. Direct rows require a previously bounded node count. */
    [[nodiscard]] static constexpr std::size_t links(std::size_t node_count) noexcept {
        if constexpr (packed) {
            return node_count == 0 ? 0 : node_count - 1;
        } else {
            return node_count * link_stride;
        }
    }
};

/**
 Index immutable bytes with a bounded collection of suffix buckets.

 All input keys and records must outlive their mappings at stable addresses.
 Successful mutations invalidate views and iterators. Failure preserves them.
 Shared readers require immutable input and storage for the duration of the read.
*/
template <class T, std::size_t Limit, class Layout, class Store>
class bucket_dictionary {
    using index_type = Store::index_type;
    using order_type = Store::order_type;
    using entry_type = bucket_entry<T>;
    using sizing = bucket_sizing<Limit, Layout, Store>;
    static constexpr bool packed = sizing::packed;
    static constexpr bool hashed = sizing::hashed;
    static constexpr std::size_t stride = sizing::stride;
    static constexpr index_type none = std::numeric_limits<index_type>::max();
    Store arena_;
    index_type root_ = none, free_ = none;
    std::size_t bound_ = 0, size_ = 0, used_ = 0, leaves_ = 0;

    using address = trees::layout_traits<Layout>;
    using topology_ops = trees::topology_traits<byte_trie>;
    using search = trees::storage_traits<Store>;

    // Node ID determines the block. A branch keeps its terminal in the first cell.
    [[nodiscard]] std::span<entry_type> block(index_type node_id) const noexcept {
        return arena_.entries.subspan(static_cast<std::size_t>(node_id) * stride, stride);
    }

    [[nodiscard]] bool room(std::size_t extra_nodes) const noexcept {
        if (extra_nodes > bound_ - used_) {
            return false;
        }
        auto const required_nodes = used_ + extra_nodes;
        if constexpr (packed) {
            return sizing::links(required_nodes) <= arena_.links.size();
        } else {
            // A caller can supply fewer rows than node slots. Avoid multiplying first.
            return required_nodes <= arena_.links.size() / sizing::link_stride;
        }
    }

    // A new node starts as an empty bucket, promoted in place during a split.
    index_type acquire(index_type parent_id, std::uint8_t byte_value) noexcept {
        auto const node_id = free_;
        auto& node_ref = arena_.nodes[node_id];
        free_ = node_ref.parent;
        node_ref = {};
        node_ref.parent = parent_id;
        node_ref.symbol = byte_value;
        ++used_;
        ++leaves_;
        return node_id;
    }

    [[nodiscard]] std::size_t offset(index_type node_id, std::uint8_t byte_value) const noexcept {
        if constexpr (packed) {
            return address::offset(arena_.nodes[node_id], byte_value);
        } else {
            return address::offset(node_id, byte_value);
        }
    }

    [[nodiscard]] index_type child(index_type node_id, std::uint8_t byte_value) const noexcept {
        auto const& node_ref = arena_.nodes[node_id];
        if (!bit_vector_view(node_ref.symbols, 256).test(byte_value)) {
            return none;
        }
        return arena_.links[offset(node_id, byte_value)];
    }

    // Packed rows share one global span. Move IDs only, never borrowed records.
    void move_rows(index_type parent_id, std::size_t link_offset, bool forward_move) noexcept {
        auto const edge_count = used_ - 1;
        auto const links_it = arena_.links.begin();
        if (forward_move) {
            std::move_backward(links_it + link_offset, links_it + edge_count,
                               links_it + edge_count + 1);
        } else {
            std::move(links_it + link_offset + 1, links_it + edge_count, links_it + link_offset);
        }
        if (link_offset + (forward_move ? 0 : 1) == edge_count) {
            return;
        }
        for (std::size_t node_id = 0; node_id < bound_; ++node_id) {
            auto& node_ref = arena_.nodes[node_id];
            if (node_id == parent_id || !node_ref.branch || !node_ref.count ||
                node_ref.first < link_offset) {
                continue;
            }
            if (forward_move) {
                ++node_ref.first;
            } else {
                --node_ref.first;
            }
        }
    }

    index_type add_child(index_type parent_id, std::uint8_t byte_value) noexcept {
        auto& parent_ref = arena_.nodes[parent_id];
        if constexpr (packed) {
            if (!parent_ref.count) {
                parent_ref.first = static_cast<index_type>(used_ - 1);
            }
        }
        auto const link_offset = offset(parent_id, byte_value);
        if constexpr (packed) {
            move_rows(parent_id, link_offset, true);
        }
        parent_ref.symbols[byte_value / 64] |= std::uint64_t{1} << (byte_value % 64u);
        ++parent_ref.count;
        auto const node_id = acquire(parent_id, byte_value);
        arena_.links[link_offset] = node_id;
        return node_id;
    }

    // Remove a vacant node, stopping at the first occupied ancestor.
    void prune(index_type node_id) noexcept {
        while (node_id != none) {
            auto& node_ref = arena_.nodes[node_id];
            if (node_ref.count || block(node_id).front().value) {
                break;
            }
            if (!node_ref.branch) {
                --leaves_;
            }
            auto const parent_id = node_ref.parent;
            if (parent_id != none) {
                auto& parent_ref = arena_.nodes[parent_id];
                auto byte_value = node_ref.symbol;
                if constexpr (packed) {
                    move_rows(parent_id, offset(parent_id, byte_value), false);
                }
                parent_ref.symbols[byte_value / 64] &= ~(std::uint64_t{1} << (byte_value % 64u));
                --parent_ref.count;
            } else {
                {
                    root_ = none;
                }
            }
            node_ref = {};
            node_ref.parent = free_;
            free_ = node_id;
            --used_;
            node_id = parent_id;
        }
    }

    // Stop at a bucket, a missing edge or the query boundary.
    [[nodiscard]] index_type descend(std::string_view input_key, std::size_t& prefix_size,
                                     T const*& ancestor_ref) const noexcept {
        auto node_id = root_;
        while (node_id != none && prefix_size < input_key.size() && arena_.nodes[node_id].branch) {
            if (auto value_ptr = block(node_id).front().value) {
                ancestor_ref = value_ptr;
            }
            auto const next_id = child(node_id, topology_ops::symbol(input_key, prefix_size));
            if (next_id == none) {
                break;
            }
            node_id = next_id;
            ++prefix_size;
        }
        return node_id;
    }

    [[nodiscard]] T const* lookup(std::string_view input_key, bool use_prefix) const noexcept {
        std::size_t prefix_size = 0;
        T const* ancestor_ref = nullptr;
        auto const node_id = descend(input_key, prefix_size, ancestor_ref);
        if (node_id == none) {
            return nullptr;
        }
        auto const& node_ref = arena_.nodes[node_id];
        auto const slots_view = block(node_id);
        if (node_ref.branch) {
            if (prefix_size == input_key.size() && slots_view.front().value) {
                return slots_view.front().value;
            }
        } else {
            // Probe the full key first and stop after probing the consumed prefix.
            for (;;) {
                auto const slot_id =
                    search::locate(slots_view, node_ref.count, input_key, prefix_size);
                if (slot_id < stride && slots_view[slot_id].value &&
                    slots_view[slot_id].key == input_key) {
                    return slots_view[slot_id].value;
                }
                if (!use_prefix || input_key.size() == prefix_size) {
                    break;
                }
                input_key.remove_suffix(1);
            }
        }
        return use_prefix ? ancestor_ref : nullptr;
    }

    // Publication is infallible once the full split and all new slots have been reserved.
    void put(index_type node_id, entry_type item_ref, std::size_t prefix_size,
             std::size_t slot_id = stride) noexcept {
        auto& node_ref = arena_.nodes[node_id];
        auto const slots_view = block(node_id);
        if (slot_id == stride) {
            if constexpr (std::same_as<order_type, linear_bucket>) {
                slot_id = node_ref.count;
            } else {
                slot_id = search::locate(slots_view, node_ref.count, item_ref.key, prefix_size);
            }
        }
        if constexpr (std::same_as<order_type, ordered_bucket>) {
            auto const first_it = slots_view.begin();
            std::move_backward(first_it + slot_id, first_it + node_ref.count,
                               first_it + node_ref.count + 1);
        }
        slots_view[slot_id] = item_ref;
        ++node_ref.count;
    }

    void remove_entry(index_type node_id, std::size_t slot_id,
                      [[maybe_unused]] std::size_t prefix_size) noexcept {
        auto const slots_view = block(node_id);
        auto& node_ref = arena_.nodes[node_id];
        if constexpr (hashed) {
            // Repair the probe run. Move an entry into the hole only when its
            // cyclic path from the home bucket passes through that hole.
            slots_view[slot_id] = {};
            --node_ref.count;
            auto next_id = slot_id;
            for (;;) {
                if (++next_id == stride) {
                    next_id = 0;
                }
                if (!slots_view[next_id].value) {
                    break;
                }
                auto const suffix_key = slots_view[next_id].key.substr(prefix_size);
                auto const home_id = std::hash<std::string_view>{}(suffix_key) % stride;
                auto const distance_from = [home_id](std::size_t cell_id) {
                    return cell_id >= home_id ? cell_id - home_id : stride - home_id + cell_id;
                };
                if (distance_from(slot_id) < distance_from(next_id)) {
                    slots_view[slot_id] = slots_view[next_id];
                    slots_view[next_id] = {};
                    slot_id = next_id;
                }
            }
        } else {
            auto const first_it = slots_view.begin();
            std::move(first_it + slot_id + 1, first_it + node_ref.count, first_it + slot_id);
            slots_view[--node_ref.count] = {};
        }
    }

    [[nodiscard]] static std::size_t divergence(std::span<entry_type const> slots_view,
                                                entry_type new_item,
                                                std::size_t prefix_size) noexcept {
        auto split_pos = new_item.key.size();
        for (auto const& old_item : slots_view) {
            if (old_item.value) {
                split_pos = (std::min)(split_pos, old_item.key.size());
                auto common_pos = prefix_size;
                while (common_pos < split_pos &&
                       old_item.key[common_pos] == new_item.key[common_pos]) {
                    ++common_pos;
                }
                split_pos = common_pos;
            }
        }
        return split_pos;
    }

    // Every old key shares the path already consumed. Find the first divergence with
    // the new key, then count child labels. End of key means a terminal on this branch.
    bool split(index_type node_id, std::size_t prefix_size, entry_type new_item) noexcept {
        if (arena_.scratch.size() < Limit) {
            return false;
        }
        auto slots_view = block(node_id);
        auto const split_pos = divergence(slots_view, new_item, prefix_size);
        std::array<bool, 256> seen_bytes{};
        std::size_t child_count = 0;
        auto const count_label = [&](entry_type item_ref) {
            if (item_ref.value && item_ref.key.size() > split_pos) {
                auto byte_value = topology_ops::symbol(item_ref.key, split_pos);
                if (!std::exchange(seen_bytes[byte_value], true)) {
                    ++child_count;
                }
            }
        };
        count_label(new_item);
        for (auto const slot_ref : slots_view) {
            count_label(slot_ref);
        }
        auto const chain_size = split_pos - prefix_size;
        if (chain_size > bound_ || child_count > bound_ - chain_size ||
            !room(chain_size + child_count)) {
            return false;
        }

        auto scratch_view = arena_.scratch.first(Limit);
        std::size_t next_slot = 0;
        for (auto& old_item : slots_view) {
            if (old_item.value) {
                scratch_view[next_slot++] = old_item;
                old_item = {};
            }
        }
        for (;;) {
            auto& node_ref = arena_.nodes[node_id];
            node_ref.count = 0;
            node_ref.branch = true;
            --leaves_;
            if (prefix_size == split_pos) {
                break;
            }
            node_id = add_child(node_id, topology_ops::symbol(new_item.key, prefix_size));
            ++prefix_size;
        }
        auto const distribute = [&](entry_type item_ref) {
            if (item_ref.key.size() == split_pos) {
                block(node_id).front() = item_ref;
                return;
            }
            auto byte_value = topology_ops::symbol(item_ref.key, split_pos);
            auto target_id = child(node_id, byte_value);
            if (target_id == none) {
                target_id = add_child(node_id, byte_value);
            }
            put(target_id, item_ref, split_pos + 1);
        };
        for (auto& old_item : scratch_view) {
            distribute(old_item);
            old_item = {};
        }
        distribute(new_item);
        return true;
    }

    enum class mode { all, descendants, ancestors };

public:
    /** Borrowed terminal record. */
    using stored_type = T;
    /** Value of each mapping in the primary sequence. */
    using value_type = stored_type;
    /** Byte string with explicit length. */
    using key_type = std::string_view;
    /** Number of stored records. */
    using size_type = std::size_t;
    /** Iterator distance. */
    using difference_type = std::ptrdiff_t;
    /** Read-only reference to the borrowed record. */
    using const_reference = T const&;
    /** Iteration through a mutable binding also provides read-only access. */
    using reference = const_reference;

    /** Independent forward cursor over mappings, skipping empty slots. */
    class const_iterator
        : public boost::iterator_facade<const_iterator, T const, std::forward_iterator_tag> {
        friend class boost::iterator_core_access;
        friend class bucket_dictionary;
        bucket_dictionary const* tree_{};
        mode selection_{};
        key_type query_{};
        size_type position_{};
        T const* current_{};

        void seek() noexcept {
            current_ = nullptr;
            if (selection_ == mode::ancestors) {
                for (;;) {
                    current_ = tree_->find(query_.substr(0, position_));
                    if (current_ || position_ == query_.size()) {
                        return;
                    }
                    ++position_;
                }
            }
            while (position_ < tree_->bound_ * stride) {
                auto const& item_ref = tree_->arena_.entries[position_];
                if (item_ref.value &&
                    (selection_ == mode::all || item_ref.key.starts_with(query_))) {
                    current_ = item_ref.value;
                    return;
                }
                ++position_;
            }
        }

        const_iterator(bucket_dictionary const* tree_ptr, mode selection_type,
                       key_type query_key) noexcept
            : tree_(tree_ptr), selection_(selection_type), query_(query_key) {
            seek();
        }

        /** Borrow the record selected by seek. */
        [[nodiscard]] T const& dereference() const noexcept { return *current_; }

        /** Exhaust a completed prefix query or find the next matching record. */
        void increment() noexcept {
            if (selection_ == mode::ancestors && position_ == query_.size()) {
                current_ = nullptr;
            } else {
                ++position_;
                seek();
            }
        }

        /** The singular value marks the end of every query. */
        [[nodiscard]] bool equal(const_iterator const& other_iter) const noexcept {
            return ((current_ == nullptr) && (other_iter.current_ == nullptr)) ||
                   (tree_ == other_iter.tree_ && current_ == other_iter.current_ &&
                    position_ == other_iter.position_);
        }

    public:
        /** Construct the past-the-end value. */
        const_iterator() = default;
    };

    /** All access through this binding is read-only. */
    using iterator = const_iterator;
    /** Borrowed result of a prefix query. */
    using matches = std::ranges::subrange<const_iterator>;

    /**
     Compute element counts before allocating the backing arrays.
     @param node_count Budget of branches and buckets, including the root.
     @return Sizes or overflow when a count, index or backing byte size cannot fit.
    */
    [[nodiscard]] static boost::system::result<bucket_sizes> requirements(
        size_type node_count) noexcept {
        if constexpr (!sizing::scratch_fits) {
            return error::overflow;
        }
        if (node_count > sizing::node_limit) {
            return error::overflow;
        }
        return bucket_sizes{
            .nodes = node_count,
            .entries = node_count * stride,
            .links = sizing::links(node_count),
            .scratch = Limit,
        };
    }

    /**
     Initialize an empty free list in exclusive storage.
     @param node_store External buffers which outlive this binding.
    */
    explicit bucket_dictionary(Store node_store) noexcept : arena_(node_store) {
        bound_ = (std::min)(arena_.nodes.size(), arena_.entries.size() / stride);
        if (bound_ > none) {
            bound_ = 0;
        }
        clear();
    }

    /** Disallow two owners of one free list. */
    bucket_dictionary(bucket_dictionary const&) = delete;
    /** Do not rebind a live arena by assignment. */
    bucket_dictionary& operator=(bucket_dictionary const&) = delete;

    /** Number of mappings in the primary range. */
    [[nodiscard]] size_type size() const noexcept { return size_; }

    /** True if no terminal is present. */
    [[nodiscard]] bool empty() const noexcept { return size_ == 0; }

    /** Upper bound on mappings, subject to branch and link capacity. */
    [[nodiscard]] size_type capacity() const noexcept { return bound_ * Limit; }

    /** Number of active physical nodes. */
    [[nodiscard]] size_type node_count() const noexcept { return used_; }

    /** Number of nonempty leaf buckets. */
    [[nodiscard]] size_type leaf_count() const noexcept { return leaves_; }

    /** Remove all mappings and reset the arena without destroying external records. */
    void clear() noexcept {
        size_ = used_ = leaves_ = 0;
        root_ = free_ = none;
        for (auto node_pos = bound_; node_pos > 0; --node_pos) {
            auto& node_ref = arena_.nodes[node_pos - 1];
            node_ref = {};
            node_ref.parent = free_;
            free_ = static_cast<index_type>(node_pos - 1);
        }
        std::ranges::fill(arena_.entries.first(bound_ * stride), entry_type{});
    }

    /** First occupied mapping in physical order. */
    [[nodiscard]] const_iterator begin() const& noexcept { return {this, mode::all, {}}; }

    /** Past-the-end position. */
    [[nodiscard]] const_iterator end() const& noexcept { return {}; }

    /** First mapping for const traversal. */
    [[nodiscard]] const_iterator cbegin() const& noexcept { return begin(); }

    /** Past-the-end position for const traversal. */
    [[nodiscard]] const_iterator cend() const& noexcept { return end(); }

    /** Do not borrow a cursor from a temporary binding. */
    [[nodiscard]] const_iterator begin() const&& = delete;
    /** Do not borrow a cursor from a temporary binding. */
    [[nodiscard]] const_iterator end() const&& = delete;
    /** Do not borrow a cursor from a temporary binding. */
    [[nodiscard]] const_iterator cbegin() const&& = delete;
    /** Do not borrow a cursor from a temporary binding. */
    [[nodiscard]] const_iterator cend() const&& = delete;

    /**
     Look up one exact key.
     @param input_key Byte string, including any zero bytes.
     @return Address of the borrowed record or null.
    */
    [[nodiscard]] T const* find(key_type input_key) const noexcept {
        return lookup(input_key, false);
    }

    /**
     Match the longest retained ancestor.
     @param input_key Byte string to examine.
     @return Address of the longest prefix record or null.
    */
    [[nodiscard]] T const* longest_prefix(key_type input_key) const noexcept {
        return lookup(input_key, true);
    }

    /**
     Visit stored prefixes in increasing length order.
     @param input_key Borrowed query, kept alive while iterating.
     @return Forward range of matching records.
    */
    [[nodiscard]] matches common_prefixes(key_type input_key) const& noexcept {
        return {const_iterator{this, mode::ancestors, input_key}, end()};
    }

    /** No views into a temporary binding. */
    [[nodiscard]] matches common_prefixes(key_type) const&& = delete;

    /**
     Visit descendants in physical order without sorting hash slots.
     @param input_key Borrowed prefix, kept alive while iterating.
     @return Forward range of matching records.
    */
    [[nodiscard]] matches prefix_range(key_type input_key) const& noexcept {
        return {const_iterator{this, mode::descendants, input_key}, end()};
    }

    /** No views into a temporary binding. */
    [[nodiscard]] matches prefix_range(key_type) const&& = delete;

    /**
     Add an association after checking the full capacity needed for any split.
     @param input_key Stable immutable key, retained until erasure or clear.
     @param new_value Stable borrowed record.
     @return Success, conflict for a duplicate or insufficient capacity. A failure leaves all
       existing associations, ranges and counts unchanged.
    */
    [[nodiscard]] boost::system::result<void> insert(key_type input_key, T& new_value) noexcept {
        entry_type const new_item{input_key, std::addressof(new_value)};
        std::size_t prefix_size = 0;
        T const* ancestor_ref = nullptr;
        auto node_id = descend(input_key, prefix_size, ancestor_ref);
        if (node_id == none) {
            if (!room(1)) {
                return error::insufficient_capacity;
            }
            root_ = node_id = acquire(none, 0);
        }
        auto const& node_ref = arena_.nodes[node_id];
        if (node_ref.branch) {
            if (prefix_size == input_key.size()) {
                auto& terminal_ref = block(node_id).front();
                if (terminal_ref.value) {
                    return error::conflict;
                }
                terminal_ref = new_item;
            } else {
                if (!room(1)) {
                    return error::insufficient_capacity;
                }
                auto const next_id =
                    add_child(node_id, topology_ops::symbol(input_key, prefix_size));
                put(next_id, new_item, prefix_size + 1);
            }
        } else {
            auto const slots_view = block(node_id);
            auto const slot_id = search::locate(slots_view, node_ref.count, input_key, prefix_size);
            if (slot_id < stride && slots_view[slot_id].value &&
                slots_view[slot_id].key == input_key) {
                return error::conflict;
            }
            if (node_ref.count < Limit) {
                put(node_id, new_item, prefix_size, slot_id);
            } else if (!split(node_id, prefix_size, new_item)) {
                return error::insufficient_capacity;
            }
        }
        ++size_;
        return {};
    }

    /**
     Remove a mapping and prune vacant branches.
     @param input_key The exact byte string.
     @return True if a record was removed.
    */
    [[nodiscard]] bool erase(key_type input_key) noexcept {
        std::size_t prefix_size = 0;
        T const* ancestor_ref = nullptr;
        auto const node_id = descend(input_key, prefix_size, ancestor_ref);
        if (node_id == none) {
            return false;
        }
        auto const& node_ref = arena_.nodes[node_id];
        auto const slots_view = block(node_id);
        if (node_ref.branch) {
            if (prefix_size != input_key.size() || !slots_view.front().value) {
                return false;
            }
            slots_view.front() = {};
        } else {
            auto const slot_id = search::locate(slots_view, node_ref.count, input_key, prefix_size);
            if (slot_id == stride || !slots_view[slot_id].value ||
                slots_view[slot_id].key != input_key) {
                return false;
            }
            remove_entry(node_id, slot_id, prefix_size);
        }
        --size_;
        prune(node_id);
        return true;
    }
};

/** Fold explicit compatible byte dictionary settings into a single binding. */
template <class T, class Pack, class... Options>
    requires std::same_as<typename Pack::topology_type, byte_trie> &&
             std::same_as<typename Pack::materialization_type, bucketed_paths> &&
             burst_option<typename Pack::growth_type> && (common_option<Options> && ...) &&
             (std::same_as<bucket_layout_t<Pack>, bitmap_layout> ||
              std::same_as<bucket_layout_t<Pack>, dense_byte_layout>) &&
             bucket_store<T, bucket_store_t<T, Pack>>
struct tree_choice<T, Pack, Options...> {
    /** Canonical binding selected by the complete option pack. */
    using type = bucket_dictionary<T, Pack::growth_type::limit, bucket_layout_t<Pack>,
                                   bucket_store_t<T, Pack>>;
};

/** Describe the resolved byte dictionary without a runtime tag. */
template <class T, std::size_t Limit, class Layout, class Store>
struct tree_model<bucket_dictionary<T, Limit, Layout, Store>> {
    /** Selection by unsigned byte. */
    using topology_type = byte_trie;
    /** Buckets and shared prefixes retained in external spans. */
    using materialization_type = bucketed_paths;
    /** Explicit split threshold. */
    using growth_type = burst_growth<Limit>;
    /** Packed or direct child addressing. */
    using layout_type = Layout;
    /** Application-owned descriptor arena. */
    using store_type = Store;
    /** Storage type exposed to generic callers. */
    using storage_type = Store;
    /** No reduction is required for record lookup. */
    using reduction_type = void;
};
}  // namespace detail

/**
 Select an experimental byte trie with contiguous suffix buckets.
 @tparam T Borrowed record.
 @tparam Limit Positive burst threshold.
 @tparam Options Optional bucket arena and direct or packed addressing.
*/
template <class T, std::size_t Limit, class... Options>
    requires(detail::tree_option<Options> && ...) &&
                detail::configuration<
                    detail::tree_pack<topology<byte_trie>, materialization<bucketed_paths>,
                                      growth<burst_growth<Limit>>, Options...>,
                    byte_trie, bucketed_paths, burst_growth<Limit>>
using basic_burst_trie =
    detail::selected_tree<T, topology<byte_trie>, materialization<bucketed_paths>,
                          growth<burst_growth<Limit>>, Options...>::type;

/**
 Select an experimental HAT dictionary with open-addressed suffix buckets.
 @tparam T Borrowed record.
 @tparam Limit Positive burst threshold. Hash bucket capacity is twice this limit.
 @tparam Options Optional hash arena and direct or packed addressing.
*/
template <class T, std::size_t Limit, class... Options>
    requires(detail::tree_option<Options> && ...) &&
                std::same_as<
                    typename detail::tree_pack<storage<bucket_arena<T, std::uint32_t, hash_bucket>>,
                                               Options...>::storage_type::order_type,
                    hash_bucket>
using basic_hat_trie =
    basic_burst_trie<T, Limit, storage<bucket_arena<T, std::uint32_t, hash_bucket>>, Options...>;
}  // namespace webcpp::intrusive
#endif
