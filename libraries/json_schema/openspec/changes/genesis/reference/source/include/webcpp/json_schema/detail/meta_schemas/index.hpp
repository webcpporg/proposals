// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The official meta-schemas json_schema bundles, each found by its URI.

 Written by `meta_schemas/generate.py`: never edited by hand.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_META_SCHEMAS_INDEX_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_META_SCHEMAS_INDEX_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/meta_schemas/draft2019_09_meta_applicator.hpp>
#include <webcpp/json_schema/detail/meta_schemas/draft2019_09_meta_content.hpp>
#include <webcpp/json_schema/detail/meta_schemas/draft2019_09_meta_core.hpp>
#include <webcpp/json_schema/detail/meta_schemas/draft2019_09_meta_format.hpp>
#include <webcpp/json_schema/detail/meta_schemas/draft2019_09_meta_meta_data.hpp>
#include <webcpp/json_schema/detail/meta_schemas/draft2019_09_meta_validation.hpp>
#include <webcpp/json_schema/detail/meta_schemas/draft2019_09_schema.hpp>
#include <webcpp/json_schema/detail/meta_schemas/draft2020_12_meta_applicator.hpp>
#include <webcpp/json_schema/detail/meta_schemas/draft2020_12_meta_content.hpp>
#include <webcpp/json_schema/detail/meta_schemas/draft2020_12_meta_core.hpp>
#include <webcpp/json_schema/detail/meta_schemas/draft2020_12_meta_format_annotation.hpp>
#include <webcpp/json_schema/detail/meta_schemas/draft2020_12_meta_format_assertion.hpp>
#include <webcpp/json_schema/detail/meta_schemas/draft2020_12_meta_meta_data.hpp>
#include <webcpp/json_schema/detail/meta_schemas/draft2020_12_meta_unevaluated.hpp>
#include <webcpp/json_schema/detail/meta_schemas/draft2020_12_meta_validation.hpp>
#include <webcpp/json_schema/detail/meta_schemas/draft2020_12_schema.hpp>
#include <webcpp/json_schema/detail/meta_schemas/draft_04_schema.hpp>
#include <webcpp/json_schema/detail/meta_schemas/draft_06_schema.hpp>
#include <webcpp/json_schema/detail/meta_schemas/draft_07_schema.hpp>
#include <webcpp/json_schema/detail/meta_schemas/openapi3_0_schema.hpp>

#include <array>
#include <span>
#include <string_view>

namespace webcpp::json_schema::detail {

/** A bundled meta-schema, text that is parsed only when a schema references it. */
struct meta_schema {
    /** Its URI, without the empty fragment that drafts 4 to 7 write after it. */
    std::string_view uri;

    /** Its JSON text. */
    std::string_view text;
};

/** Every bundled meta-schema. */
inline constexpr auto all_meta_schemas = std::to_array<meta_schema>({
    {
        .uri = "http://json-schema.org/draft-04/schema",
        .text = meta_schemas::draft_04_schema,
    },
    {
        .uri = "http://json-schema.org/draft-06/schema",
        .text = meta_schemas::draft_06_schema,
    },
    {
        .uri = "http://json-schema.org/draft-07/schema",
        .text = meta_schemas::draft_07_schema,
    },
    {
        .uri = "https://json-schema.org/draft/2019-09/meta/applicator",
        .text = meta_schemas::draft2019_09_meta_applicator,
    },
    {
        .uri = "https://json-schema.org/draft/2019-09/meta/content",
        .text = meta_schemas::draft2019_09_meta_content,
    },
    {
        .uri = "https://json-schema.org/draft/2019-09/meta/core",
        .text = meta_schemas::draft2019_09_meta_core,
    },
    {
        .uri = "https://json-schema.org/draft/2019-09/meta/format",
        .text = meta_schemas::draft2019_09_meta_format,
    },
    {
        .uri = "https://json-schema.org/draft/2019-09/meta/meta-data",
        .text = meta_schemas::draft2019_09_meta_meta_data,
    },
    {
        .uri = "https://json-schema.org/draft/2019-09/meta/validation",
        .text = meta_schemas::draft2019_09_meta_validation,
    },
    {
        .uri = "https://json-schema.org/draft/2019-09/schema",
        .text = meta_schemas::draft2019_09_schema,
    },
    {
        .uri = "https://json-schema.org/draft/2020-12/meta/applicator",
        .text = meta_schemas::draft2020_12_meta_applicator,
    },
    {
        .uri = "https://json-schema.org/draft/2020-12/meta/content",
        .text = meta_schemas::draft2020_12_meta_content,
    },
    {
        .uri = "https://json-schema.org/draft/2020-12/meta/core",
        .text = meta_schemas::draft2020_12_meta_core,
    },
    {
        .uri = "https://json-schema.org/draft/2020-12/meta/format-annotation",
        .text = meta_schemas::draft2020_12_meta_format_annotation,
    },
    {
        .uri = "https://json-schema.org/draft/2020-12/meta/format-assertion",
        .text = meta_schemas::draft2020_12_meta_format_assertion,
    },
    {
        .uri = "https://json-schema.org/draft/2020-12/meta/meta-data",
        .text = meta_schemas::draft2020_12_meta_meta_data,
    },
    {
        .uri = "https://json-schema.org/draft/2020-12/meta/unevaluated",
        .text = meta_schemas::draft2020_12_meta_unevaluated,
    },
    {
        .uri = "https://json-schema.org/draft/2020-12/meta/validation",
        .text = meta_schemas::draft2020_12_meta_validation,
    },
    {
        .uri = "https://json-schema.org/draft/2020-12/schema",
        .text = meta_schemas::draft2020_12_schema,
    },
    {
        .uri = "https://spec.openapis.org/oas/3.0/schema/2021-09-28",
        .text = meta_schemas::openapi3_0_schema,
    },
});

/** The bundled meta-schemas, as a span. */
constexpr std::span<const meta_schema> bundled_meta_schemas() noexcept {
    return all_meta_schemas;
}

/**
 Finds a bundled meta-schema by its URI.

 @param uri An absolute URI, with or without an empty fragment; it is compared byte for byte.

 @return The bundled meta-schema of `uri`, or null when there is none.
*/
constexpr const meta_schema* find_meta_schema(std::string_view uri) noexcept {
    if (uri.ends_with('#')) {
        uri.remove_suffix(1);
    }
    for (const meta_schema& m : all_meta_schemas) {
        if (m.uri == uri) {
            return &m;
        }
    }
    return nullptr;
}

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_META_SCHEMAS_INDEX_HPP
