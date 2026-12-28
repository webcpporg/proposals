// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Draft 6 loaded: what it shares with draft 7, and the keywords it does not have yet.

#include <webcpp/json_schema.hpp>

#include "loader_drafts.hpp"

#include <boost/core/lightweight_test.hpp>

#include <string>

namespace {

namespace test = webcpp::test;
namespace js = webcpp::json_schema;
using k = js::ir::keyword_kind;

constexpr js::dialect draft6 = js::dialect::draft6;

void what_draft6_lacks() {
    for (const char* keyword : {
             "if",
             "then",
             "else",
             "$comment",
             "contentEncoding",
             "contentMediaType",
             "readOnly",
             "writeOnly",
         }) {
        const auto d = test::loaded(draft6, std::string(R"({")") + keyword + R"(": "x"})");
        BOOST_TEST_EQ(test::name_of(d, k::ignored), keyword);
    }
}

void its_own_keywords() {
    const auto d = test::loaded(
        draft6, R"({"const": 1, "contains": true, "propertyNames": true, "examples": []})");
    BOOST_TEST_EQ(d.keywords(d.root()).size(), 4U);
    BOOST_TEST_EQ(test::count(d, k::ignored), 0U);
    BOOST_TEST_EQ(js::detail::dialect_machinery<js::draft6>::keywords().size(), 36U);
}

}  // namespace

int main() {
    test::drafts_6_and_7(draft6);
    test::schema_uri_spellings(draft6, "http://json-schema.org/draft-06/schema",
                               "http://json-schema.org/draft-06/schema/");
    what_draft6_lacks();
    its_own_keywords();
    return boost::report_errors();
}
