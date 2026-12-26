// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// A keyword of the program's own, `x-prefix`: its value is checked as the schema loads, and it is
// asked about every string.

#include <webcpp/json_schema.hpp>

#include <boost/json/parse.hpp>
#include <boost/system/errc.hpp>
#include <boost/system/result.hpp>

#include <array>
#include <iostream>

namespace js = webcpp::json_schema;

// tag::vocabulary[]
namespace {

boost::system::result<void> is_text(const boost::json::value& value) {
    if (value.is_string()) {
        return {};
    }
    return make_error_code(boost::system::errc::invalid_argument);
}

boost::system::result<bool> has_prefix(const js::user_call& call) {
    return call.instance.get_string().starts_with(call.value.get_string());
}

}  // namespace

int main() {
    const std::array keywords{
        js::basic_user_keyword<js::default_traits>{
            .name = "x-prefix",
            .check = is_text,
            .validate = has_prefix,
            .applies_to = js::ir::type_set{js::ir::type_set::string},
        },
    };
    const std::array vocabularies{
        js::basic_vocabulary<js::default_traits>{
            .uri = "https://example.com/prefix",
            .keywords = keywords,
        },
    };
    const js::validator validator;
    const auto schema = validator.compile(boost::json::parse(R"({"x-prefix": "SKU-"})"),
                                          {.vocabularies = vocabularies});
    const auto part = boost::json::parse(R"("PART-12")");
    const auto outcome = schema->validate(part);
    for (const js::error& e : outcome->errors()) {
        std::cout << e.keyword() << ": " << outcome->message(e) << '\n';
    }

    const auto refused =
        validator.compile(boost::json::parse(R"({"x-prefix": 4})"), {.vocabularies = vocabularies});
    std::cout << refused.error().where << ": " << refused.error().code.message() << '\n';
}

// end::vocabulary[]
