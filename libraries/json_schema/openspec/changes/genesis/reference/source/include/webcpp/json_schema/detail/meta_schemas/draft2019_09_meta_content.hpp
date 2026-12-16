// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The text this header holds is the JSON Schema Specification Authors', under the BSD 3-Clause
// License (LICENSE-JSON-SCHEMA.txt).

/**
 The meta-schema `https://json-schema.org/draft/2019-09/meta/content`, byte for byte.

 Written by `meta_schemas/generate.py` from `meta_schemas/draft2019-09/meta/content.json`:
 never edited by hand.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_META_SCHEMAS_DRAFT2019_09_META_CONTENT_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_META_SCHEMAS_DRAFT2019_09_META_CONTENT_HPP

#include <webcpp/json_schema/config.hpp>

#include <string_view>

namespace webcpp::json_schema::detail::meta_schemas {

/** The bytes of `https://json-schema.org/draft/2019-09/meta/content`. */
inline constexpr std::string_view draft2019_09_meta_content =
    R"json({
    "$schema": "https://json-schema.org/draft/2019-09/schema",
    "$id": "https://json-schema.org/draft/2019-09/meta/content",
    "$recursiveAnchor": true,

    "title": "Content vocabulary meta-schema",

    "type": ["object", "boolean"],
    "properties": {
        "contentMediaType": { "type": "string" },
        "contentEncoding": { "type": "string" },
        "contentSchema": { "$recursiveRef": "#" }
    }
}
)json";

}  // namespace webcpp::json_schema::detail::meta_schemas

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_META_SCHEMAS_DRAFT2019_09_META_CONTENT_HPP
