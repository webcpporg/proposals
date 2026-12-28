// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Annotations: what the keywords that passed say about the instance, collected when validate is
// asked for them.

#include <webcpp/json_schema.hpp>

#include <boost/json.hpp>

#include <iostream>

namespace js = webcpp::json_schema;

int main() {
    // tag::annotations[]
    const js::validator validator;
    const auto schema = validator.compile(boost::json::parse(R"({
        "title": "A point",
        "properties": {"x": {"type": "number"}, "y": {"type": "number"}}
    })"));
    const auto instance = boost::json::parse(R"({"x": 1, "y": 2})");
    const auto outcome = schema->validate(instance, {.what = js::collect::errors_and_annotations});
    for (const js::annotation& a : outcome->annotations()) {
        std::cout << a.keyword() << " at '" << a.instance_location()
                  << "': " << boost::json::serialize(a.value()) << '\n';
    }
    // end::annotations[]
}
