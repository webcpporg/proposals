// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** The user keyword that a keyword of the IR names, for the compiler and the emitter. */
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_USER_KEYWORD_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_USER_KEYWORD_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/ir/keyword.hpp>
#include <webcpp/json_schema/traits.hpp>
#include <webcpp/json_schema/vocabulary/vocabulary.hpp>

#include <span>
#include <string_view>

namespace webcpp::json_schema::detail {

/**
 The keyword of `vocabularies` at `place`.

 Tip: the IR holds no pointer, so a document names a user keyword by its place in the vocabularies
 of its load. The name tells when it is given others.

 @param vocabularies The vocabularies.
 @param place The place the document holds.
 @param name The keyword's name in the document.
 @return It, or nullptr when they have none there, or one of another name.
*/
template <traits Traits>
const basic_user_keyword<Traits>* user_keyword_at(
    std::span<const basic_vocabulary<Traits>> vocabularies, ir::user_payload place,
    std::string_view name) noexcept {
    if (place.vocabulary >= vocabularies.size() ||
        place.keyword >= vocabularies[place.vocabulary].keywords.size()) {
        return nullptr;
    }
    const basic_user_keyword<Traits>& found =
        vocabularies[place.vocabulary].keywords[place.keyword];
    return found.name == name ? &found : nullptr;
}

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_USER_KEYWORD_HPP
