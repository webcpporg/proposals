// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The optimizations change nothing but the time: each schema of every dialect's cases, the optional
// ones too, compiled with them and without, gives every instance the same verdict, the same errors
// in the same order and the same annotations.

#include "runner.hpp"

#include <webcpp/json_schema/validator/validator.hpp>

#include <boost/json/serialize.hpp>

#include <array>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace js = webcpp::json_schema;
namespace suite = webcpp::test::suite;

namespace {

/** A dialect, and its directory in the suite. */
struct named_dialect {
    std::string_view name;
    js::dialect tag;
};

// OpenAPI 3.0 has no directory: its Schema Object is read with draft 4's keywords.
constexpr auto dialects = std::to_array<named_dialect>({
    {.name = "draft2020-12", .tag = js::dialect::draft2020_12},
    {.name = "draft2019-09", .tag = js::dialect::draft2019_09},
    {.name = "draft7", .tag = js::dialect::draft7},
    {.name = "draft6", .tag = js::dialect::draft6},
    {.name = "draft4", .tag = js::dialect::draft4},
    {.name = "draft4", .tag = js::dialect::openapi3_0},
});

/** What was compared, and how much of it differed. */
struct counts {
    int schemas = 0;
    int tests = 0;
    int differ = 0;
    /** The schemas whose plan for is_valid is not as lowered. */
    int optimized = 0;
};

/** `schema` compiled with or without the optimizations, or why it is refused. */
js::result<js::schema> compiled(const js::validator& validator, const boost::json::value& schema,
                                const js::compile_options& options, bool optimize) {
    auto document = validator.load(schema, options);
    if (!document) {
        return document.error();
    }
    auto code = js::detail::compile_plan(*document, {}, options, optimize);
    if (!code) {
        return code.error();
    }
    using shared = js::detail::compiled_schema<js::default_traits>;
    return js::detail::schema_access::make<js::default_traits>(std::make_shared<const shared>(
        shared{.document = std::move(*document), .code = std::move(*code)}));
}

/** All that validate records of `v`. */
std::string records_of(const js::schema& schema, const boost::json::value& v, js::collect what) {
    const auto outcome = schema.validate(v, {.what = what});
    if (!outcome) {
        return "an error";
    }
    const auto report = outcome->to_json(js::output_format::verbose);
    return report ? boost::json::serialize(*report) : "no report";
}

/** Compares the two forms of the schema of `c` over its tests. */
void compare(const js::schema& plain, const js::schema& optimized, std::string_view dialect,
             const boost::json::object& c, counts& n) {
    ++n.schemas;
    n.optimized += plain.explain() == optimized.explain() ? 0 : 1;
    for (const auto& entry : c.at("tests").as_array()) {
        const boost::json::object& t = entry.as_object();
        const boost::json::value& data = t.at("data");
        ++n.tests;
        const bool same = plain.is_valid(data) == optimized.is_valid(data) &&
                          records_of(plain, data, js::collect::errors) ==
                              records_of(optimized, data, js::collect::errors) &&
                          records_of(plain, data, js::collect::everything) ==
                              records_of(optimized, data, js::collect::everything);
        if (!same) {
            ++n.differ;
            std::cout << dialect << ": " << c.at("description").as_string() << ": "
                      << t.at("description").as_string() << "\n  "
                      << boost::json::serialize(c.at("schema")) << '\n'
                      << optimized.explain();
        }
    }
}

/** Every case of `d`; false when one differs or none is optimized. */
bool run(const js::validator& validator, const named_dialect& d) {
    js::registry registry;
    if (!suite::add_remotes(registry, WEBCPP_TEST_JSON_SCHEMA_TEST_SUITE)) {
        return false;
    }
    counts n;
    suite::for_each_case(
        WEBCPP_TEST_JSON_SCHEMA_TEST_SUITE, d.name,
        [&](const std::string& file, const boost::json::object& c) {
            const js::compile_options options{
                .registry = &registry,
                .default_dialect = d.tag,
                .format_assertion = suite::uses_format_assertion(file),
                .content_assertion = suite::uses_content_assertion(d.name, file),
            };
            const auto plain = compiled(validator, c.at("schema"), options, false);
            const auto optimized = compiled(validator, c.at("schema"), options, true);
            if (plain && optimized) {  // the suite's own programs judge what is refused
                compare(*plain, *optimized, d.name, c, n);
            }
        });
    std::cout << d.name << ": " << n.schemas << " schemas, " << n.optimized << " optimized, "
              << n.tests << " tests, " << n.differ << " differ\n";
    return n.optimized != 0 && n.differ == 0;
}

}  // namespace

int main() {
    const js::validator validator;
    bool passed = true;
    for (const named_dialect& d : dialects) {
        passed = run(validator, d) && passed;
    }
    return passed ? 0 : 1;
}
