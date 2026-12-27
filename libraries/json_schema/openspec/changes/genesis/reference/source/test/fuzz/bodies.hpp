// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// What a fuzzer does with one input, and what the library must hold for every input: no crash, and
// the promises checked here, each of which aborts when it is broken. The own lane fuzz runs them
// under libFuzzer, and fuzz_regressions_test on every lane over what the lane has found.
//
// An input's first byte says which dialect is the default, `0` to `5`, so that a text file is an
// input as it is; any other byte is one of them too. The rest is a schema, as JSON text, and for
// the validator a NUL byte and an instance after it.

#ifndef WEBCPP_TEST_JSON_SCHEMA_FUZZ_BODIES_HPP
#define WEBCPP_TEST_JSON_SCHEMA_FUZZ_BODIES_HPP

#include <webcpp/json_schema.hpp>

#include <boost/json/object.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/storage_ptr.hpp>
#include <boost/json/value.hpp>
#include <boost/system/errc.hpp>
#include <boost/system/result.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory_resource>
#include <string_view>
#include <utility>

namespace webcpp::test::fuzz {

namespace js = webcpp::json_schema;

// Ends the program, as a fuzzer reads a failure, unless the promise `what` was held.
inline void promise(bool held, std::string_view what) {
    if (!held) {
        std::cerr << "broken: " << what << '\n';
        std::abort();
    }
}

// The dialect the first byte of an input names.
inline js::dialect dialect_of(char first) {
    static constexpr std::array dialects{
        js::dialect::draft2020_12, js::dialect::draft2019_09, js::dialect::draft7,
        js::dialect::draft6,       js::dialect::draft4,       js::dialect::openapi3_0,
    };
    return dialects[static_cast<unsigned char>(first) % dialects.size()];
}

// The options of `dialect`; the registry, one for the program, keeps the compiled meta-schemas,
// which would be most of an input's time.
inline js::compile_options options_of(js::dialect dialect, bool validate_schema) {
    static js::registry registry;
    return {
        .registry = &registry,
        .default_dialect = dialect,
        .validate_schema = validate_schema,
    };
}

// Loads and compiles `schema` with a loose and a strict pair of options. What compiles with its
// meta-schema's check must load without it, and what loads is a sound document. Returns whether the
// schema loaded.
inline bool load_soundly(const js::validator& validator, const js::compile_options& loose,
                         const js::compile_options& strict, const auto& schema) {
    const auto document = validator.load(schema, loose);
    const auto compiled = validator.compile(schema, strict);
    promise(document.has_value() || !compiled.has_value(), "a schema that compiles loads");
    promise(!document.has_value() || document->check().has_value(), "a loaded document is sound");
    return document.has_value();
}

// The same of `schema` as the component `a` of a whole OpenAPI document that a resolver answers,
// where its references resolve.
inline bool load_inside_a_document(const js::validator& validator,
                                   const boost::json::value& schema) {
    auto resolve =
        [&](std::string_view uri,
            const boost::json::storage_ptr& storage) -> boost::system::result<boost::json::value> {
        if (uri != "urn:api") {
            return make_error_code(boost::system::errc::no_such_file_or_directory);
        }
        boost::json::object schemas(storage);
        schemas.emplace("a",
                        js::detail::deep_copy(schema, storage, *std::pmr::get_default_resource()));
        boost::json::object components(storage);
        components.emplace("schemas", std::move(schemas));
        boost::json::object document(storage);
        document.emplace("openapi", "3.0.4");
        document.emplace("components", std::move(components));
        return document;
    };
    js::compile_options loose = options_of(js::dialect::openapi3_0, false);
    js::compile_options strict = options_of(js::dialect::openapi3_0, true);
    loose.resolver = js::resolver_ref(resolve);
    strict.resolver = js::resolver_ref(resolve);
    return load_soundly(validator, loose, strict,
                        boost::json::parse(R"({"$ref": "urn:api#/components/schemas/a"})"));
}

// Loads and compiles a schema, and an OpenAPI 3.0 one inside a whole document too. Returns whether
// the schema loaded.
inline bool load_one(std::string_view input) {
    if (input.empty()) {
        return false;
    }
    const auto schema = js::parse(input.substr(1));
    if (!schema) {
        return false;
    }
    const js::dialect dialect = dialect_of(input.front());
    const js::validator validator;
    if (dialect == js::dialect::openapi3_0) {
        (void)load_inside_a_document(validator, schema->value);
    }
    return load_soundly(validator, options_of(dialect, false), options_of(dialect, true), *schema);
}

// Validates an instance against a schema in every mode, which must agree, and writes the report
// that needs all that was collected. Returns whether there was a verdict.
inline bool validate_one(std::string_view input) {
    const std::size_t nul = input.find('\0');
    if (nul == 0 || nul == std::string_view::npos) {
        return false;
    }
    const auto schema = js::parse(input.substr(1, nul - 1));
    const auto instance = js::parse(input.substr(nul + 1));
    if (!schema || !instance) {
        return false;
    }
    const js::validator validator;
    js::compile_options options = options_of(dialect_of(input.front()), false);
    options.format_assertion = true;   // each format's check runs too, and its annotation
    options.content_assertion = true;  // and what a string holds is decoded, parsed and checked
    const auto compiled = validator.compile(*schema, options);
    if (!compiled) {
        return false;
    }
    // A small budget keeps a hostile input fast, and lets the fuzzer reach what runs out of it.
    constexpr std::uint64_t budget = 100'000;
    const bool valid = compiled->is_valid(instance->value, {.work_budget = budget});
    for (const js::collect what : {
             js::collect::errors,
             js::collect::errors_and_annotations,
             js::collect::everything,
         }) {
        const auto outcome =
            compiled->validate(instance->value, {.what = what, .work_budget = budget});
        if (outcome.has_error()) {
            // The one error it may be: the annotations of a valid instance, past the budget.
            promise(valid && what != js::collect::errors, "a validation has an outcome");
            promise(outcome.error().code == js::errc::work_limit, "only the work ran out");
            continue;
        }
        promise(outcome->valid() == valid, "is_valid and validate agree");
        promise(valid || !outcome->errors().empty(), "an invalid instance has an error");
        if (what == js::collect::everything) {
            promise(outcome->to_json(js::output_format::verbose).has_value(),
                    "a report is written");
        }
    }
    return true;
}

}  // namespace webcpp::test::fuzz

#endif  // WEBCPP_TEST_JSON_SCHEMA_FUZZ_BODIES_HPP
