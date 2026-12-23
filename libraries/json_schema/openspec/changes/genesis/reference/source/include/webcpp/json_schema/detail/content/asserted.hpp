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

#include <algorithm>
#include <functional>
#include <string_view>
#include <variant>

namespace webcpp::json_schema::detail {

/** The content keywords of a node that assert, each null when it only annotates or is absent. */
struct asserted_content {
    /** `contentEncoding`, when it is `base64`. */
    const ir::keyword* encoding = nullptr;

    /** `contentMediaType`, when it is `application/json`, however it is written. */
    const ir::keyword* media_type = nullptr;

    /** `contentSchema`, beside such a `contentMediaType`. */
    const ir::keyword* schema = nullptr;
};

/**
 Whether a media type is `application/json`, in any case and whatever its parameters.

 The type and the subtype have no case (RFC 2045, section 5.1), and `application/json` defines no
 parameter: one that is there, `charset` too, changes nothing of how the text is read (RFC 8259,
 section 11). So the parameters are not looked at, not even for their syntax.

 @param written The media type, as `contentMediaType` has it.
 @return Whether it is.
*/
constexpr bool is_json_media_type(std::string_view written) noexcept {
    constexpr std::string_view json = "application/json";
    const auto lower = [](char c) {
        return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    };
    written.remove_suffix(written.size() - std::min(written.find(';'), written.size()));
    written.remove_suffix(written.size() - (written.find_last_not_of(" \t") + 1));
    return std::ranges::equal(written, json, std::ranges::equal_to{}, lower);
}

/**
 The content keywords of `node` that assert when the options ask for it.

 `base64` is compared as it is, and the media type by `is_json_media_type`. Beside a
 `contentEncoding` that is not `base64` none asserts, since nothing here knows what the string
 holds; and `contentSchema` says nothing without a `contentMediaType` (validation, section 8.5).

 @param document The document.
 @param node The node.
 @return The keywords, all null when there is nothing to assert.
*/
template <traits Traits>
asserted_content content_of(const ir::basic_document<Traits>& document, ir::node_id node) noexcept {
    using kind = ir::keyword_kind;
    const auto written = [&](const ir::keyword& k) {
        const auto* const text = std::get_if<ir::text>(&k.data);
        return text == nullptr ? std::string_view{} : document.string(text->value);
    };
    asserted_content found{.encoding = document.find(node, kind::content_encoding)};
    if (found.encoding != nullptr && written(*found.encoding) != "base64") {
        return {};
    }
    const ir::keyword* const type = document.find(node, kind::content_media_type);
    if (type != nullptr && is_json_media_type(written(*type))) {
        found.media_type = type;
        found.schema = document.find(node, kind::content_schema);
    }
    return found;
}

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_CONTENT_ASSERTED_HPP
