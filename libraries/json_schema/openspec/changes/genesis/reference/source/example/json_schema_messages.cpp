// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// An error's English message, then the message a hook writes in its place.

#include <webcpp/json_schema.hpp>

#include <boost/json/parse.hpp>

#include <iostream>
#include <memory_resource>
#include <string>

namespace js = webcpp::json_schema;

int main() {
    // tag::messages[]
    const js::validator validator;
    const auto schema = validator.compile(boost::json::parse(R"({"maxLength": 3})"));
    const auto instance = boost::json::parse(R"("abcdef")");
    const auto english = schema->validate(instance);
    std::cout << english->message(english->errors()[0]) << '\n';
    auto shout = [](const js::error& e, std::pmr::string& out) {
        out = "INVALID ";
        out += e.keyword();
    };
    const auto hooked =
        schema->validate(instance, {.messages = js::basic_message_hook<js::default_traits>(shout)});
    std::cout << hooked->message(hooked->errors()[0]) << '\n';
    // end::messages[]
}
