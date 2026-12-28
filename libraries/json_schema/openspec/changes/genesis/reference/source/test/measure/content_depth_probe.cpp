// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Validates a string whose content is {"items": ... } nested <depth> levels, asserted as
// application/json, collecting its errors; a trap is the stack running out (content_depth).

#include <webcpp/json_schema.hpp>

#include <boost/json/parse.hpp>

#include <cstdio>
#include <cstdlib>
#include <span>
#include <string>

namespace js = webcpp::json_schema;

int main(int argc, char** argv) {
    const std::span<char*> arguments(argv, static_cast<std::size_t>(argc));
    if (arguments.size() != 2) {
        return 2;
    }
    const std::size_t depth = std::strtoul(arguments[1], nullptr, 10);
    std::string text;
    for (std::size_t i = 0; i < depth; ++i) {
        text += R"({"items": )";
    }
    text += "true";
    text.append(depth, '}');
    const auto schema =
        js::validator().compile(boost::json::parse(R"({"contentMediaType": "application/json"})"),
                                {.content_assertion = true, .validate_schema = false});
    if (!schema) {
        return 2;
    }
    const auto outcome = schema->validate(
        boost::json::value(text), {.max_content_depth = js::content_depth::unchecked(depth)});
    std::printf("%zu %s\n", depth, outcome && outcome->valid() ? "read" : "refused");
}
