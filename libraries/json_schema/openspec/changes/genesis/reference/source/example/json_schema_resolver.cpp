// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// A resolver: the program's own lookup of a URI that neither the schema nor a registry knows,
// called once per URI during the compile; its error refuses the compile, naming the URI.

#include <webcpp/json_schema.hpp>

#include <boost/json/parse.hpp>

#include <functional>
#include <iostream>
#include <map>
#include <string>
#include <string_view>

namespace js = webcpp::json_schema;

int main() {
    // tag::resolver[]
    const std::map<std::string, std::string, std::less<>> documents{
        {"urn:example:positive", R"({"minimum": 0})"},
    };
    auto resolve =
        [&](std::string_view uri,
            const boost::json::storage_ptr& storage) -> boost::system::result<boost::json::value> {
        std::cout << "asked for " << uri << '\n';
        if (const auto it = documents.find(uri); it != documents.end()) {
            return boost::json::parse(it->second, storage);
        }
        return boost::system::errc::make_error_code(boost::system::errc::no_such_file_or_directory);
    };
    const js::validator validator;
    const auto schema = validator.compile(boost::json::parse(R"({"$ref": "urn:example:positive"})"),
                                          {.resolver = js::resolver_ref(resolve)});
    std::cout << std::boolalpha << schema->is_valid(boost::json::parse("-1")) << '\n';
    const auto missing = validator.compile(boost::json::parse(R"({"$ref": "urn:example:missing"})"),
                                           {.resolver = js::resolver_ref(resolve)});
    std::cout << missing.error().code.message() << ": " << missing.error().what << '\n';
    // end::resolver[]
}
