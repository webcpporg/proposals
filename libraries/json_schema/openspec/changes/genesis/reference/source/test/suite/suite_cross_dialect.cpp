// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Between the dialects: each schema of a dialect's required tests, emitted into every other dialect
// that can say it and compiled again, gives every instance the verdict it gave. A schema that the
// target cannot say is counted and reported; a verdict that changes fails.

#include "runner.hpp"

#include <webcpp/json_schema/validator/validator.hpp>

#include <array>
#include <iostream>
#include <string>
#include <string_view>

namespace js = webcpp::json_schema;
namespace suite = webcpp::test::suite;

namespace {

/** A dialect, and its name in what the program prints: its directory in the suite, if it has one.
 */
struct named_dialect {
    std::string_view name;
    js::dialect tag;
};

constexpr auto dialects = std::to_array<named_dialect>({
    {.name = "draft2020-12", .tag = js::dialect::draft2020_12},
    {.name = "draft2019-09", .tag = js::dialect::draft2019_09},
    {.name = "draft7", .tag = js::dialect::draft7},
    {.name = "draft6", .tag = js::dialect::draft6},
    {.name = "draft4", .tag = js::dialect::draft4},
    {.name = "openapi3-0", .tag = js::dialect::openapi3_0},
});

/** What became of the schemas of one dialect in another. */
struct pair_count {
    int emitted = 0;
    int unrepresentable = 0;
    int changed = 0;
};

/** Why `original` and its form in `target` differ over the tests of `c`, or empty. */
std::string difference(const js::validator& validator, const js::schema& original, js::emitted& out,
                       js::dialect target, const boost::json::object& c) {
    const auto again = suite::reload(validator, out, target, js::compile_options());
    if (!again) {
        return "refused: " + std::string(again.error().where) + " " +
               std::string(again.error().what) + " (" + again.error().code.message() + ")";
    }
    for (const auto& t : c.at("tests").as_array()) {
        const auto& test = t.as_object();
        if (!suite::same_verdict(original, *again, test.at("data"))) {
            return "the verdict changed: " + std::string(test.at("description").as_string());
        }
    }
    return {};
}

/** Emits one schema of `source` into every other dialect, counting in `counts`, by target. */
void cross(const js::validator& validator, const js::schema& original, const named_dialect& source,
           const boost::json::object& c, std::array<pair_count, dialects.size()>& counts) {
    for (std::size_t i = 0; i < dialects.size(); ++i) {
        const named_dialect& target = dialects.at(i);
        if (target.tag == source.tag) {
            continue;
        }
        auto out = js::emit(original.ir(), target.tag);
        if (!out) {
            ++counts.at(i).unrepresentable;
            continue;
        }
        ++counts.at(i).emitted;
        const std::string why = difference(validator, original, *out, target.tag, c);
        if (!why.empty()) {
            ++counts.at(i).changed;
            std::cout << source.name << " -> " << target.name << ": "
                      << c.at("description").as_string() << ": " << why << "\n  "
                      << boost::json::serialize(c.at("schema")) << "\n  "
                      << boost::json::serialize(out->schema) << '\n';
        }
    }
}

/** Every required case of `source`; false when one is refused, changes or a target gets none. */
bool run(const js::validator& validator, const named_dialect& source) {
    js::registry registry;
    if (!suite::add_remotes(registry, WEBCPP_TEST_JSON_SCHEMA_TEST_SUITE)) {
        return false;
    }
    const js::compile_options options{
        .registry = &registry,
        .default_dialect = source.tag,
    };
    std::array<pair_count, dialects.size()> counts;
    bool passed = true;
    suite::for_each_case(WEBCPP_TEST_JSON_SCHEMA_TEST_SUITE, source.name,
                         [&](const std::string& file, const boost::json::object& c) {
                             if (file.starts_with("optional/")) {
                                 return;
                             }
                             const auto original = validator.compile(c.at("schema"), options);
                             if (!original) {
                                 std::cout << source.name << ": " << c.at("description").as_string()
                                           << ": refused\n";
                                 passed = false;
                                 return;
                             }
                             cross(validator, *original, source, c, counts);
                         });
    for (std::size_t i = 0; i < dialects.size(); ++i) {
        if (dialects.at(i).tag == source.tag) {
            continue;
        }
        const pair_count& n = counts.at(i);
        std::cout << source.name << " -> " << dialects.at(i).name << ": " << n.emitted
                  << " emitted, " << n.unrepresentable << " unrepresentable, " << n.changed
                  << " changed\n";
        passed = passed && n.emitted != 0 && n.changed == 0;
    }
    return passed;
}

}  // namespace

int main() {
    const js::validator validator;
    bool passed = true;
    for (const named_dialect& source : dialects) {
        // OpenAPI 3.0 has no suite of its own to begin with.
        if (source.tag != js::dialect::openapi3_0) {
            passed = run(validator, source) && passed;
        }
    }
    return passed ? 0 : 1;
}
