// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The text this header holds is the JSON Schema Specification Authors', under the BSD 3-Clause
// License (LICENSE-JSON-SCHEMA.txt).

/**
 The meta-schema `https://json-schema.org/draft/2020-12/meta/format-assertion`, byte for byte.

 Written by `meta_schemas/generate.py` from `meta_schemas/draft2020-12/meta/format-assertion.json`:
 never edited by hand.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_META_SCHEMAS_DRAFT2020_12_META_FORMAT_ASSERTION_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_META_SCHEMAS_DRAFT2020_12_META_FORMAT_ASSERTION_HPP

#include <webcpp/json_schema/config.hpp>

#include <string_view>

namespace webcpp::json_schema::detail::meta_schemas {

/** The bytes of `https://json-schema.org/draft/2020-12/meta/format-assertion`. */
inline constexpr std::string_view draft2020_12_meta_format_assertion =
    R"json({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "https://json-schema.org/draft/2020-12/meta/format-assertion",
    "$dynamicAnchor": "meta",

    "title": "Format vocabulary meta-schema for assertion results",
    "type": ["object", "boolean"],
    "properties": {
        "format": { "type": "string" }
    }
}
)json";

}  // namespace webcpp::json_schema::detail::meta_schemas

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_META_SCHEMAS_DRAFT2020_12_META_FORMAT_ASSERTION_HPP
