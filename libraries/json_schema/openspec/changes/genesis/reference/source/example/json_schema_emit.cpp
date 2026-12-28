// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// A schema written back as 2020-12 and as draft 7: draft 7 has no `unevaluatedItems`, which the
// emitter leaves out and names, and spells the array form of `items` its own way.

#include <webcpp/json_schema.hpp>

#include <boost/json/parse.hpp>
#include <boost/json/serialize.hpp>

#include <array>
#include <iostream>

namespace js = webcpp::json_schema;

int main() {
    // tag::emit[]
    const js::validator validator;
    const auto document = validator.load(boost::json::parse(R"({
        "prefixItems": [{"type": "string"}],
        "items": {"type": "integer"},
        "unevaluatedItems": false
    })"));
    const js::emit_options options{
        .on_unrepresentable = js::unrepresentable::drop,
        .write_schema_keyword = false,
    };
    for (const js::dialect target :
         std::to_array({js::dialect::draft2020_12, js::dialect::draft7})) {
        const auto out = js::emit(*document, target, options);
        std::cout << boost::json::serialize(out->schema) << '\n';
    }
    // end::emit[]
}
