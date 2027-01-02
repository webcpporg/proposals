// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Directly indexed entries in a caller-owned table. */
#ifndef WEBCPP_INTRUSIVE_CACHE_HPP
#define WEBCPP_INTRUSIVE_CACHE_HPP
#include <webcpp/intrusive/config.hpp>

#include <algorithm>
#include <boost/assert.hpp>
#include <boost/system/result.hpp>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <utility>
#include <webcpp/intrusive/error.hpp>

namespace webcpp::intrusive {
/// Identify which computation produced a cached value.
///
/// Use a different stamp whenever the tree, rules, shape, extent, generation or external
/// context changes. The caller also maps each position to a slot. If two positions can occupy
/// the same slot, ensure their stamps distinguish them.
struct cache_stamp {
    std::uint64_t tree;        ///< Application identity.
    std::uint64_t version;     ///< Algorithm and version.
    std::uint64_t topology;    ///< Shape and numbering.
    std::uint64_t extent;      ///< Logical extent.
    std::uint64_t generation;  ///< Snapshot identity.
    std::uint64_t context;     ///< Additional data bound into the hash.
    /// Test whether two stamps describe the same computation.
    ///
    /// All six fields take part in equality. Neither the stored commitment nor the dirty flag
    /// is part of the stamp.
    ///
    /// @return True when all stamp fields match.
    constexpr bool operator==(cache_stamp const&) const = default;
};
/// Explain why a slot can or cannot satisfy a lookup.
///
/// An empty slot is absent. A different stamp takes precedence over the dirty flag. A matching
/// but invalidated entry is dirty. Only a valid entry can satisfy `find`.
enum class cache_state {
    absent,  ///< No commitment is stored.
    valid,   ///< The cached result can be reused.
    dirty,   ///< Recomputation is required.
    stale,   ///< Another domain owns the record.
};

/// Hold a value together with its identity and validity flag.
///
/// The optional distinguishes an unused slot from a stored zero value. Let `hash_cache` update
/// all three fields together. Keep this record in place while readers borrow its value.
///
/// @tparam T Type of the commitment.
template <class T>
struct cache_entry {
    std::optional<T> value;  ///< May contain a zero commitment.
    cache_stamp stamp{};     ///< Scope of the stored commitment.
    bool dirty = false;      ///< True after invalidation.
};

/// Reuse a commitment at a known slot without searching the tree.
///
/// Provide a table and a stable mapping from positions to slots. Lookup and single-slot edits
/// take constant time plus value operations. The cache never searches for a free slot or
/// chooses an entry to evict.
///
/// After a leaf edit, invalidate the slots on its path and refill them from the bottom up. To
/// diagnose a miss, call `state` with the same stamp used for the lookup.
///
/// @tparam T Type of the commitment.
template <class T>
class hash_cache {
    std::span<cache_entry<T>> table_;

public:
    /// Type stored by an occupied slot.
    using value_type = T;

    /// Borrow an existing table without clearing it.
    ///
    /// Construction takes constant time. Default-initialize entries for a cold cache. The
    /// caller owns the records and must keep them in place while the handle or its readers use
    /// them.
    ///
    /// @param user_table Borrowed table that must remain at a stable address.
    explicit constexpr hash_cache(std::span<cache_entry<T>> user_table) noexcept
        : table_(user_table) {}

    /// Count all slots in the backing table.
    ///
    /// The count is independent of occupancy. A slot number must be strictly less than this
    /// bound.
    ///
    /// @return The supplied span length.
    [[nodiscard]] constexpr std::size_t capacity() const noexcept { return table_.size(); }

    /// Count the slots that contain a value.
    ///
    /// The scan visits the whole table, including stale and dirty entries. Invalidating a
    /// value does not change this count. Erasing one does.
    ///
    /// @return The number of engaged optional values.
    [[nodiscard]] constexpr std::size_t size() const noexcept {
        return static_cast<std::size_t>(std::ranges::count_if(
            table_, [](auto const& node_slot) { return node_slot.value.has_value(); }));
    }

    /// Check whether every slot is free.
    ///
    /// This scans the table. An invalidated entry still occupies its slot.
    ///
    /// @return True when no slot holds a value.
    [[nodiscard]] constexpr bool empty() const noexcept { return size() == 0; }

    /// Classify a lookup before reading the value.
    ///
    /// An out-of-range index behaves like an empty slot. For an occupied slot, compare stamps
    /// first and check the dirty flag only on a match.
    ///
    /// @param slot_id Zero-based physical index.
    /// @param expected_key Required cache domain including its generation.
    /// @return The reason for a miss, or `valid` for a hit.
    [[nodiscard]] constexpr cache_state state(std::size_t slot_id,
                                              cache_stamp expected_key) const noexcept {
        if (slot_id >= capacity() || !table_[slot_id].value.has_value()) {
            return cache_state::absent;
        }
        auto const& cache_slot = table_[slot_id];
        if (cache_slot.stamp != expected_key) {
            return cache_state::stale;
        }
        return cache_slot.dirty ? cache_state::dirty : cache_state::valid;
    }

    /// Borrow a value only if its stamp matches and it is clean.
    ///
    /// Use `state` to distinguish the reasons for a miss. Stop using the pointer after
    /// invalidation, replacement, erasure or clearing the table.
    ///
    /// @param slot_id Zero-based physical index.
    /// @param expected_key Required cache domain including its generation.
    /// @return A pointer into the caller's table, or null on a miss.
    [[nodiscard]] constexpr T const* find(std::size_t slot_id,
                                          cache_stamp expected_key) const noexcept {
        if (state(slot_id, expected_key) != cache_state::valid) {
            return nullptr;
        }
        auto const& live_value = table_[slot_id].value;
        BOOST_ASSERT(live_value.has_value());
        return std::addressof(*live_value);
    }

    /// Populate a free slot without replacing an existing value.
    ///
    /// An occupied slot produces `conflict` even when dirty or stale. An out-of-range slot
    /// produces `insufficient_capacity`. Neither error changes the table.
    ///
    /// @param slot_id Zero-based physical index.
    /// @param domain_key Identity and version to associate with the record.
    /// @param new_value The new value.
    /// @return Success, or a conflict or capacity error.
    [[nodiscard]] boost::system::result<void> insert(std::size_t slot_id, cache_stamp domain_key,
                                                     T new_value) {
        if (slot_id < capacity() && table_[slot_id].value.has_value()) {
            return error::conflict;
        }
        return insert_or_assign(slot_id, domain_key, std::move(new_value));
    }

    /// Publish a clean value and its stamp at a selected slot.
    ///
    /// An existing value is destroyed and earlier pointers into the slot expire. The index is
    /// checked before any write. Other slots stay unchanged.
    ///
    /// @param slot_id Zero-based physical index.
    /// @param domain_key Identity and version to associate with the record.
    /// @param new_value The new value.
    /// @return Success, or an error for insufficient capacity.
    [[nodiscard]] boost::system::result<void> insert_or_assign(std::size_t slot_id,
                                                               cache_stamp domain_key,
                                                               T new_value) {
        if (slot_id >= capacity()) {
            return error::insufficient_capacity;
        }
        auto& cache_slot = table_[slot_id];
        cache_slot.value.emplace(std::move(new_value));
        cache_slot.stamp = domain_key;
        cache_slot.dirty = false;
        return {};
    }

    /// Prevent further hits without destroying the value.
    ///
    /// Repeated invalidation of the same occupied slot succeeds. Use `insert_or_assign` to
    /// make a refreshed value available.
    ///
    /// @param slot_id Zero-based physical index.
    /// @return True for an occupied slot, false for an empty or out-of-range slot.
    bool invalidate(std::size_t slot_id) noexcept {
        if (slot_id >= capacity() || !table_[slot_id].value.has_value()) {
            return false;
        }
        table_[slot_id].dirty = true;
        return true;
    }

    /// Destroy a value and make the slot available for insertion.
    ///
    /// The operation also clears the dirty flag. Earlier pointers into this slot expire. Other
    /// entries stay valid.
    ///
    /// @param slot_id Zero-based physical index.
    /// @return True if a value was removed, false for an empty or out-of-range slot.
    bool erase(std::size_t slot_id) noexcept {
        if (slot_id >= capacity() || !table_[slot_id].value.has_value()) {
            return false;
        }
        table_[slot_id].value.reset();
        table_[slot_id].dirty = false;
        return true;
    }

    /// Release all cached values and keep the table bound.
    ///
    /// This visits every slot and invalidates all borrowed pointers. Capacity stays unchanged
    /// and the next lookup of any slot reports `absent`.
    void clear() noexcept {
        for (auto& cache_slot : table_) {
            cache_slot.value.reset();
            cache_slot.dirty = false;
        }
    }
};
}  // namespace webcpp::intrusive
#endif
