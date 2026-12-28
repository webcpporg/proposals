// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The text this header holds is the JSON Schema Specification Authors', under the BSD 3-Clause
// License (LICENSE-JSON-SCHEMA.txt).

/**
 The meta-schema `https://json-schema.org/draft/2019-09/meta/applicator`, byte for byte.

 Written by `meta_schemas/generate.py` from `meta_schemas/draft2019-09/meta/applicator.json`:
 never edited by hand.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_META_SCHEMAS_DRAFT2019_09_META_APPLICATOR_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_META_SCHEMAS_DRAFT2019_09_META_APPLICATOR_HPP

#include <webcpp/json_schema/config.hpp>

#include <string_view>

namespace webcpp::json_schema::detail::meta_schemas {

/** The bytes of `https://json-schema.org/draft/2019-09/meta/applicator`. */
inline constexpr std::string_view draft2019_09_meta_applicator =
    R"json({
    "$schema": "https://json-schema.org/draft/2019-09/schema",
    "$id": "https://json-schema.org/draft/2019-09/meta/applicator",
    "$recursiveAnchor": true,

    "title": "Applicator vocabulary meta-schema",
    "type": ["object", "boolean"],
    "properties": {
        "additionalItems": { "$recursiveRef": "#" },
        "unevaluatedItems": { "$recursiveRef": "#" },
        "items": {
            "anyOf": [
                { "$recursiveRef": "#" },
                { "$ref": "#/$defs/schemaArray" }
            ]
        },
        "contains": { "$recursiveRef": "#" },
        "additionalProperties": { "$recursiveRef": "#" },
        "unevaluatedProperties": { "$recursiveRef": "#" },
        "properties": {
            "type": "object",
            "additionalProperties": { "$recursiveRef": "#" },
            "default": {}
        },
        "patternProperties": {
            "type": "object",
            "additionalProperties": { "$recursiveRef": "#" },
            "propertyNames": { "format": "regex" },
            "default": {}
        },
        "dependentSchemas": {
            "type": "object",
            "additionalProperties": {
                "$recursiveRef": "#"
            }
        },
        "propertyNames": { "$recursiveRef": "#" },
        "if": { "$recursiveRef": "#" },
        "then": { "$recursiveRef": "#" },
        "else": { "$recursiveRef": "#" },
        "allOf": { "$ref": "#/$defs/schemaArray" },
        "anyOf": { "$ref": "#/$defs/schemaArray" },
        "oneOf": { "$ref": "#/$defs/schemaArray" },
        "not": { "$recursiveRef": "#" }
    },
    "$defs": {
        "schemaArray": {
            "type": "array",
            "minItems": 1,
            "items": { "$recursiveRef": "#" }
        }
    }
}
)json";

}  // namespace webcpp::json_schema::detail::meta_schemas

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_META_SCHEMAS_DRAFT2019_09_META_APPLICATOR_HPP
