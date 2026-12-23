// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Which content keywords of a node have something to assert. */
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_CONTENT_ASSERTED_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_CONTENT_ASSERTED_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/ir/document.hpp>
#include <webcpp/json_schema/ir/ids.hpp>
#include <webcpp/json_schema/ir/keyword.hpp>
#include <webcpp/json_schema/traits.hpp>

#include <string_view>
#include <variant>

namespace webcpp::json_schema::detail {

/** The content keywords of a node that assert, each null when it only annotates or is absent. */
struct asserted_content {
    /** `contentEncoding`, when it is `base64`. */
    const ir::keyword* encoding = nullptr;

    /** `contentMediaType`, when it is `application/json`. */
    const ir::keyword* media_type = nullptr;

    /** `contentSchema`, beside such a `contentMediaType`. */
    const ir::keyword* schema = nullptr;
};

/**
 The content keywords of `node` that assert when the options ask for it.

 The names are compared as they are, without folding their case or reading a media type's
 parameters. Beside a `contentEncoding` that is not `base64` none asserts, since nothing here
 knows what the string holds; and `contentSchema` says nothing without a `contentMediaType`
 (validation, section 8.5).

 @param document The document.
 @param node The node.
 @return The keywords, all null when there is nothing to assert.
*/
template <traits Traits>
asserted_content content_of(const ir::basic_document<Traits>& document, ir::node_id node) noexcept {
    using kind = ir::keyword_kind;
    const auto is = [&](const ir::keyword& k, std::string_view name) {
        const auto* const text = std::get_if<ir::text>(&k.data);
        return text != nullptr && document.string(text->value) == name;
    };
    asserted_content found{.encoding = document.find(node, kind::content_encoding)};
    if (found.encoding != nullptr && !is(*found.encoding, "base64")) {
        return {};
    }
    const ir::keyword* const type = document.find(node, kind::content_media_type);
    if (type != nullptr && is(*type, "application/json")) {
        found.media_type = type;
        found.schema = document.find(node, kind::content_schema);
    }
    return found;
}

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_CONTENT_ASSERTED_HPP
