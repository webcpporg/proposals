// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The rows of a dialect's keyword table: each keyword's name, the kind it loads as, how its value is
 read, and the vocabulary it belongs to; and the rules of a dialect that no row can say.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_DIALECTS_KEYWORD_TABLE_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_DIALECTS_KEYWORD_TABLE_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/ir/keyword.hpp>
#include <webcpp/json_schema/ir/node.hpp>

#include <cstdint>
#include <span>
#include <string_view>

namespace webcpp::json_schema::detail {

/**
 How a keyword's value is read into its payload: the shape it accepts, and what it builds.

 @note The values are appended, never reordered: a dialect's table names them.
*/
enum class reader : std::uint8_t {
    /** One subschema: any value, refused by the walk where it is no schema. */
    schema,
    /** An array of subschemas. */
    schema_list,
    /** A non-empty array of subschemas. */
    nonempty_schema_list,
    /** An object of subschemas, in source order. */
    schema_map,
    /** An object of subschemas whose names are patterns. */
    pattern_map,
    /** A type name, or a non-empty array of distinct ones. */
    types,
    /** Any value, `uniqueItems` a boolean: a view of it. */
    constant,
    /** An array: a view of each element. */
    constants,
    /** A number. */
    bound,
    /** A number above zero. */
    positive_bound,
    /** A non-negative integer, `2.0` included. */
    count,
    /** A string. */
    text,
    /** A string, a regular expression compiled by the compiler. */
    pattern,
    /** An array of distinct strings. */
    names,
    /** An object of arrays of distinct strings. */
    dependent_required,
    /** A string, the format's name. */
    format,
    /** One subschema, whose matches annotate. */
    contains,
    /** A string, the URI of a reference. */
    ref,
    /** A string, the URI of a dynamic reference. */
    dynamic_ref,
    /** A value of the shape its annotation's meta-schema gives: a view of it. */
    annotation,
    /**
     An object of both: an array of distinct strings is an entry of `dependentRequired`, any other
     value a subschema, an entry of `dependentSchemas`.
    */
    dependencies,
    /** `items` before 2020-12: an array of subschemas is `prefix_items`, any other value one. */
    items_or_prefix_items,
    /** One subschema, `items`, beside an array `items`; else nothing reads it. */
    additional_items,
    /** A string, the URI of a `$recursiveRef`. */
    recursive_ref,
    /** One subschema, or a boolean, where the dialect has no other boolean schema. */
    schema_or_boolean,
    /** One type name, none of null, which `"nullable": true` beside it adds. */
    single_type,
    /** A number, exclusive with `true` in the keyword's flag, `exclusiveMaximum` or its pair. */
    flagged_bound,
    /** A boolean that the keyword it is about reads: a view of it. */
    flag,
    /** A non-negative integer written as one: `2.0` is none. */
    literal_count,
};

/** One row of a dialect's keyword table. */
struct keyword_rule {
    /** The keyword's name, as a schema spells it. */
    std::string_view name{};

    /** The kind it loads as. */
    ir::keyword_kind kind = ir::keyword_kind::unknown;

    /** How its value is read. */
    reader read = reader::constant;

    /** The vocabularies that have it, an OR of `ir::vocabulary_bit` values: `format` is in two. */
    std::uint16_t vocabulary = 0;

    /** Whether it is an older draft's, read only with `compile_options::compatibility_keywords`. */
    bool compatibility = false;
};

/**
 What a dialect reads that its keyword table does not say: how a schema names itself, and the
 readings that differ from a dialect to another.
*/
struct dialect_rules {
    /** The keyword that gives a schema its URI: `$id`. */
    std::string_view id{};

    /** Whether the fragment of that URI, a plain name, is an anchor: up to draft 7. */
    bool fragment_id_is_anchor = false;

    /** Whether it has `$anchor`. */
    bool has_anchor = false;

    /** Whether it has `$dynamicAnchor`. */
    bool has_dynamic_anchor = false;

    /** Whether it has `$recursiveAnchor`. */
    bool has_recursive_anchor = false;

    /** Whether it has `$vocabulary`. */
    bool has_vocabulary = false;

    /** Whether an anchor's name may begin with `_`. */
    bool underscore_begins_anchor = false;

    /** Whether an anchor's name may have a `:`. */
    bool colon_in_anchor = false;

    /** Whether a `$ref` hides every keyword beside it, the id too: up to draft 7. */
    bool ref_hides_siblings = false;

    /** Whether the items `contains` matches are evaluated ones, for `unevaluatedItems`. */
    bool contains_annotates_items = false;

    /** Whether `true` and `false` are schemas: from draft 6. */
    bool boolean_schemas = false;

    /** Whether `integer` is a number without a fraction, `1.0` too, not one written as one. */
    bool integer_by_value = false;

    /** Whether a list of names, as `required`, may be empty: from draft 6. */
    bool empty_name_lists = false;
};

/** A vocabulary of a dialect, as a meta-schema's `$vocabulary` names it. */
struct vocabulary_rule {
    /** Its URI. */
    std::string_view uri{};

    /** What it reads, an OR of `ir::vocabulary_bit` values. */
    std::uint16_t bits = 0;

    /** What it reads too when its value is `true`: 2019-09's `format` then asserts. */
    std::uint16_t required_bits = 0;
};

/**
 The row of `name` in `table`, or nullptr when the table has none.

 Tip: a table holds a few dozen rows, and a comparison of two names stops at their lengths first,
 so a scan costs less than an index would to build.
*/
constexpr const keyword_rule* rule_named(std::span<const keyword_rule> table,
                                         std::string_view name) noexcept {
    for (const keyword_rule& rule : table) {
        if (rule.name == name) {
            return &rule;
        }
    }
    return nullptr;
}

/**
 The vocabularies of a schema whose meta-schema is the dialect's own: those of the keywords of its
 `table`, an OR of `ir::vocabulary_bit` values, without `format_assertion`, which only a custom
 meta-schema asks for.
*/
constexpr std::uint16_t vocabularies_of(std::span<const keyword_rule> table) noexcept {
    std::uint16_t bits = 0;
    for (const keyword_rule& rule : table) {
        bits = static_cast<std::uint16_t>(bits | rule.vocabulary);
    }
    return static_cast<std::uint16_t>(static_cast<unsigned>(bits) &
                                      ~static_cast<unsigned>(ir::vocabulary_bit::format_assertion));
}

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_DIALECTS_KEYWORD_TABLE_HPP
