// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_CSV_DETAIL_HEADER_NAMES_HPP
#define WEBCPP_CSV_DETAIL_HEADER_NAMES_HPP

#include <webcpp/csv/config.hpp>

#include <webcpp/csv/error.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory_resource>
#include <new>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace webcpp::csv::detail {

/** Owned, unescaped header names, filled piece by piece and checked for duplicates.

    Readers keep the names for the whole table, so they are bounded by
    `limits::max_header_bytes` and `limits::max_fields`. Both vectors grow
    geometrically, so a header of n names costs O(log n) allocations and at
    most a small multiple of its final size, even from a resource that never
    frees. The structure holds no pointer to itself and stays valid when
    moved.
*/
class header_names {
    // Where a complete name ends in bytes_, and the offset of its raw field.
    struct entry {
        std::size_t end;
        std::uint64_t offset;
    };

    std::pmr::vector<char> bytes_;
    std::pmr::vector<entry> names_;

    template <class F>
    static errc guarded(F&& f) noexcept {
#ifndef WEBCPP_CSV_NO_EXCEPTIONS
        try {
#endif
            f();
            return errc::success;
#ifndef WEBCPP_CSV_NO_EXCEPTIONS
        } catch (std::bad_alloc const&) {
            return errc::allocation_failure;
        } catch (std::length_error const&) {
            return errc::allocation_failure;
        }
#endif
    }

public:
    /** Bind the resource of every allocation.
        @param resource Resource that outlives the names.
    */
    explicit header_names(std::pmr::memory_resource* resource) noexcept
        : bytes_(resource), names_(resource) {}

    /** Forget every name, keeping capacity. */
    void clear() noexcept {
        bytes_.clear();
        names_.clear();
    }

    /** Bytes that still fit under a limit.
        @param limit Maximum bytes of all names together.
        @return The remaining room.
    */
    [[nodiscard]] std::uint64_t room(std::uint64_t limit) const noexcept {
        return bytes_.size() >= limit ? 0 : limit - bytes_.size();
    }

    /** Append a piece of the current name.
        @param piece Unescaped bytes.
        @param limit Maximum bytes of all names together.
        @return header_limit_exceeded, allocation_failure or success.
    */
    errc append(std::string_view piece, std::uint64_t limit) noexcept {
        if (piece.size() > limit || bytes_.size() > limit - piece.size()) {
            return errc::header_limit_exceeded;
        }
        return guarded([&] { bytes_.insert(bytes_.end(), piece.begin(), piece.end()); });
    }

    /** Close the current name.
        @param offset Absolute offset of its raw field.
        @return allocation_failure or success.
    */
    errc finish(std::uint64_t offset) noexcept {
        return guarded([&] { names_.push_back({.end = bytes_.size(), .offset = offset}); });
    }

    /** Number of complete names.
        @return The count.
    */
    [[nodiscard]] std::size_t size() const noexcept { return names_.size(); }

    /** A complete name.
        @param i Index below size().
        @return Its bytes, valid until the next change.
    */
    [[nodiscard]] std::string_view operator[](std::size_t i) const noexcept {
        auto const begin = i == 0 ? 0 : names_[i - 1].end;
        return {bytes_.data() + begin, names_[i].end - begin};
    }

    /** Absolute offset of the raw field of a name.
        @param i Index below size().
        @return The offset.
    */
    [[nodiscard]] std::uint64_t offset(std::size_t i) const noexcept { return names_[i].offset; }

    /** Find the first name, in input order, equal to an earlier one.

        Sorts indices once: O(n log n) comparisons for n names.
        @param ec Set to allocation_failure when the index cannot be allocated.
        @return Its index, or nothing when every name is unique.
    */
    [[nodiscard]] std::optional<std::size_t> duplicate(errc& ec) const noexcept {
        std::optional<std::size_t> found;
        ec = guarded([&] {
            std::pmr::vector<std::size_t> order(size(), bytes_.get_allocator());
            for (std::size_t i = 0; i < order.size(); ++i) {
                order[i] = i;
            }
            std::ranges::sort(order, [this](std::size_t a, std::size_t b) {
                auto const x = (*this)[a];
                auto const y = (*this)[b];
                return x != y ? x < y : a < b;
            });
            for (std::size_t i = 1; i < order.size(); ++i) {
                if ((*this)[order[i - 1]] == (*this)[order[i]] && order[i - 1] < order[i] &&
                    (!found || order[i] < *found)) {
                    found = order[i];
                }
            }
        });
        return found;
    }
};

}  // namespace webcpp::csv::detail

#endif  // WEBCPP_CSV_DETAIL_HEADER_NAMES_HPP
