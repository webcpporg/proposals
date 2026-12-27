// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 A compiled plan: a flat list of instructions in blocks, one block per compiled node, and the
 tables its instructions name by index.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_COMPILER_PLAN_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_COMPILER_PLAN_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/compiler/opcode.hpp>
#include <webcpp/json_schema/formats/format_set.hpp>
#include <webcpp/json_schema/ir/ids.hpp>
#include <webcpp/json_schema/regex/regex_policy.hpp>
#include <webcpp/json_schema/traits.hpp>
#include <webcpp/json_schema/vocabulary/vocabulary.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace webcpp::json_schema::detail {

/** No block: an absent `then`, `else`, `additionalProperties` or `items`. */
inline constexpr std::uint32_t no_block = 0xFFFF'FFFFU;

/** No location: an instruction that belongs to no keyword, `ret` and `fail`. */
inline constexpr std::uint32_t no_location = 0xFFFF'FFFFU;

/** The bit of an instruction's `flags` that @ref opcode documents for it. */
inline constexpr std::uint8_t flag_bit = 1;

/** The second bit of an instruction's `flags`, for an opcode that documents two. */
inline constexpr std::uint8_t second_flag_bit = 2;

/** The third bit of an instruction's `flags`, for an opcode that documents three. */
inline constexpr std::uint8_t third_flag_bit = 4;

/** What `assert_content` checks, in the order it does: a step that fails leaves the next undone. */
enum content_step : std::uint8_t {
    /** None: the content holds. */
    content_holds = 0,
    /** `contentEncoding`: the string is base64. */
    content_decodes = 1,
    /** `contentMediaType`: what it holds is JSON. */
    content_parses = 2,
    /** `contentSchema`: that document is valid. */
    content_conforms = 3,
};

/** One instruction: its opcode, its operands as @ref opcode says, and its keyword's location. */
struct instruction {
    /** What it does. */
    opcode op = opcode::ret;

    /** The bits its opcode reads. */
    std::uint8_t flags = 0;

    /** A short operand: a type's bits. */
    std::uint16_t small = 0;

    /** The first operand: an index into one of the plan's tables, or a value. */
    std::uint32_t a = 0;

    /** The second operand. */
    std::uint32_t b = 0;

    /** The index of its keyword's location in the plan's `locations`, or @ref no_location. */
    std::uint32_t location = no_location;

    /** Whether two instructions are the same, member by member. */
    friend bool operator==(const instruction&, const instruction&) noexcept = default;
};

/** The code of one compiled node: `count` instructions from `first`, the last one `ret`. */
struct block {
    /** The index of its first instruction. */
    std::uint32_t first = 0;

    /** How many instructions it holds. */
    std::uint32_t count = 0;

    /** The node it was compiled from. */
    ir::node_id node{};

    /** `flag_bit` when the dynamic scope keeps its node's resource; else 0. */
    std::uint32_t flags = 0;
};

/** Which of a plan's two lists of blocks. */
enum class plan_list : std::uint8_t {
    /** The one `validate` runs: no optimization in it changes anything a run records. */
    record,
    /** The one `is_valid` runs, with every optimization. */
    flag,
};

/** What a `dynamic_jump` finds in a resource: the block of the dynamic anchor of a name there. */
struct dynamic_target {
    /** The anchor's name. */
    ir::string_id name{};

    /** The resource. */
    ir::resource_id resource{};

    /** The block of the anchor's node. */
    std::uint32_t block = no_block;

    /** The order of the plan's `dynamic_targets`: by name, then by resource. */
    friend bool operator<(const dynamic_target& a, const dynamic_target& b) noexcept {
        return a.name != b.name ? a.name < b.name : a.resource < b.resource;
    }
};

/**
 Where an instruction's keyword is, as indices only: rendered when an error is built, from the
 node's resource and pointer and the keyword's name.
*/
struct keyword_location {
    /** The keyword. */
    ir::keyword_id keyword{};

    /** The node it belongs to. */
    ir::node_id node{};
};

/** The check of an asserting `format`: its entry's of the format set, without its name. */
struct format_check {
    /** Whether a string is of the format. */
    decltype(format_entry::check) check;

    /** When set, called in place of `check`, with the validation's resource. */
    decltype(format_entry::check_in) check_in{};

    /** When set, the steps the check of a string takes. */
    decltype(format_entry::work) work{};
};

/** The functions of a user keyword that a validation calls. */
template <traits Traits>
struct user_check {
    /** Decides an instance. */
    decltype(basic_user_keyword<Traits>::validate) validate;

    /** When set, the steps `validate` takes for a call. */
    decltype(basic_user_keyword<Traits>::work) work{};
};

/**
 A pattern that compiled although it is dangerous, for a reason the compile options accepted:
 `explain` lists it with its reasons.
*/
struct accepted_regex {
    /** Its index in the plan's patterns. */
    std::uint32_t regex = 0;

    /** Its text. */
    ir::string_id text{};

    /** The reasons it is dangerous, every one of them accepted. */
    regex_danger reasons = regex_danger::none;

    /** For `regex_danger::unverified`, the features the backend's table does not verify. */
    regex_features unverified;
};

/**
 A compiled plan: the instructions, grouped in blocks, and the tables they name.

 It holds indices only, and of the user's the formats' and the vocabularies' functions, which
 outlive it, so it can be copied, or moved to another allocator, whole. Every table allocates
 through the traits' allocator: `std::pmr::vector` with the default traits.

 @tparam Traits The traits of the document it was compiled from.
*/
template <traits Traits>
struct plan {
    /** The allocator of every table. */
    using allocator_type = Traits::allocator_type;

    /** A table of the plan, in its allocator. */
    template <class T>
    using table =
        std::vector<T, typename std::allocator_traits<allocator_type>::template rebind_alloc<T>>;

    /** A pattern, compiled by the traits' regex policy in the plan's allocator. */
    using regex_type = Traits::regex_policy::template compiled<allocator_type>;

    /** The instructions, block after block. */
    table<instruction> code;

    /** The blocks, numbered in the order a breadth-first walk from the root reaches them. */
    table<block> blocks;

    /**
     The same blocks as `is_valid` runs them, under the same numbers, so that an instruction names a
     block whichever list it is run from. One that no optimization of `is_valid`'s alone changed has
     the instructions of its namesake in `blocks`, and one that nothing in this list names has none.
    */
    table<block> flag_blocks;

    /** The keywords' locations, one per keyword compiled. */
    table<keyword_location> locations;

    /** The lists the instructions name: blocks, value ids, string ids, pairs and counts. */
    table<std::uint32_t> operands;

    /**
     The dynamic anchors of every name a `dynamic_jump` looks up, in order; empty when there is
     none, and then no block has the flag that makes a run keep its dynamic scope.
    */
    table<dynamic_target> dynamic_targets;

    /** The patterns, one per distinct text. */
    table<regex_type> regexes;

    /** The checks of the formats that assert, one per `format` keyword compiled to one. */
    table<format_check> formats;

    /** The functions of the user keywords, one per keyword compiled to a call. */
    table<user_check<Traits>> user_checks;

    /** The patterns that compiled though dangerous, their reasons accepted; in compile order. */
    table<accepted_regex> accepted_regexes;

    /**
     The nesting `regex_limits.max_nesting` asked for when it was clamped to lexical's ceiling; 0
     when it did not.
    */
    std::size_t clamped_nesting = 0;

    /** The root's block: 0. */
    std::uint32_t root_block = 0;

    /** The blocks of the list `which`. */
    [[nodiscard]] std::span<const block> list(plan_list which) const noexcept {
        return which == plan_list::record ? blocks : flag_blocks;
    }
};

/** Whether `added` more entries fit in `t`, a table of a plan. */
template <class Table>
[[nodiscard]] bool fits(const Table& t, std::uint64_t added) noexcept {
    const std::uint64_t most = std::min<std::uint64_t>(0xFFFF'FFFFU, t.max_size());
    return added <= most && t.size() <= most - added;
}

/** Whether every instance passes the block `index` of `is_valid`'s list: nothing in it checks. */
template <traits Traits>
[[nodiscard]] bool passes_all(const plan<Traits>& of, std::uint32_t index) noexcept {
    return of.code[of.flag_blocks[index].first].op == opcode::ret;
}

/** Whether no instance passes the block `index` of `is_valid`'s list: the schema `false`. */
template <traits Traits>
[[nodiscard]] bool fails_all(const plan<Traits>& of, std::uint32_t index) noexcept {
    return of.code[of.flag_blocks[index].first].op == opcode::fail;
}

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_COMPILER_PLAN_HPP
