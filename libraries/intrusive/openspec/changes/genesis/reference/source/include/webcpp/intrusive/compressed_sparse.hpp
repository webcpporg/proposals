// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Retain compressed authenticated paths in a caller-owned arena. */
#ifndef WEBCPP_INTRUSIVE_COMPRESSED_SPARSE_HPP
#define WEBCPP_INTRUSIVE_COMPRESSED_SPARSE_HPP

#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/algorithm/sparse.hpp>
#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/sparse.hpp>
#include <webcpp/intrusive/trees/iterator.hpp>
#include <webcpp/intrusive/trees/operations.hpp>

#include <boost/assert.hpp>
#include <boost/system/error_code.hpp>
#include <boost/system/result.hpp>

#include <algorithm>
#include <array>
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

namespace webcpp::intrusive {
/** Retain every prefix with two or more descendants, plus each terminal. */
struct terminal_paths {};

/** Retain only terminals and actual binary forks. */
struct patricia_paths {};

/** Reconstruct skipped siblings from the edge endpoint. */
struct no_checkpoints {};

/** Follow a link across zero or more omitted unary positions. */
struct lifted_layout {};

/**
 Keep an intermediate commitment every K heights inside compressed edges.

 @tparam K Positive distance measured from leaf height zero.
*/
template <std::size_t K>
    requires(K > 0)
struct checkpoint_interval {};

/**
 Select authenticated path compression independently of record placement.

 @tparam Mode Either terminal_paths or patricia_paths.
 @tparam Checkpoints Either no_checkpoints or checkpoint_interval.
*/
template <class Mode = terminal_paths, class Checkpoints = no_checkpoints>
struct compressed_commitments {
    /** Retention of multi-key prefixes or only binary forks. */
    using mode_type = Mode;
    /** Additional retention of interior commitments. */
    using checkpoint_type = Checkpoints;
};

namespace detail {
/** End of a checkpoint chain, independent of the node link width. */
inline constexpr auto no_checkpoint = std::numeric_limits<std::size_t>::max();
/** Recognized checkpoint spacing, with zero meaning no checkpoints. */
template <class T>
struct checkpoint_step;

/** No extra commitment positions. */
template <>
struct checkpoint_step<no_checkpoints> : std::integral_constant<std::size_t, 0> {};

/** Interval measured from the leaves. */
template <std::size_t K>
struct checkpoint_step<checkpoint_interval<K>> : std::integral_constant<std::size_t, K> {};
/** Recognized retention strategy. */
template <class T>
concept path_mode = std::same_as<T, terminal_paths> || std::same_as<T, patricia_paths>;
/** Recognized checkpoint selection. */
template <class T>
concept path_cache = requires { checkpoint_step<T>::value; };

/** Test the logical key limit without shifting by the word width. */
template <std::size_t Depth>
[[nodiscard]] constexpr bool key_space(std::size_t leaf_count) noexcept {
    if constexpr (Depth < std::numeric_limits<std::size_t>::digits) {
        return leaf_count <= (std::size_t{1} << Depth);
    }
    return true;
}
}  // namespace detail

/**
 Bound the physical node count for a fixed-depth compressed tree.

 For terminal paths the worst case counts up to half as many distinct
 shared prefixes as keys at each level. A measured corpus can need far
 fewer records. An insertion checks actual space before publication.

 @tparam Depth Number of decisions per key.
 @tparam Index Unsigned link type with maximum value reserved for absence.
 @tparam Mode Terminal compaction or full Patricia compression.
 @param leaf_count Maximum simultaneous occupied keys.
 @return Slot bound or an invalid extent or overflow error.
*/
template <std::size_t Depth, detail::sparse_index Index = std::size_t,
          detail::path_mode Mode = terminal_paths>
    requires(Depth > 0 && Depth < detail::no_checkpoint)
[[nodiscard]] boost::system::result<std::size_t> compressed_storage_size(std::size_t leaf_count) {
    if (!detail::key_space<Depth>(leaf_count)) {
        return error::invalid_parameters;
    }
    constexpr auto max_slots = static_cast<std::size_t>(std::numeric_limits<Index>::max());
    if (leaf_count > max_slots) {
        return error::overflow;
    }
    if (leaf_count < 2) {
        return leaf_count;
    }
    if constexpr (std::same_as<Mode, patricia_paths>) {
        if (leaf_count - 1 > max_slots - leaf_count) {
            return error::overflow;
        }
        return leaf_count + (leaf_count - 1);
    }
    auto remaining_levels = Depth;
    std::size_t shared_count = 1;
    auto total_count = leaf_count;
    while (remaining_levels && shared_count < leaf_count / 2) {
        if (shared_count > max_slots - total_count) {
            return error::overflow;
        }
        total_count += shared_count;
        --remaining_levels;
        shared_count += std::min(shared_count, (leaf_count / 2) - shared_count);
    }
    if (remaining_levels > (max_slots - total_count) / shared_count) {
        return error::overflow;
    }
    return total_count + (remaining_levels * shared_count);
}

/**
 Bound separately allocated checkpoints without counting endpoints twice.

 @tparam Depth Number of logical branch decisions.
 @tparam Checkpoints Retention interval or no_checkpoints.
 @param leaf_count Maximum number of occupied keys.
 @return Checkpoint count or a size or extent error.
*/
template <std::size_t Depth, detail::path_cache Checkpoints>
    requires(Depth > 0 && Depth < detail::no_checkpoint)
[[nodiscard]] boost::system::result<std::size_t> compressed_checkpoint_size(
    std::size_t leaf_count) {
    if (!detail::key_space<Depth>(leaf_count)) {
        return error::invalid_parameters;
    }
    constexpr auto step_size = detail::checkpoint_step<Checkpoints>::value;
    if constexpr (step_size > 0 && step_size < Depth) {
        constexpr auto per_key = (Depth - 1) / step_size;
        if (leaf_count > detail::no_checkpoint / per_key) {
            return error::overflow;
        }
        return leaf_count * per_key;
    }
    return std::size_t{0};
}

/**
 A retained commitment strictly inside an edge.

 Keep all records disengaged before binding and untouched while bound.

 @tparam T Commitment type.
*/
template <class T>
struct compressed_checkpoint {
    /** Present only while attached to an edge. */
    std::optional<T> value{};
    /** Root-first depth of this interior commitment. */
    std::size_t depth{};
    /** Next deeper checkpoint or free-list link. */
    std::size_t next{detail::no_checkpoint};
};

namespace detail {
/** An endpoint label, child links and chain of retained interiors. */
template <std::size_t Depth, class Index, class Height>
struct compressed_descriptor {
    /** Representative key, significant only through depth. */
    lsb_path<Depth>::key_type key{};
    /** A vacant slot uses the first link for the free list. */
    std::array<Index, 2> children{};
    /** Root-first depth of this physical endpoint. */
    Height depth{};
    /** First retained interior on the incoming edge. */
    std::size_t head{no_checkpoint};
};

/** Borrow both commitments and the path descriptor. */
template <class T, class Descriptor>
struct compressed_fields {
    /** Endpoint value. */
    std::optional<T>& value;
    /** Commitment at the top of its incoming edge. */
    std::optional<T>& top;
    /** Address and checkpoint metadata. */
    Descriptor& path;
};

/** A complete row with independent commitment lifetimes. */
template <class T, class Descriptor>
struct compressed_slot {
    /** Endpoint value. */
    std::optional<T> value{};
    /** Commitment at the top of its incoming edge. */
    std::optional<T> top{};
    /** Address and checkpoint metadata. */
    Descriptor path{};
};

/** Store either rows or columns while exposing identical publication operations. */
template <class T, std::size_t Depth, class Index, class Height, bool Columns>
class compact_arena : private sparse_binding {
public:
    /** Commitment at one position. */
    using value_type = T;
    /** Links reserve their maximum for absence. */
    using index_type = Index;
    /** Root-first endpoint depth. */
    using depth_type = Height;
    /** Fixed logical depth. */
    static constexpr std::size_t depth = Depth;
    /** Metadata column shared by both layouts. */
    using descriptor_type = compressed_descriptor<Depth, Index, Height>;
    /** One row of interleaved records. */
    using slot_type = compressed_slot<T, descriptor_type>;
    /** Aggregate per-position stride across the borrowed arrays. */
    static constexpr std::size_t slot_bytes =
        Columns ? sizeof(descriptor_type) + (2 * sizeof(std::optional<T>)) : sizeof(slot_type);

private:
    /** Separate endpoint, edge and descriptor columns. */
    struct fields {
        /** Commitment at the endpoint. */
        std::span<std::optional<T>> values;
        /** Commitment at the implicit incoming position. */
        std::span<std::optional<T>> tops;
        /** Endpoint labels and links. */
        std::span<descriptor_type> paths;
    };

    /** One physical representation selected statically. */
    std::conditional_t<Columns, fields, std::span<slot_type>> data_;
    /** Caller-owned interior values. */
    std::span<compressed_checkpoint<T>> cache_;
    friend struct trees::storage_traits<compact_arena>;

    /** Borrow fields without converting between representations. */
    [[nodiscard]] compressed_fields<T, descriptor_type> slot(std::size_t slot_id) noexcept {
        if constexpr (Columns) {
            return {data_.values[slot_id], data_.tops[slot_id], data_.paths[slot_id]};
        } else {
            auto& node_slot = data_[slot_id];
            return {node_slot.value, node_slot.top, node_slot.path};
        }
    }

    /** Require one metadata record and two optional values per slot. */
    [[nodiscard]] bool valid() const noexcept {
        if constexpr (Columns) {
            return data_.values.size() == data_.tops.size() &&
                   data_.values.size() == data_.paths.size();
        }
        return true;
    }

public:
    /** Borrow a contiguous table of rows and optional checkpoint table. */
    explicit compact_arena(std::span<slot_type> node_slots,
                           std::span<compressed_checkpoint<T>> cache_slots = {}) noexcept
        requires(!Columns)
        : data_(node_slots), cache_(cache_slots) {}

    /** Borrow three parallel columns and optional checkpoint table. */
    compact_arena(std::span<std::optional<T>> node_values, std::span<std::optional<T>> top_values,
                  std::span<descriptor_type> node_paths,
                  std::span<compressed_checkpoint<T>> cache_slots = {}) noexcept
        requires Columns
        : data_{node_values, top_values, node_paths}, cache_(cache_slots) {}

    /** Number of endpoint slots before binding validation. */
    [[nodiscard]] std::size_t capacity() const noexcept {
        if constexpr (Columns) {
            return data_.values.size();
        } else {
            return data_.size();
        }
    }

    /** Number of available interior records. */
    [[nodiscard]] std::size_t checkpoint_capacity() const noexcept { return cache_.size(); }
};

/** Staging for a single logical position on the path. */
template <class T, class Index>
struct compact_frame {
    /** Value to publish only after all checks pass. */
    std::optional<T> candidate{};
    /** Original physical position when retained. */
    Index previous{std::numeric_limits<Index>::max()};
    /** Opposite physical child, possibly reached through an implicit path. */
    Index sibling{std::numeric_limits<Index>::max()};
    /** Orientation of the edited path. */
    bool right{};
    /** Whether some key will remain at this prefix. */
    bool occupied{};
    /** Whether this prefix requires a physical endpoint. */
    bool keep{};
    /** Whether the original edge must be split here. */
    bool split{};
};

/** Shared mutation and observation over a compressed arena. */
template <class Store, class Retention, class Bits, class Empty, class Parent, class Extract>
class compact_impl;
}  // namespace detail

/**
 Borrow an array of compressed endpoint records.

 Supply a span of slot_type and an optional span of compressed_checkpoint.
 Keep both spans disjoint and alive until the tree releases the arena.

 @tparam T Commitment type.
 @tparam Depth Positive key width in bits.
 @tparam Index Unsigned link type with maximum value reserved.
 @tparam Height Unsigned integer wide enough to represent Depth.
*/
template <class T, std::size_t Depth = 256, detail::sparse_index Index = std::size_t,
          detail::sparse_index Height = std::conditional_t<
              (Depth <= std::numeric_limits<std::uint16_t>::max()), std::uint16_t, std::size_t>>
    requires(Depth > 0 && Depth < detail::no_checkpoint &&
             Depth <= std::numeric_limits<Height>::max())
using compressed_sparse_aos = detail::compact_arena<T, Depth, Index, Height, false>;

/**
 Borrow parallel columns of endpoint values, edge values and descriptors.

 Supply equal spans of optional commitments and descriptor_type and an
 optional span of compressed_checkpoint. Keep all storage disjoint.

 @tparam T Commitment type.
 @tparam Depth Positive key width in bits.
 @tparam Index Unsigned link type with maximum value reserved.
 @tparam Height Unsigned integer wide enough to represent Depth.
*/
template <class T, std::size_t Depth = 256, detail::sparse_index Index = std::size_t,
          detail::sparse_index Height = std::conditional_t<
              (Depth <= std::numeric_limits<std::uint16_t>::max()), std::uint16_t, std::size_t>>
    requires(Depth > 0 && Depth < detail::no_checkpoint &&
             Depth <= std::numeric_limits<Height>::max())
using compressed_sparse_soa = detail::compact_arena<T, Depth, Index, Height, true>;

namespace detail {
/** Recognize only storage adapters with nonthrowing publication. */
template <class T>
inline constexpr bool compact_storage = false;
/** Both layouts implement the same opaque record-access contract. */
template <class T, std::size_t Depth, class Index, class Height, bool Columns>
inline constexpr bool compact_storage<compact_arena<T, Depth, Index, Height, Columns>> = true;
/** Recognize only authenticated path materializations. */
template <class T>
inline constexpr bool authenticated_paths = false;
/** Prefix records and commitments have distinct selection contracts. */
template <path_mode Mode, path_cache Checkpoints>
inline constexpr bool authenticated_paths<compressed_commitments<Mode, Checkpoints>> = true;
}  // namespace detail

/**
 Count storage bytes for disjoint node and checkpoint arrays.

 This includes padding within each row or column element. Add any alignment
 gaps required by a custom single-block allocation separately. No count
 includes the binding, scratch space or a batch shadow.

 @tparam Store Selected compressed row or column adapter.
 @param node_slots Number of reserved physical positions.
 @param checkpoint_slots Number of reserved checkpoint positions.
 @return Total array bytes or an overflow error before multiplication or addition.
*/
template <class Store>
    requires detail::compact_storage<Store>
[[nodiscard]] boost::system::result<std::size_t> compressed_storage_bytes(
    std::size_t node_slots, std::size_t checkpoint_slots) {
    constexpr auto index_limit = std::numeric_limits<typename Store::index_type>::max();
    constexpr auto byte_limit = std::numeric_limits<std::size_t>::max();
    constexpr auto entry_bytes = sizeof(compressed_checkpoint<typename Store::value_type>);
    if (node_slots >
        std::min(static_cast<std::size_t>(index_limit), byte_limit / Store::slot_bytes)) {
        return error::overflow;
    }
    auto const node_bytes = node_slots * Store::slot_bytes;
    if (checkpoint_slots > (byte_limit - node_bytes) / entry_bytes) {
        return error::overflow;
    }
    return node_bytes + (checkpoint_slots * entry_bytes);
}

namespace trees {
/**
 Translate either row or column storage into borrowed fields.

 @tparam T Compressed row or column storage with fixed depth and link width.
*/
template <class T>
    requires ::webcpp::intrusive::detail::compact_storage<T>
struct storage_traits<T> {
    /** Reserved absent child link. */
    static constexpr auto absent = std::numeric_limits<typename T::index_type>::max();

private:
    template <class, class, class, class, class, class>
    friend class ::webcpp::intrusive::detail::compact_impl;
    using store_type = T;

    [[nodiscard]] static boost::system::error_code claim(store_type& node_store) noexcept {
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
            auto const node_slot = node_store.slot(slot_id);
            if (node_slot.value.has_value() || node_slot.top.has_value()) {
                return error::invalid_state;
            }
        }
        for (auto const& cache_slot : node_store.cache_) {
            if (cache_slot.value) {
                return error::invalid_state;
            }
        }
        node_store.bound = true;
        return {};
    }

    static void release(store_type& node_store) noexcept { node_store.bound = false; }

    [[nodiscard]] static auto slot(store_type& node_store, std::size_t slot_id) noexcept {
        return node_store.slot(slot_id);
    }

    [[nodiscard]] static auto& checkpoint(store_type& node_store, std::size_t slot_id) noexcept {
        return node_store.cache_[slot_id];
    }
};

/** Select explicit endpoints separately from virtual steps inside an edge. */
template <>
struct layout_traits<lifted_layout> {
    /**
     Test whether a logical depth reaches the next retained position.
     @tparam Descriptor Endpoint metadata.
     @param node_path Incoming edge descriptor.
     @param node_depth Current depth from the root.
     @return True at the physical endpoint.
    */
    template <class Descriptor>
    [[nodiscard]] static constexpr bool endpoint(Descriptor const& node_path,
                                                 std::size_t node_depth) noexcept {
        return node_path.depth == node_depth;
    }
};

/**
 Decide whether a branch or an intermediate value needs storage.

 @tparam Order Retained edge positions and checkpoint interval.
*/
template <class Order>
    requires ::webcpp::intrusive::detail::authenticated_paths<Order>
struct materialization_traits<Order, lifted_layout> {
    /** Distance between retained heights, zero when disabled. */
    static constexpr auto interval =
        ::webcpp::intrusive::detail::checkpoint_step<typename Order::checkpoint_type>::value;

    /**
     Select an occupied branch for retention.
     @param both_children Whether this step is a fork.
     @param multiple_leaves Whether at least two keys share the prefix.
     @return Whether to allocate an endpoint.
    */
    [[nodiscard]] static constexpr bool retain(bool both_children, bool multiple_leaves) noexcept {
        return std::same_as<typename Order::mode_type, terminal_paths> ? multiple_leaves
                                                                       : both_children;
    }

    /**
     Check an interior position for retention.
     @param node_height Positive height measured from the terminal.
     @return True at retained multiples of the interval.
    */
    [[nodiscard]] static constexpr bool checkpoint(std::size_t node_height) noexcept {
        if constexpr (interval != 0) {
            return node_height != 0 && node_height % interval == 0;
        }
        return false;
    }
};

/** Reuse vacant links before extending the high-water mark. */
template <>
struct growth_traits<keyed_growth, lifted_layout> {
private:
    template <class, class, class, class, class, class>
    friend class ::webcpp::intrusive::detail::compact_impl;

    template <class Index, class Next>
    [[nodiscard]] static Index acquire(Index& free_head, std::size_t& high_water, Index absent_id,
                                       Next next_link) noexcept {
        if (free_head == absent_id) {
            return static_cast<Index>(high_water++);
        }
        auto const current_id = free_head;
        free_head = next_link(current_id);
        return current_id;
    }
};

/**
 Select occupied physical records in arena order.

 @tparam Order Retained edge positions and checkpoint interval.
*/
template <class Order>
    requires ::webcpp::intrusive::detail::authenticated_paths<Order>
struct traversal_traits<Order, lifted_layout> {
private:
    template <class, class, class, class, class, class>
    friend class ::webcpp::intrusive::detail::compact_impl;

    template <class Fields>
    [[nodiscard]] static bool live(Fields const& node_slot, bool leaves_only,
                                   std::size_t tree_depth) noexcept {
        return node_slot.value.has_value() && (!leaves_only || node_slot.path.depth == tree_depth);
    }
};

/** Reconstruct omitted logical positions using the same ordered reduction as linked paths. */
template <>
struct reduction_traits<lifted_layout> {
    /**
     Lift a commitment through one or more implicit unary positions.

     @tparam Depth Number of logical key decisions.
     @tparam T Commitment type.
     @tparam Key Key representation.
     @tparam Bits Root-first bit reader.
     @tparam Empty Canonical empty chain callback.
     @tparam Parent Checked ordered reduction.
     @param start_value Commitment at the source depth.
     @param leaf_key Representative key of the occupied edge.
     @param source_depth Current depth from the root.
     @param target_depth Destination no deeper than the source.
     @param path_bits Orientation of root-first decisions.
     @param empty_at Empty commitment by height.
     @param node_parent Branch commitment by parent height.
     @return Reconstructed commitment, invalid bounds or the first callback error.
    */
    template <std::size_t Depth, class T, class Key, class Bits, class Empty, class Parent>
        requires ::webcpp::intrusive::detail::sparse_path<Bits, Key, Depth> &&
                 ::webcpp::intrusive::detail::sparse_empties<Empty, T> &&
                 ::webcpp::intrusive::detail::sparse_combiner<Parent, T> && std::movable<T>
    [[nodiscard]] static boost::system::result<T> lift(T start_value, Key const& leaf_key,
                                                       std::size_t source_depth,
                                                       std::size_t target_depth,
                                                       Bits const& path_bits, Empty const& empty_at,
                                                       Parent const& node_parent) {
        if (source_depth > Depth || target_depth > source_depth) {
            return error::invalid_parameters;
        }
        while (source_depth > target_depth) {
            auto const node_height = Depth - source_depth;
            auto sibling_value = empty_at(std::size_t{node_height});
            if (!sibling_value.has_value()) {
                return sibling_value.error();
            }
            --source_depth;
            auto next_value = reduction_traits<linked_layout>::parent(
                node_parent, node_height + 1,
                topology_traits<binary_trie>::right(path_bits, leaf_key, source_depth), start_value,
                *sibling_value);
            if (!next_value.has_value()) {
                return next_value.error();
            }
            start_value = std::move(*next_value);
        }
        return start_value;
    }
};
}  // namespace trees

namespace detail {
/** An exclusive binding over either orientation of the external columns. */
template <class Store, class Retention, class Bits, class Empty, class Parent, class Extract>
class compact_impl {
public:
    /** Endpoint commitment in the arena. */
    using stored_type = Store::value_type;
    /** Value of each retained endpoint. */
    using value_type = stored_type;
    /** Number of retained endpoints, excluding checkpoints. */
    using size_type = std::size_t;
    /** Borrowed record representation. */
    using storage_type = Store;
    /** Link width selected by the arena. */
    using index_type = Store::index_type;
    /** Key supplied to the bit reader. */
    using key_type = Bits::key_type;
    /** Staging for one position during an edit. */
    using frame_type = compact_frame<value_type, index_type>;
    /** Number of logical decisions and siblings. */
    static constexpr auto depth = Store::depth;
    /** Frames needed by a single edit or ordered batch. */
    static constexpr auto workspace_size = depth + 1;

    /** An ordered batch operation, with a missing value denoting erase. */
    struct edit_type {
        /** Path to replace or remove. */
        key_type key{};
        /** New commitment or removal. */
        std::optional<value_type> value{};
    };

private:
    using records = trees::storage_traits<Store>;
    using retention = trees::materialization_traits<Retention, lifted_layout>;
    using decisions = trees::topology_traits<binary_trie>;
    using traversal = trees::traversal_traits<Retention, lifted_layout>;
    using growth_rules = trees::growth_traits<keyed_growth, lifted_layout>;
    using checked_value = boost::system::result<value_type>;
    using checked_edit = boost::system::result<void>;
    using frames = std::span<frame_type>;
    static constexpr auto absent = records::absent;

    /** Both free lists are private to the binding. */
    struct counters {
        /** Physical root or absence. */
        index_type root_id{absent};
        /** Released node slots. */
        index_type first_free{absent};
        /** Number of retained positions. */
        std::size_t used{};
        /** Number of occupied keys. */
        std::size_t leaves{};
        /** One past all used or recycled endpoints. */
        std::size_t watermark{};
        /** Released checkpoint slots. */
        std::size_t cache_free{no_checkpoint};
        /** Number of retained checkpoint positions. */
        std::size_t cached{};
        /** One past all used or recycled checkpoints. */
        std::size_t cache_mark{};
    };

    /** Operations shared by a binding and its staged batch edits. */
    struct operations {
        Empty empty_at;  ///< Supply a commitment by height.
        Parent combine;  ///< Reduce an ordered pair.
        Bits bit_at;     ///< Read the direction for a logical depth.
        Extract key_of;  ///< Project a record to its key.
    };

    Store& store_;
    operations ops_;
    boost::system::error_code status_{};
    counters state_{};

    /** All callers exclude the sentinel first. */
    [[nodiscard]] auto node(index_type node_id) const noexcept {
        return records::slot(store_, node_id);
    }

    /** Read or publish a checkpoint through the active binding. */
    [[nodiscard]] auto& cache(std::size_t cache_id) const noexcept {
        return records::checkpoint(store_, cache_id);
    }

    /** Read a canonical empty value or a retained incoming commitment. */
    [[nodiscard]] checked_value incoming(index_type node_id, std::size_t node_height) const {
        if (node_id == absent) {
            return ops_.empty_at(auto(node_height));
        }
        return read_slot<value_type>{}(node(node_id).top);
    }

    /** Choose the nearest retained commitment at or below the required position. */
    [[nodiscard]] checked_value reconstruct(index_type node_id, std::size_t target_depth) const {
        auto const node_slot = node(node_id);
        auto const& node_path = node_slot.path;
        std::size_t start_depth = node_path.depth;
        auto const* start_value = std::addressof(read_slot<value_type>{}(node_slot.value));
        if (retention::interval > 0) {
            auto cache_id = node_path.head;
            while (cache_id != no_checkpoint) {
                auto const& cached_value = cache(cache_id);
                if (cached_value.depth >= target_depth) {
                    start_depth = cached_value.depth;
                    start_value = std::addressof(read_slot<value_type>{}(cached_value.value));
                    break;
                }
                cache_id = cached_value.next;
            }
        }
        return trees::reduction_traits<lifted_layout>::lift<depth>(
            *start_value, node_path.key, start_depth, target_depth, ops_.bit_at, ops_.empty_at,
            ops_.combine);
    }

    /** Follow one logical decision, retaining the endpoint while crossing an edge. */
    [[nodiscard]] index_type descend(index_type node_id, key_type const& leaf_key,
                                     std::size_t node_depth, frame_type& path_step) const {
        path_step.right = decisions::right(ops_.bit_at, leaf_key, node_depth);
        if (node_id == absent) {
            return absent;
        }
        auto const& node_path = node(node_id).path;
        if (trees::layout_traits<lifted_layout>::endpoint(node_path, node_depth)) {
            path_step.previous = node_id;
            path_step.sibling = node_path.children[!path_step.right];
            return node_path.children[path_step.right];
        }
        if (path_step.right != decisions::right(ops_.bit_at, node_path.key, node_depth)) {
            path_step.sibling = node_id;
            path_step.split = true;
            return absent;
        }
        return node_id;
    }

    /** Divergence inside an edge is the only case requiring sibling reduction. */
    [[nodiscard]] checked_value sibling(frame_type const& path_step,
                                        std::size_t child_depth) const {
        if (path_step.split) {
            return reconstruct(path_step.sibling, child_depth);
        }
        return incoming(path_step.sibling, depth - child_depth);
    }

    /** Identify old positions and the shape after publication without touching live records. */
    void plan(key_type const& leaf_key, bool keep_leaf, frames path_work) const {
        auto node_id = state_.root_id;
        for (std::size_t node_depth = 0; node_depth < depth; ++node_depth) {
            path_work[node_depth] = frame_type{};
            node_id = descend(node_id, leaf_key, node_depth, path_work[node_depth]);
        }
        auto& terminal_frame = path_work[depth];
        terminal_frame = frame_type{};
        terminal_frame.previous = node_id;
        terminal_frame.keep = keep_leaf;
        terminal_frame.occupied = keep_leaf;
        bool multiple_leaves = false;
        for (auto child_depth = depth; child_depth > 0; --child_depth) {
            auto& parent_step = path_work[child_depth - 1];
            auto const has_child = path_work[child_depth].occupied;
            auto const has_sibling = parent_step.sibling != absent;
            bool const fork_here = has_child && has_sibling;
            parent_step.occupied = has_child || has_sibling;
            multiple_leaves = multiple_leaves || fork_here ||
                              (has_sibling && node(parent_step.sibling).path.depth < depth);
            parent_step.keep = retention::retain(fork_here, multiple_leaves);
        }
    }

    /** A split retires only the shallower prefix of its original checkpoint chain. */
    [[nodiscard]] std::size_t retired(index_type node_id,
                                      std::size_t through_depth) const noexcept {
        if (node_id == absent) {
            return 0;
        }
        auto cache_id = node(node_id).path.head;
        std::size_t count_value = 0;
        while (cache_id != no_checkpoint && cache(cache_id).depth <= through_depth) {
            ++count_value;
            cache_id = cache(cache_id).next;
        }
        return count_value;
    }

    /** When extending a lifted edge upward, its old top becomes an interior position. */
    [[nodiscard]] bool needs_checkpoint(frames path_work, std::size_t node_depth) const noexcept {
        auto const& path_step = path_work[node_depth];
        if (path_step.keep || !path_step.occupied ||
            !retention::checkpoint(depth - node_depth - 1)) {
            return false;
        }
        auto const& next_step = path_work[node_depth + 1];
        return next_step.occupied ? !next_step.keep
                                  : node(path_step.sibling).path.depth > node_depth + 1;
    }

    /** Count reusable slots exactly, including the partial retirement of a split edge. */
    [[nodiscard]] bool fits(frames path_work) const noexcept {
        std::size_t available_slots = capacity() - state_.used;
        std::size_t available_cache = store_.checkpoint_capacity() - state_.cached;
        std::size_t needed_slots = 0;
        std::size_t needed_cache = 0;
        for (std::size_t node_depth = 0; node_depth <= depth; ++node_depth) {
            auto const& path_step = path_work[node_depth];
            available_slots += static_cast<std::size_t>(path_step.previous != absent);
            needed_slots += static_cast<std::size_t>(path_step.keep);
            if (retention::interval > 0) {
                available_cache += retired(path_step.previous, depth);
                if (path_step.split) {
                    available_cache += retired(path_step.sibling, node_depth + 1);
                }
                if (node_depth < depth && needs_checkpoint(path_work, node_depth)) {
                    ++needed_cache;
                }
            }
        }
        return needed_slots <= available_slots && needed_cache <= available_cache;
    }

    /** Compute the full logical path without changing any checkpoint or physical link. */
    [[nodiscard]] checked_edit reduce(value_type const* leaf_value, frames path_work,
                                      std::optional<value_type>& split_value) const {
        auto empty_leaf = ops_.empty_at(std::size_t{0});
        if (!empty_leaf.has_value()) {
            return empty_leaf.error();
        }
        if (leaf_value != nullptr && *leaf_value == *empty_leaf) {
            return error::invalid_parameters;
        }
        path_work[depth].candidate.emplace(leaf_value != nullptr ? *leaf_value : *empty_leaf);
        for (auto child_depth = depth; child_depth > 0; --child_depth) {
            auto& path_step = path_work[child_depth - 1];
            auto other_value = sibling(path_step, child_depth);
            if (!other_value.has_value()) {
                return other_value.error();
            }
            if (path_step.split) {
                split_value.emplace(*other_value);
            }
            auto parent_value = trees::reduction_traits<linked_layout>::parent(
                ops_.combine, depth - child_depth + 1, path_step.right,
                read_slot<value_type>{}(path_work[child_depth].candidate), *other_value);
            if (!parent_value.has_value()) {
                return parent_value.error();
            }
            path_step.candidate.emplace(std::move(*parent_value));
        }
        return {};
    }

    /** Release checkpoints above a split or all checkpoints on a replaced edge. */
    void release_cache(index_type node_id, std::size_t through_depth) noexcept {
        auto& cache_head = node(node_id).path.head;
        while (cache_head != no_checkpoint && cache(cache_head).depth <= through_depth) {
            auto const old_head = cache_head;
            auto& cache_slot = cache(old_head);
            cache_head = cache_slot.next;
            cache_slot.value.reset();
            cache_slot.next = state_.cache_free;
            state_.cache_free = old_head;
            --state_.cached;
        }
    }

    /** Retire stale interiors before reusing slots elsewhere on this path. */
    void retire(frames path_work, std::optional<value_type> const& split_value) noexcept {
        for (std::size_t node_depth = 0; node_depth <= depth; ++node_depth) {
            auto const& path_step = path_work[node_depth];
            if (path_step.split) {
                release_cache(path_step.sibling, node_depth + 1);
                node(path_step.sibling).top.emplace(read_slot<value_type>{}(split_value));
            }
            if (path_step.previous == absent) {
                continue;
            }
            release_cache(path_step.previous, depth);
            if (!path_step.keep) {
                auto const node_slot = node(path_step.previous);
                node_slot.value.reset();
                node_slot.top.reset();
                node_slot.path.children[0] = state_.first_free;
                state_.first_free = path_step.previous;
                --state_.used;
            }
        }
    }

    /** Prepend one interior commitment in increasing root-first depth order. */
    void save(index_type node_id, std::size_t node_depth) noexcept {
        auto const cache_id =
            growth_rules::acquire(state_.cache_free, state_.cache_mark, no_checkpoint,
                                  [this](std::size_t free_id) { return cache(free_id).next; });
        auto& cache_slot = cache(cache_id);
        auto const node_slot = node(node_id);
        cache_slot.value.emplace(read_slot<value_type>{}(node_slot.top));
        cache_slot.depth = node_depth;
        cache_slot.next = node_slot.path.head;
        node_slot.path.head = cache_id;
        ++state_.cached;
    }

    /** Publish a retained endpoint with links to both ordered subtrees. */
    [[nodiscard]] index_type attach(frame_type const& path_step, key_type const& leaf_key,
                                    std::size_t node_depth, index_type child_id) noexcept {
        auto node_id = path_step.previous;
        if (node_id == absent) {
            node_id = growth_rules::acquire(
                state_.first_free, state_.watermark, absent,
                [this](index_type free_id) { return node(free_id).path.children[0]; });
            ++state_.used;
        }
        auto const node_slot = node(node_id);
        node_slot.path.head = no_checkpoint;
        node_slot.path.key = leaf_key;
        node_slot.path.depth = static_cast<Store::depth_type>(node_depth);
        node_slot.path.children[path_step.right] = child_id;
        node_slot.path.children[!path_step.right] = path_step.sibling;
        node_slot.value.emplace(read_slot<value_type>{}(path_step.candidate));
        node_slot.top.emplace(read_slot<value_type>{}(path_step.candidate));
        return node_id;
    }

    /** The caller has completed all fallible operations before this point. */
    void publish(key_type const& leaf_key, frames path_work,
                 std::optional<value_type> const& split_value) noexcept {
        retire(path_work, split_value);
        auto child_id = absent;
        for (auto frame_count = workspace_size; frame_count > 0; --frame_count) {
            auto const node_depth = frame_count - 1;
            auto const& path_step = path_work[node_depth];
            if (path_step.keep) {
                child_id = attach(path_step, leaf_key, node_depth, child_id);
            } else if (path_step.occupied) {
                if (child_id == absent) {
                    child_id = path_step.sibling;
                }
                if (retention::interval > 0) {
                    if (needs_checkpoint(path_work, node_depth)) {
                        save(child_id, node_depth + 1);
                    }
                }
                node(child_id).top.emplace(read_slot<value_type>{}(path_step.candidate));
            }
        }
        state_.root_id = child_id;
        if (path_work[depth].previous == absent) {
            ++state_.leaves;
        }
        if (!path_work[depth].keep) {
            --state_.leaves;
        }
    }

    /** Stage shape, resources and commitments before publishing the new state. */
    [[nodiscard]] checked_edit edit(key_type const& leaf_key, value_type const* leaf_value,
                                    frames path_work) {
        if (status_) {
            return status_;
        }
        if (path_work.size() < workspace_size) {
            return error::insufficient_capacity;
        }
        plan(leaf_key, leaf_value != nullptr, path_work);
        if ((leaf_value == nullptr) && path_work[depth].previous == absent) {
            return {};
        }
        if (!fits(path_work)) {
            return error::insufficient_capacity;
        }
        std::optional<value_type> split_value;
        auto const staged_path = reduce(leaf_value, path_work, split_value);
        if (!staged_path) {
            return staged_path.error();
        }
        publish(leaf_key, path_work, split_value);
        return {};
    }

    /** Clone a validated binding into a disjoint arena with the same capacities. */
    void copy_state(compact_impl const& source_tree) noexcept {
        clear();
        for (std::size_t slot_id = 0; slot_id < source_tree.state_.watermark; ++slot_id) {
            auto const from_slot = records::slot(source_tree.store_, slot_id);
            auto const to_slot = records::slot(store_, slot_id);
            to_slot.path = from_slot.path;
            if (from_slot.value) {
                to_slot.value.emplace(read_slot<value_type>{}(from_slot.value));
                to_slot.top.emplace(read_slot<value_type>{}(from_slot.top));
            }
        }
        for (std::size_t cache_id = 0; cache_id < source_tree.state_.cache_mark; ++cache_id) {
            auto const& from_slot = source_tree.cache(cache_id);
            auto& to_slot = cache(cache_id);
            to_slot.depth = from_slot.depth;
            to_slot.next = from_slot.next;
            if (from_slot.value) {
                to_slot.value.emplace(read_slot<value_type>{}(from_slot.value));
            }
        }
        state_ = source_tree.state_;
    }

    /** Iterators own a selection flag and a pointer to the stable binding. */
    struct node_access {
        /** Read-only endpoint reference. */
        using reference = value_type const&;
        /** Owning binding for the traversal domain. */
        compact_impl const* owner{};
        /** Select terminals only. */
        bool leaves_only{};

        /** One past the visited slots. */
        [[nodiscard]] std::size_t limit() const noexcept { return owner->state_.watermark; }

        /** Skip holes and optionally skip branches. */
        [[nodiscard]] bool live(std::size_t slot_id) const noexcept {
            return traversal::live(records::slot(owner->store_, slot_id), leaves_only, depth);
        }

        /** Read the engaged endpoint. */
        [[nodiscard]] reference read(std::size_t slot_id) const noexcept {
            return read_slot<value_type>{}(records::slot(owner->store_, slot_id).value);
        }

        /** Compare traversal domains. */
        bool operator==(node_access const&) const noexcept = default;
    };

public:
    /** Claim exclusive access and check slot widths and occupancies. */
    compact_impl(Store& node_store, Empty empty_at, Parent node_parent, Bits path_bits = {},
                 Extract key_of = {})
        : store_(node_store),
          ops_{
              .empty_at = Empty(std::move(empty_at)),
              .combine = Parent(std::move(node_parent)),
              .bit_at = Bits(std::move(path_bits)),
              .key_of = Extract(std::move(key_of)),
          },
          status_(records::claim(store_)) {}

    /** Keep iterators and arena ownership attached to a single binding. */
    compact_impl(compact_impl const&) = delete;
    /** An active binding cannot be reassigned. */
    compact_impl& operator=(compact_impl const&) = delete;

    /** End endpoint and checkpoint lifetimes before releasing the arena. */
    ~compact_impl() {
        if (!status_) {
            clear();
            records::release(store_);
        }
    }

    /** Report any binding failure without claiming a second owner's records. */
    [[nodiscard]] checked_edit status() const {
        if (status_) {
            return status_;
        }
        return {};
    }

    /** Number of live physical positions, excluding interior checkpoints. */
    [[nodiscard]] std::size_t size() const noexcept { return state_.used; }

    /** Number of external node slots. */
    [[nodiscard]] std::size_t capacity() const noexcept { return store_.capacity(); }

    /** Whether there are no occupied keys. */
    [[nodiscard]] bool empty() const noexcept { return state_.used == 0; }

    /** Number of occupied terminals. */
    [[nodiscard]] std::size_t leaf_count() const noexcept { return state_.leaves; }

    /** Number of live interior commitments. */
    [[nodiscard]] std::size_t checkpoint_count() const noexcept { return state_.cached; }

    /** Read-only cursor over retained endpoint values. */
    using const_iterator = tree_iterator<node_access>;
    /** All mutations go through checked operations. */
    using iterator = const_iterator;
    /** Signed distance between retained endpoints. */
    using difference_type = std::iter_difference_t<const_iterator>;
    /** Read-only reference to a stored commitment. */
    using reference = std::iter_reference_t<iterator>;
    /** A constant binding exposes the same commitments. */
    using const_reference = reference;
    /** Reverse traversal of the same physical slots. */
    using const_reverse_iterator = std::reverse_iterator<const_iterator>;
    /** A mutable binding also yields read-only references. */
    using reverse_iterator = const_reverse_iterator;

    /** First live endpoint in slot order. */
    [[nodiscard]] const_iterator begin() const& noexcept { return {{this, false}, 0}; }

    /** Sentinel after all visited slots. */
    [[nodiscard]] const_iterator end() const& noexcept { return {{this, false}, state_.watermark}; }

    /** First retained commitment. */
    [[nodiscard]] const_iterator cbegin() const& noexcept { return begin(); }

    /** One past the last commitment. */
    [[nodiscard]] const_iterator cend() const& noexcept { return end(); }

    /** Last live endpoint in slot order. */
    [[nodiscard]] const_reverse_iterator rbegin() const& noexcept {
        return const_reverse_iterator(end());
    }

    /** End of the reverse sequence. */
    [[nodiscard]] const_reverse_iterator rend() const& noexcept {
        return const_reverse_iterator(begin());
    }

    /** Last retained commitment. */
    [[nodiscard]] const_reverse_iterator crbegin() const& noexcept { return rbegin(); }

    /** End of the reverse sequence. */
    [[nodiscard]] const_reverse_iterator crend() const& noexcept { return rend(); }

    /** A temporary binding cannot lend an iterator. */
    void begin() const&& = delete;
    /** A temporary binding cannot lend an iterator. */
    void end() const&& = delete;
    /** A temporary binding cannot lend an iterator. */
    void cbegin() const&& = delete;
    /** A temporary binding cannot lend an iterator. */
    void cend() const&& = delete;
    /** A temporary binding cannot lend an iterator. */
    void rbegin() const&& = delete;
    /** A temporary binding cannot lend an iterator. */
    void rend() const&& = delete;
    /** A temporary binding cannot lend an iterator. */
    void crbegin() const&& = delete;
    /** A temporary binding cannot lend an iterator. */
    void crend() const&& = delete;

    /** Borrow all endpoints until the next edit. */
    [[nodiscard]] auto nodes() const& noexcept { return std::ranges::subrange(begin(), end()); }

    /** A temporary binding cannot lend a view. */
    [[nodiscard]] auto nodes() const&& = delete;

    /** Borrow only the occupied terminal values until the next edit. */
    [[nodiscard]] auto leaves() const& noexcept {
        return std::ranges::subrange(const_iterator{{this, true}, 0},
                                     const_iterator{{this, true}, state_.watermark});
    }

    /** A temporary binding cannot lend a view. */
    [[nodiscard]] auto leaves() const&& = delete;

    /** Destroy all live values and interiors, retaining the same storage. */
    void clear() noexcept {
        for (std::size_t slot_id = 0; slot_id < state_.watermark; ++slot_id) {
            auto const node_slot = records::slot(store_, slot_id);
            node_slot.value.reset();
            node_slot.top.reset();
        }
        for (std::size_t cache_id = 0; cache_id < state_.cache_mark; ++cache_id) {
            cache(cache_id).value.reset();
        }
        state_ = {};
    }

    /** Read the top commitment, or the canonical empty at tree height. */
    [[nodiscard]] checked_value root() const {
        if (status_) {
            return status_;
        }
        return incoming(state_.root_id, depth);
    }

    /** Read a leaf without reconstructing any skipped sibling. */
    [[nodiscard]] checked_value at(key_type const& leaf_key) const {
        if (status_) {
            return status_;
        }
        auto node_id = state_.root_id;
        for (std::size_t node_depth = 0; node_depth < depth && node_id != absent; ++node_depth) {
            frame_type path_step;
            node_id = descend(node_id, leaf_key, node_depth, path_step);
        }
        if (node_id == absent) {
            return ops_.empty_at(std::size_t{0});
        }
        return read_slot<value_type>{}(node(node_id).value);
    }

    /** Emit exactly depth siblings leaf-first and return membership, discarding partial output on
     * error. */
    [[nodiscard]] boost::system::result<bool> prove(key_type const& leaf_key,
                                                    std::span<value_type> proof_out) const {
        if (status_) {
            return status_;
        }
        if (proof_out.size() < depth) {
            return error::insufficient_capacity;
        }
        if (proof_out.size() != depth) {
            return error::invalid_parameters;
        }
        auto node_id = state_.root_id;
        for (std::size_t node_depth = 0; node_depth < depth; ++node_depth) {
            frame_type path_step;
            node_id = descend(node_id, leaf_key, node_depth, path_step);
            auto other_value = sibling(path_step, node_depth + 1);
            if (!other_value.has_value()) {
                return other_value.error();
            }
            proof_out[depth - node_depth - 1] = std::move(*other_value);
        }
        return node_id != absent;
    }

    /** Publish one nonempty commitment after validating all path callbacks and capacities. */
    [[nodiscard]] checked_edit insert_or_assign(key_type const& leaf_key,
                                                value_type const& leaf_value, frames path_work) {
        return edit(leaf_key, std::addressof(leaf_value), path_work);
    }

    /** Extract a key and project a commitment without retaining a record reference. */
    template <class Record, class Projection>
        requires std::invocable<Extract const&, Record const&> &&
                 std::invocable<Projection&, Record const&> &&
                 std::convertible_to<std::invoke_result_t<Extract const&, Record const&>,
                                     key_type> &&
                 std::convertible_to<std::invoke_result_t<Projection&, Record const&>, value_type>
    [[nodiscard]] checked_edit insert_or_assign(Record const& input_record,
                                                Projection project_value, frames path_work) {
        return insert_or_assign(std::invoke(std::as_const(ops_.key_of), input_record),
                                std::invoke(project_value, input_record), path_work);
    }

    /** Erase a key and collapse unneeded endpoints, preserving state on failure. */
    [[nodiscard]] checked_edit erase(key_type const& leaf_key, frames path_work) {
        return edit(leaf_key, nullptr, path_work);
    }

    /** Publish all edits in order using a disjoint empty arena with identical capacities. */
    [[nodiscard]] checked_edit apply_batch(std::span<edit_type const> input_edits,
                                           Store& shadow_store, frames path_work)
        requires std::copy_constructible<Bits> && std::copy_constructible<Parent> &&
                 std::copy_constructible<Empty> && std::copy_constructible<Extract>
    {
        if (status_) {
            return status_;
        }
        if (capacity() != shadow_store.capacity() ||
            store_.checkpoint_capacity() != shadow_store.checkpoint_capacity()) {
            return error::invalid_parameters;
        }
        compact_impl candidate_tree{
            shadow_store, ops_.empty_at, ops_.combine, ops_.bit_at, ops_.key_of,
        };
        if (candidate_tree.status_) {
            return candidate_tree.status_;
        }
        candidate_tree.copy_state(*this);
        for (auto const& next_edit : input_edits) {
            auto const edit_result = candidate_tree.edit(
                next_edit.key, next_edit.value ? std::addressof(*next_edit.value) : nullptr,
                path_work);
            if (!edit_result) {
                return edit_result.error();
            }
        }
        copy_state(candidate_tree);
        return {};
    }
};
}  // namespace detail
}  // namespace webcpp::intrusive
#endif
