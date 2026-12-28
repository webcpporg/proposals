// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Parses {"items": ... } nested <depth> levels as js::parse runs Boost.JSON's parser, through its
// handler, but without its bound; a trap is the stack running out (max_parse_depth).

#include <webcpp/json_schema/json/parse.hpp>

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
    boost::json::parse_options options;
    options.numbers = boost::json::number_precision::precise;
    options.max_depth = depth + 1;
    js::parsed_json parsed;
    boost::json::basic_parser<js::detail::exact_handler<js::default_traits>> parser(
        options, parsed.storage->storage(), parsed.storage->resource(), parsed.exact_numbers);
    boost::system::error_code ec;
    (void)parser.write_some(false, text.data(), text.size(), ec);
    std::printf("%zu %s\n", depth, ec ? "refused" : "parsed");
}
