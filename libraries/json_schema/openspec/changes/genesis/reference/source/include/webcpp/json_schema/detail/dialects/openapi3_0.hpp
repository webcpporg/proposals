// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The machinery of OpenAPI 3.0's Schema Object: the table of the keywords it reads.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_DIALECTS_OPENAPI3_0_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_DIALECTS_OPENAPI3_0_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/dialects/keyword_table.hpp>
#include <webcpp/json_schema/dialects/dialect.hpp>
#include <webcpp/json_schema/ir/keyword.hpp>
#include <webcpp/json_schema/ir/node.hpp>

#include <array>
#include <span>

namespace webcpp::json_schema::detail {

/**
 The machinery of OpenAPI 3.0's Schema Object, as OpenAPI 3.0.3 lists it, and of the Reference
 Object that may stand for one.

 Tip: it has no resource keyword: a schema of it has no URI of its own, and no `$schema` names it.
*/
template <>
struct dialect_machinery<openapi3_0> {
    /** What its keywords do not say. */
    static constexpr dialect_rules rules{
        .ref_hides_siblings = true,
        .integer_by_value = true,
    };

    /**
     The keywords of the Schema Object, in the order of its specification, then `$ref`.

     @return The table, which lives as long as the program.
    */
    static std::span<const keyword_rule> keywords() noexcept {
        using k = ir::keyword_kind;
        using r = reader;
        namespace v = ir::vocabulary_bit;
        // clang-format off
        static constexpr std::array<keyword_rule, 36> table{
            keyword_rule{.name = "title", .kind = k::title, .read = r::annotation, .vocabulary = v::meta_data},
            keyword_rule{.name = "multipleOf", .kind = k::multiple_of, .read = r::positive_bound, .vocabulary = v::validation},
            keyword_rule{.name = "maximum", .kind = k::maximum, .read = r::flagged_bound, .vocabulary = v::validation},
            keyword_rule{.name = "exclusiveMaximum", .kind = k::ignored, .read = r::flag, .vocabulary = v::validation},
            keyword_rule{.name = "minimum", .kind = k::minimum, .read = r::flagged_bound, .vocabulary = v::validation},
            keyword_rule{.name = "exclusiveMinimum", .kind = k::ignored, .read = r::flag, .vocabulary = v::validation},
            keyword_rule{.name = "maxLength", .kind = k::max_length, .read = r::literal_count, .vocabulary = v::validation},
            keyword_rule{.name = "minLength", .kind = k::min_length, .read = r::literal_count, .vocabulary = v::validation},
            keyword_rule{.name = "pattern", .kind = k::pattern, .read = r::pattern, .vocabulary = v::validation},
            keyword_rule{.name = "maxItems", .kind = k::max_items, .read = r::literal_count, .vocabulary = v::validation},
            keyword_rule{.name = "minItems", .kind = k::min_items, .read = r::literal_count, .vocabulary = v::validation},
            keyword_rule{.name = "uniqueItems", .kind = k::unique_items, .read = r::constant, .vocabulary = v::validation},
            keyword_rule{.name = "maxProperties", .kind = k::max_properties, .read = r::literal_count, .vocabulary = v::validation},
            keyword_rule{.name = "minProperties", .kind = k::min_properties, .read = r::literal_count, .vocabulary = v::validation},
            keyword_rule{.name = "required", .kind = k::required, .read = r::names, .vocabulary = v::validation},
            keyword_rule{.name = "enum", .kind = k::enum_, .read = r::constants, .vocabulary = v::validation},
            keyword_rule{.name = "type", .kind = k::type, .read = r::single_type, .vocabulary = v::validation},
            keyword_rule{.name = "allOf", .kind = k::all_of, .read = r::nonempty_schema_list, .vocabulary = v::applicator},
            keyword_rule{.name = "oneOf", .kind = k::one_of, .read = r::nonempty_schema_list, .vocabulary = v::applicator},
            keyword_rule{.name = "anyOf", .kind = k::any_of, .read = r::nonempty_schema_list, .vocabulary = v::applicator},
            keyword_rule{.name = "not", .kind = k::not_, .read = r::schema, .vocabulary = v::applicator},
            keyword_rule{.name = "items", .kind = k::items, .read = r::schema, .vocabulary = v::applicator},
            keyword_rule{.name = "properties", .kind = k::properties, .read = r::schema_map, .vocabulary = v::applicator},
            keyword_rule{.name = "additionalProperties", .kind = k::additional_properties, .read = r::schema_or_boolean, .vocabulary = v::applicator},
            keyword_rule{.name = "description", .kind = k::description, .read = r::annotation, .vocabulary = v::meta_data},
            keyword_rule{.name = "format", .kind = k::format, .read = r::format, .vocabulary = v::format_annotation},
            keyword_rule{.name = "default", .kind = k::default_, .read = r::annotation, .vocabulary = v::meta_data},
            keyword_rule{.name = "nullable", .kind = k::ignored, .read = r::flag, .vocabulary = v::validation},
            keyword_rule{.name = "discriminator", .kind = k::discriminator, .read = r::annotation, .vocabulary = v::meta_data},
            keyword_rule{.name = "readOnly", .kind = k::read_only, .read = r::annotation, .vocabulary = v::meta_data},
            keyword_rule{.name = "writeOnly", .kind = k::write_only, .read = r::annotation, .vocabulary = v::meta_data},
            keyword_rule{.name = "xml", .kind = k::xml, .read = r::annotation, .vocabulary = v::meta_data},
            keyword_rule{.name = "externalDocs", .kind = k::external_docs, .read = r::annotation, .vocabulary = v::meta_data},
            keyword_rule{.name = "example", .kind = k::example, .read = r::annotation, .vocabulary = v::meta_data},
            keyword_rule{.name = "deprecated", .kind = k::deprecated, .read = r::annotation, .vocabulary = v::meta_data},
            keyword_rule{.name = "$ref", .kind = k::ref, .read = r::ref, .vocabulary = v::core},
        };
        // clang-format on
        return table;
    }

    /**
     No vocabulary: its meta-schema lists none.

     @return An empty table.
    */
    static std::span<const vocabulary_rule> vocabularies() noexcept { return {}; }
};

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_DIALECTS_OPENAPI3_0_HPP
