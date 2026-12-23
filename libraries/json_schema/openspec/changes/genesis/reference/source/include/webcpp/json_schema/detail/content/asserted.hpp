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
    /** `contentEncoding`, when it is another than `base64`: then the others are null. */
    const ir::keyword* unsupported = nullptr;

    /** `contentEncoding`, when it is `base64`, in any case. */
    const ir::keyword* encoding = nullptr;

    /** `contentMediaType`, when it is `application/json`, however it is written. */
    const ir::keyword* media_type = nullptr;

    /** `contentSchema`, beside such a `contentMediaType`. */
    const ir::keyword* schema = nullptr;
};

/**
 Whether `written` is `name` but for the case of its ASCII letters.

 @param written The name as a schema writes it.
 @param name The name, in small letters.
 @return Whether it is.
*/
constexpr bool is_named(std::string_view written, std::string_view name) noexcept {
    const auto lower = [](char c) {
        return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    };
    return std::ranges::equal(written, name, std::ranges::equal_to{}, lower);
}

/**
 Whether a media type is `application/json`, in any case and whatever its parameters.

 The type and the subtype have no case (RFC 2045, section 5.1), and `application/json` defines no
 parameter: one that is there, `charset` too, changes nothing of how the text is read (RFC 8259,
 section 11). So the parameters are not looked at, not even for their syntax.

 @param written The media type, as `contentMediaType` has it.
 @return Whether it is.
*/
constexpr bool is_json_media_type(std::string_view written) noexcept {
    written.remove_suffix(written.size() - std::min(written.find(';'), written.size()));
    written.remove_suffix(written.size() - (written.find_last_not_of(" \t") + 1));
    return is_named(written, "application/json");
}

/**
 The text that is the value of a keyword, or an empty one for a value of another shape.

 @param document The document.
 @param k A keyword of it.
 @return The text, in the document.
*/
template <traits Traits>
std::string_view text_of(const ir::basic_document<Traits>& document,
                         const ir::keyword& k) noexcept {
    const auto* const text = std::get_if<ir::text>(&k.data);
    return text == nullptr ? std::string_view{} : document.string(text->value);
}

/**
 The content keywords of `node` that assert when the options ask for it.

 An encoding's name has no case (RFC 2045, section 6.1). Beside one that is not `base64` none
 asserts, since nothing here knows what the string holds: a compile refuses it. `contentSchema`
 says nothing without a `contentMediaType` (validation, section 8.5).

 @param document The document.
 @param node The node.
 @return The keywords, all null when there is nothing to assert.
*/
template <traits Traits>
asserted_content content_of(const ir::basic_document<Traits>& document, ir::node_id node) noexcept {
    using kind = ir::keyword_kind;
    const ir::keyword* const encoding = document.find(node, kind::content_encoding);
    if (encoding != nullptr && !is_named(text_of(document, *encoding), "base64")) {
        return {.unsupported = encoding};
    }
    asserted_content found{.encoding = encoding};
    const ir::keyword* const type = document.find(node, kind::content_media_type);
    if (type != nullptr && is_json_media_type(text_of(document, *type))) {
        found.media_type = type;
        found.schema = document.find(node, kind::content_schema);
    }
    return found;
}

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_CONTENT_ASSERTED_HPP
