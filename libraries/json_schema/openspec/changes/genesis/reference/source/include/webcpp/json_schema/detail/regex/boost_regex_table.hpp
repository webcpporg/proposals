// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The Boost backend's feature table, which its conformance test measured over
 corvus-dotnet's corpus of V8's answers (V8 13.6.233.17-node.58):
 a feature is verified when 95% of the compiled patterns that have it are
 right, a provisional threshold. test/regex_conformance/boost_regex.json
 holds the figures. Written by `regex_corpus --write-header`, whose rule
 this is: never edited by hand.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_REGEX_BOOST_REGEX_TABLE_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_REGEX_BOOST_REGEX_TABLE_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/regex/regex_policy.hpp>

#include <webcpp/lexical/regex/features.hpp>

#include <cstddef>

namespace webcpp::json_schema::detail::regex {

/** The Boost backend's table: each feature's measured status. */
inline constexpr feature_table boost_regex_table = [] {
    feature_table t;
    using f = lexical::ecma262::feature;
    using enum feature_status;
    t.status[static_cast<std::size_t>(f::core)] = verified;
    t.status[static_cast<std::size_t>(f::literal_astral)] = verified;
    t.status[static_cast<std::size_t>(f::escape_unicode_brace)] = verified;
    t.status[static_cast<std::size_t>(f::escape_surrogate_pair)] = verified;
    t.status[static_cast<std::size_t>(f::escape_control)] = verified;
    t.status[static_cast<std::size_t>(f::dot)] = verified;
    t.status[static_cast<std::size_t>(f::class_digit)] = verified;
    t.status[static_cast<std::size_t>(f::class_word)] = verified;
    t.status[static_cast<std::size_t>(f::class_space)] = verified;
    t.status[static_cast<std::size_t>(f::class_escape_negated)] = verified;
    t.status[static_cast<std::size_t>(f::class_inverted)] = verified;
    t.status[static_cast<std::size_t>(f::class_empty)] = verified;
    t.status[static_cast<std::size_t>(f::class_inverted_empty)] = verified;
    t.status[static_cast<std::size_t>(f::class_range_astral)] = verified;
    t.status[static_cast<std::size_t>(f::class_holds_escape)] = verified;
    t.status[static_cast<std::size_t>(f::property_general_category)] = verified;
    t.status[static_cast<std::size_t>(f::property_script)] = verified;
    t.status[static_cast<std::size_t>(f::property_script_extensions)] = verified;
    t.status[static_cast<std::size_t>(f::property_binary)] = verified;
    t.status[static_cast<std::size_t>(f::property_negated)] = verified;
    t.status[static_cast<std::size_t>(f::anchor_start)] = verified;
    t.status[static_cast<std::size_t>(f::anchor_end)] = verified;
    t.status[static_cast<std::size_t>(f::word_boundary)] = verified;
    t.status[static_cast<std::size_t>(f::modifier_group)] = verified;
    t.status[static_cast<std::size_t>(f::multiline)] = verified;
    t.status[static_cast<std::size_t>(f::dot_all)] = verified;
    t.status[static_cast<std::size_t>(f::ignore_case)] = verified;
    t.status[static_cast<std::size_t>(f::ignore_case_non_ascii)] = verified;
    t.status[static_cast<std::size_t>(f::ignore_case_class)] = verified;
    t.status[static_cast<std::size_t>(f::group_capturing)] = verified;
    t.status[static_cast<std::size_t>(f::group_named)] = verified;
    t.status[static_cast<std::size_t>(f::group_named_duplicate)] = refused;
    t.status[static_cast<std::size_t>(f::lookahead)] = verified;
    t.status[static_cast<std::size_t>(f::lookaround_negative)] = verified;
    t.status[static_cast<std::size_t>(f::lookbehind_fixed)] = verified;
    t.status[static_cast<std::size_t>(f::lookbehind_variable)] = verified;
    t.status[static_cast<std::size_t>(f::lookbehind_unbounded)] = verified;
    t.status[static_cast<std::size_t>(f::lookbehind_unequal_alternatives)] = verified;
    t.status[static_cast<std::size_t>(f::lookbehind_capture)] = verified;
    t.status[static_cast<std::size_t>(f::backreference)] = verified;
    t.status[static_cast<std::size_t>(f::backreference_named)] = verified;
    t.status[static_cast<std::size_t>(f::backreference_forward)] = verified;
    t.status[static_cast<std::size_t>(f::backreference_into_quantified)] = verified;
    t.status[static_cast<std::size_t>(f::backreference_ignore_case)] = verified;
    t.status[static_cast<std::size_t>(f::quantifier_lazy)] = verified;
    t.status[static_cast<std::size_t>(f::quantifier_counted)] = verified;
    t.status[static_cast<std::size_t>(f::quantified_nullable)] = verified;
    return t;
}();

}  // namespace webcpp::json_schema::detail::regex

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_REGEX_BOOST_REGEX_TABLE_HPP
