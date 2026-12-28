// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The work of a run of the machine: what counts as a step, and the budget it ends at.

 A step is an instruction run or a frame popped. What an instruction does by itself counts more:
 a comparison one for each value, a text one for each @ref text_unit, a search what its backend
 says, and a record what writing its locations costs. So the budget bounds the time of a run, and
 with it the memory of its records, whatever the schema and the instance are.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_VM_WORK_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_VM_WORK_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/memory/inline_stack.hpp>

#include <boost/json/array.hpp>
#include <boost/json/object.hpp>
#include <boost/json/value.hpp>

#include <cstddef>
#include <cstdint>
#include <memory_resource>

namespace webcpp::json_schema::detail {

/** The steps of a run whose options name no budget, before those its instance adds. */
inline constexpr std::uint64_t default_work = 10'000'000;

/** The steps each value of the instance adds to @ref default_work. */
inline constexpr std::uint64_t work_per_value = 64;

/** The bytes of a text that count as one step, or as one value of an instance. */
inline constexpr std::size_t text_unit = 64;

/**
 The steps of a record: a node, an error, an annotation or a keyword that passed, but its locations.
 What it takes in memory sets it, more than its time does.
*/
inline constexpr std::uint64_t record_work = 32;

/** The bytes of a record's locations that count as one step: each is written, and kept. */
inline constexpr std::size_t record_text_unit = 16;

/** The bytes a format's check, or a content's decoding and parsing, reads in one step. */
inline constexpr std::size_t checked_text_unit = 8;

/** The items of an array that are kept, to be compared or hashed after, in one step. */
inline constexpr std::size_t items_a_step = 8;

/** The steps of an item of `uniqueItems` beside its hash: its part of a sort. */
inline constexpr std::uint64_t unique_item_work = 3;

/** The largest budget of a run; one that the options name past it counts as it. */
inline constexpr std::uint64_t most_work_budget = std::uint64_t{1} << 63U;

/**
 The most steps that a function of the program's counts at once, whatever it says: so few that a
 count within @ref most_work_budget cannot pass its type's limit with them and start again.
*/
inline constexpr std::uint64_t most_said_work = std::uint64_t{1} << 62U;

/** The steps that reading a text of `bytes` counts, none for a short one. */
constexpr std::uint64_t text_work(std::size_t bytes) noexcept {
    return bytes / text_unit;
}

/** A container being weighed, and its next child. */
struct weighed_container {
    /** The container. */
    const boost::json::value* value;

    /** The index of the next item or member. */
    std::size_t next = 0;
};

/**
 How many values `v` holds, itself among them, each @ref text_unit bytes of a string or a name one
 more.

 @param v The value.
 @param scratch The resource of the walk's stack, one entry a level, past its first 32.
 @throws std::bad_alloc When the resource throws it; without exceptions, the program ends.
*/
inline std::uint64_t weight_of(const boost::json::value& v, std::pmr::memory_resource& scratch) {
    inline_stack<weighed_container, 32> open{
        std::pmr::polymorphic_allocator<weighed_container>(&scratch)};
    std::uint64_t weight = 0;
    const auto weigh = [&](const boost::json::value& one) {
        ++weight;
        if (const auto* const text = one.if_string()) {
            weight += text_work(text->size());
        } else if (one.is_structured()) {
            open.push_back({.value = &one});
        }
    };
    weigh(v);
    while (!open.empty()) {
        weighed_container& top = open.back();
        const std::size_t i = top.next++;
        if (const auto* const items = top.value->if_array()) {
            if (i < items->size()) {
                weigh((*items)[i]);
            } else {
                open.pop_back();
            }
            continue;
        }
        const boost::json::object& members = top.value->get_object();
        if (i < members.size()) {
            const auto& member = *(members.begin() + static_cast<std::ptrdiff_t>(i));
            weight += text_work(member.key().size());
            weigh(member.value());
        } else {
            open.pop_back();
        }
    }
    return weight;
}

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_VM_WORK_HPP
