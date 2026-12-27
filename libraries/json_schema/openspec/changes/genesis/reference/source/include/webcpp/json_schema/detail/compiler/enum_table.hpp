// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_JSON_SCHEMA_DETAIL_COMPILER_ENUM_TABLE_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_COMPILER_ENUM_TABLE_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/json/equal.hpp>
#include <webcpp/json_schema/detail/json/hash.hpp>
#include <webcpp/json_schema/detail/json/reads.hpp>
#include <webcpp/json_schema/detail/numbers/decompose.hpp>
#include <webcpp/json_schema/ir/ids.hpp>

#include <boost/json/value.hpp>

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <memory_resource>
#include <span>

namespace webcpp::json_schema::detail {

/** The fewest values an `enum` is hashed for: below them, comparing with each is as fast. */
inline constexpr std::uint32_t hashed_enum_size = 9;

/**
 The table of the values of a large `enum`, words among a plan's operands: @ref enum_header of
 them, then its slots, two words each, the low word of a value's hash and the value's id, or
 `ir::no_value` where there is none.

 The words before the slots are the index in the operands of the first value, in the schema's
 order, the most a value of it weighs (@ref value_hash) as its low and high words, and the count of
 slots, a power of two, at least twice the values': a value is in the first free slot from its
 hash's on, so a search ends at the first empty one. A value the `enum` repeats has one slot.
*/
inline constexpr std::uint32_t enum_header = 4;

/**
 How many slots a table's values may pass over, for each of them, before each finds its own: several
 times what the values of any schema do. Values chosen so that their hashes are close would make
 each search as long as the `enum`, which is then compared with one by one instead.
*/
inline constexpr std::uint64_t passed_slots_per_value = 16;

/** The words of the table of an `enum` of `count` values. */
constexpr std::uint64_t enum_table_size(std::uint32_t count) noexcept {
    return enum_header + (2 * std::bit_ceil(2 * std::uint64_t{count}));
}

/**
 Fills the table of the values `values`, whose first is at `first` in the operands.

 @param table The words of the table, @ref enum_table_size of them.
 @param first The index of the first value in the operands.
 @param values The values' ids.
 @param value_of What gives the value an id names.
 @param scratch The resource of the scratch.
 @return Whether the table is whole; not when its values' hashes are too close
 (@ref passed_slots_per_value), and nothing may read it.
*/
template <class ValueOf>
[[nodiscard]] bool fill_enum_table(std::span<std::uint32_t> table, std::uint32_t first,
                                   std::span<const std::uint32_t> values, ValueOf value_of,
                                   std::pmr::memory_resource& scratch) {
    const std::span<std::uint32_t> slots = table.subspan(enum_header);
    const std::size_t last = (slots.size() / 2) - 1;
    for (std::size_t i = 0; i <= last; ++i) {
        slots[2 * i] = 0;
        slots[(2 * i) + 1] = static_cast<std::uint32_t>(ir::no_value);
    }
    std::uint64_t most = 0;
    std::uint64_t left = passed_slots_per_value * values.size();
    for (const std::uint32_t id : values) {
        const auto h = hash(value_of(id), scratch);
        if (!h) {
            continue;  // never: nothing weighs more than the default limit
        }
        most = std::max<std::uint64_t>(most, h->weight);
        const auto low = static_cast<std::uint32_t>(h->bits);
        const auto same = [&](std::uint32_t other) {
            return equal(value_of(id), value_of(other), scratch);
        };
        std::size_t i = low & last;
        while (slots[(2 * i) + 1] != static_cast<std::uint32_t>(ir::no_value) &&
               (slots[2 * i] != low || !same(slots[(2 * i) + 1]))) {
            if (left-- == 0) {
                return false;
            }
            i = (i + 1) & last;
        }
        slots[2 * i] = low;  // of a repeated value, the slot it has
        slots[(2 * i) + 1] = id;
    }
    table[0] = first;
    table[1] = static_cast<std::uint32_t>(most & 0xFFFF'FFFFU);
    table[2] = static_cast<std::uint32_t>(most >> 32U);
    table[3] = static_cast<std::uint32_t>(last + 1);
    return true;
}

/**
 Whether `v` is one of the values of the table that begins `operands`.

 @param operands The plan's operands from the table's first word on.
 @param v The value.
 @param same What says whether `v` is the value an id names.
 @param scratch The resource of the scratch.
 @param reads What is told of what the hash of `v` reads (reads.hpp).
 @return Whether it is.
*/
template <class Same, class Reads>
bool in_enum_table(std::span<const std::uint32_t> operands, const boost::json::value& v, Same same,
                   std::pmr::memory_resource& scratch, Reads reads) {
    const std::uint64_t most = operands[1] | (std::uint64_t{operands[2]} << 32U);
    const auto h = hash(
        v, scratch, static_cast<std::size_t>(most),
        [](const boost::json::value& n) { return decompose_value(n); }, reads);
    if (!h) {
        return false;  // heavier than every value of the enum
    }
    const std::size_t last = std::size_t{operands[3]} - 1;
    const auto low = static_cast<std::uint32_t>(h->bits);
    const std::span<const std::uint32_t> slots = operands.subspan(enum_header);
    for (std::size_t i = low & last;; i = (i + 1) & last) {
        const std::uint32_t id = slots[(2 * i) + 1];
        if (id == static_cast<std::uint32_t>(ir::no_value)) {
            return false;
        }
        if (slots[2 * i] == low && same(id)) {
            return true;
        }
    }
}

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_COMPILER_ENUM_TABLE_HPP
