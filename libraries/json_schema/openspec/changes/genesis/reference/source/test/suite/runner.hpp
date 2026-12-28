// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The runner of the official JSON Schema Test Suite: every test of a dialect, through compile,
// is_valid and validate, against the dialect's known failures, which its record mode writes and
// no one edits by hand. In its round-trip mode each compiled schema is also emitted, compiled
// again and compared with the original, and the tests run against the one compiled again. Split
// so that no function passes clang-tidy's complexity of 25.

#ifndef WEBCPP_TEST_JSON_SCHEMA_SUITE_RUNNER_HPP
#define WEBCPP_TEST_JSON_SCHEMA_SUITE_RUNNER_HPP

#include "output.hpp"

#include <webcpp/json_schema/dialects/dialect.hpp>
#include <webcpp/json_schema/emitter/emit.hpp>
#include <webcpp/json_schema/errors.hpp>
#include <webcpp/json_schema/ir/equivalent.hpp>
#include <webcpp/json_schema/output/error.hpp>
#include <webcpp/json_schema/output/outcome.hpp>
#include <webcpp/json_schema/registry/registry.hpp>

#include <boost/json.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace webcpp::test::suite {

namespace js = webcpp::json_schema;

/** A test of the suite: its file under tests/<dialect>, its case's and its own descriptions. */
struct test_id {
    std::string file;
    std::string case_description;
    std::string test_description;

    friend bool operator<(const test_id& a, const test_id& b) {
        return std::tie(a.file, a.case_description, a.test_description) <
               std::tie(b.file, b.case_description, b.test_description);
    }
};

/** How a runner runs; later tasks append members at the end, so every runner's braces hold. */
struct run_options {
    /** The suite's root: WEBCPP_TEST_JSON_SCHEMA_TEST_SUITE. */
    std::string_view root;
    /** The dialect's directory under tests/: "draft2020-12". */
    std::string_view dialect;
    /** The path of the dialect's known failures. */
    std::string_view known_failures;
    /** Print the failing tests as a list, with their reasons, instead of checking the list. */
    bool record = false;
    /**
     Also render each compiled test's basic, detailed and verbose reports, and check each against
     the validation verdict, the requested shape and the official output schema.
    */
    bool output = false;
    /**
     Also emit each compiled schema as this dialect and compile what it wrote: the two graphs
     must be equivalent, and the tests run against the one compiled again.
    */
    std::optional<js::dialect> round_trip{};
    /** The dialect of a schema without a `$schema`, or the validator's own default. */
    std::optional<js::dialect> default_dialect{};
};

inline std::string read_file(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

/** The dialect's test files, relative to tests/<dialect>, sorted. */
inline std::vector<std::string> files_of(std::string_view root, std::string_view dialect) {
    const std::filesystem::path base = std::filesystem::path(root) / "tests" / dialect;
    std::vector<std::string> files;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(base)) {
        if (entry.is_regular_file() && entry.path().extension() == ".json") {
            // Lexically: relative() canonicalizes through the file system, which WASI refuses.
            const std::filesystem::path& found = entry.path();
            files.push_back(found.lexically_relative(base).generic_string());
        }
    }
    std::ranges::sort(files);
    return files;
}

/** Calls `visit(file, case)` for every case of the dialect, file by file. */
template <class Visit>
void for_each_case(std::string_view root, std::string_view dialect, Visit visit) {
    const std::filesystem::path base = std::filesystem::path(root) / "tests" / dialect;
    for (const std::string& file : files_of(root, dialect)) {
        const boost::json::value cases = boost::json::parse(read_file(base / file));
        for (const auto& c : cases.as_array()) {
            visit(file, c.as_object());
        }
    }
}

inline bool uses_format_assertion(std::string_view file) {
    return file.starts_with("optional/format/") || file == "optional/format-assertion.json";
}

/** Draft 7 alone lets `contentEncoding` and `contentMediaType` assert. */
inline bool uses_content_assertion(std::string_view dialect, std::string_view file) {
    return dialect == "draft7" && file == "optional/content.json";
}

inline bool is_refusal(const js::diagnostic& error, js::errc code, std::string_view where,
                       std::string_view what) {
    return error.code == code && std::string_view(error.where) == where &&
           std::string_view(error.what) == what;
}

/** The tests of the vocabulary case, whose schema the emitter refuses. */
inline bool is_vocabulary_test(std::string_view test) {
    return test == "applicator vocabulary still works" || test == "no validation: valid number" ||
           test == "no validation: invalid number, but it still validates";
}

/** A reason permits recording only the refusal that the deferred feature accounts for. */
inline std::string_view recordable_reason(std::string_view dialect, const test_id& id,
                                          const js::diagnostic& error, std::string_view kind) {
    // A vocabulary a custom meta-schema switched off: its keywords were loaded as annotations,
    // and written under their names in a schema of the standard dialect they would assert.
    if ((dialect == "draft2020-12" || dialect == "draft2019-09") && id.file == "vocabulary.json" &&
        id.case_description ==
            "schema that uses custom metaschema with with no validation vocabulary" &&
        is_vocabulary_test(id.test_description) && kind == "emit_refusal" &&
        is_refusal(error, js::errc::unrepresentable, "/properties/numberProperty", "minimum")) {
        return "permanent until the IR names a resource's meta-schema: the emitted $schema "
               "cannot switch the vocabulary off again";
    }
    // A 2019-09 document of the registry, in which `prefixItems` is an unknown keyword.
    if (dialect == "draft2020-12" && id.file == "optional/cross-draft.json" &&
        id.case_description == "refs to historic drafts are processed as historic drafts" &&
        id.test_description == "first item not a string is valid" && kind == "emit_refusal" &&
        is_refusal(error, js::errc::unrepresentable, "/$defs/__resource0", "prefixItems")) {
        return "permanent while the emitter writes one dialect: 2020-12 would read the prefixItems "
               "that the document's own, 2019-09, leaves unknown";
    }
    // The one vocabulary that makes `format` assert, which no official meta-schema has.
    if (dialect == "draft2020-12" && id.file == "optional/format-assertion.json" &&
        kind == "emit_refusal" && is_refusal(error, js::errc::unrepresentable, "", "format")) {
        return "permanent until the IR names a resource's meta-schema: the emitted $schema "
               "cannot make format assert again";
    }
    if (kind != "compile_refusal") {
        return {};
    }
    // The bound needs 17 digits; decimal64_t refuses it instead of rounding.
    if (id.file == "optional/bignum.json" && id.case_description == "minimum integer comparison" &&
        id.test_description == "comparison works for very negative numbers" &&
        is_refusal(error, js::errc::invalid_number, "/minimum", "minimum")) {
        return "permanent: decimal64_t cannot hold the bound; decimal128_t traits can";
    }
    return {};
}

/**
 The failure promised by a recorded entry: a compile refusal, or, in the round-trip mode, the
 emitter's refusal of the schema that compiled.
*/
struct expected_refusal {
    js::errc code;
    std::string where;
    std::string what;
    std::string kind = "compile_refusal";
};

using known_failures = std::map<test_id, expected_refusal>;

/** The bookkeeping of one run: what passed, what failed, against what was listed. */
struct ledger {
    known_failures known;
    std::map<test_id, bool> seen;
    boost::json::array recorded;
    int passed = 0;
    int matched = 0;
    int unexpected = 0;
};

inline bool has_strings(const boost::json::object& object,
                        std::initializer_list<std::string_view> keys) {
    return std::ranges::all_of(keys, [&](std::string_view key) {
        const auto* value = object.if_contains(key);
        return value != nullptr && value->is_string();
    });
}

inline std::optional<known_failures> read_known(const boost::json::array& list) {
    known_failures known;
    for (const auto& entry : list) {
        const auto* o = entry.if_object();
        if (o == nullptr || !has_strings(*o, {"file", "case", "test", "reason"}) ||
            o->at("reason").as_string().empty()) {
            return std::nullopt;
        }
        const auto* value = o->if_contains("failure");
        const auto* failure = value != nullptr ? value->if_object() : nullptr;
        if (failure == nullptr || !has_strings(*failure, {"kind", "where", "what"}) ||
            (failure->at("kind").as_string() != "compile_refusal" &&
             failure->at("kind").as_string() != "emit_refusal")) {
            return std::nullopt;
        }
        const auto* code = failure->if_contains("code");
        if (code == nullptr || !code->is_int64() || code->as_int64() <= 0 ||
            !std::in_range<int>(code->as_int64())) {
            return std::nullopt;
        }
        const test_id id{
            .file = boost::json::value_to<std::string>(o->at("file")),
            .case_description = boost::json::value_to<std::string>(o->at("case")),
            .test_description = boost::json::value_to<std::string>(o->at("test")),
        };
        const expected_refusal refusal{
            .code = static_cast<js::errc>(code->as_int64()),
            .where = boost::json::value_to<std::string>(failure->at("where")),
            .what = boost::json::value_to<std::string>(failure->at("what")),
            .kind = boost::json::value_to<std::string>(failure->at("kind")),
        };
        if (!known.emplace(id, refusal).second) {
            return std::nullopt;
        }
    }
    return known;
}

inline void print_id(std::ostream& out, const char* what, const test_id& id) {
    out << what << id.file << " / " << id.case_description << " / " << id.test_description;
}

inline void note_unexpected(ledger& l, const run_options& options, const test_id& id,
                            std::string_view why) {
    ++l.unexpected;
    print_id(std::cerr, options.record ? "not recordable: " : "unexpected failure: ", id);
    std::cerr << ": " << why << '\n';
}

inline void note_refusal(ledger& l, const run_options& options, const test_id& id,
                         const js::diagnostic& error, std::string_view kind = "compile_refusal") {
    if (options.record) {
        const std::string_view reason = recordable_reason(options.dialect, id, error, kind);
        if (!reason.empty()) {
            const boost::json::object failure{
                {"kind", kind},
                {"code", error.code.value()},
                {"where", std::string_view(error.where)},
                {"what", std::string_view(error.what)},
            };
            l.recorded.push_back({
                {"file", id.file},
                {"case", id.case_description},
                {"test", id.test_description},
                {"reason", reason},
                {"failure", failure},
            });
            return;
        }
    } else if (const auto it = l.known.find(id); it != l.known.end()) {
        const auto& expected = it->second;
        if (expected.kind == kind &&
            is_refusal(error, expected.code, expected.where, expected.what)) {
            ++l.matched;
            return;
        }
    }
    note_unexpected(l, options, id,
                    "schema refused: " + std::string(error.where) + " " + std::string(error.what) +
                        " (" + error.code.message() + ")");
}

/** Set the verdict and check that the ordinary and annotated validation agree with it. */
template <class Schema>
std::string_view verdict_of(const Schema& schema, const boost::json::value& data, bool& flag) {
    flag = schema.is_valid(data);
    const auto outcome = schema.validate(data);
    if (!outcome || outcome->valid() != flag) {
        return "is_valid and validate disagree";
    }
    const auto annotated = schema.validate(data, {.what = js::collect::errors_and_annotations});
    if (!annotated || annotated->valid() != flag ||
        annotated->errors().size() != outcome->errors().size()) {
        return "collecting annotations changes the outcome";
    }
    return {};
}

/** What a validator's compile returns: a schema, or why there is none. */
template <class Validator>
using compiled_of = decltype(std::declval<const Validator&>().compile(boost::json::value()));

/**
 Why one test's reports fail, or empty when they pass all the output checks.

 The test is validated collecting everything, and its basic, detailed and verbose reports are
 checked.
*/
template <class Schema, class Output>
std::string reports_of(const Schema& schema, const boost::json::value& data, bool flag,
                       const Output& output_schema) {
    const auto outcome = schema.validate(data, {.what = js::collect::everything});
    if (!outcome || outcome->valid() != flag) {
        return "collecting everything changes the outcome";
    }
    for (const auto format :
         {js::output_format::basic, js::output_format::detailed, js::output_format::verbose}) {
        const auto report = outcome->to_json(format);
        if (!report) {
            return std::string(output_format_name(format)) + " report could not be rendered";
        }
        if (auto why = report_problem(*report, format, flag, output_schema); !why.empty()) {
            return why;
        }
    }
    return {};
}

template <class Schema, class Output>
std::string check_test(const Schema& schema, const boost::json::object& test,
                       const Output* output_schema) {
    const auto& data = test.at("data");
    bool flag = false;
    if (const auto why = verdict_of(schema, data, flag); !why.empty()) {
        return std::string(why);
    }
    if (output_schema != nullptr) {
        if (const auto why = reports_of(schema, data, flag, *output_schema); !why.empty()) {
            return why;
        }
    }
    const bool expected = test.at("valid").as_bool();
    if (flag != expected) {
        return expected ? "expected valid" : "expected invalid";
    }
    return {};
}

/** The registry of a validator's traits. */
template <class Validator>
using registry_of = webcpp::json_schema::basic_registry<typename Validator::traits_type>;

/**
 Adds every document of the suite's remotes/ to `registry`, under the URIs its tests refer to.

 @return Whether there was one, and none was refused.
*/
template <class Registry>
bool add_remotes(Registry& registry, std::string_view root) {
    const std::filesystem::path base = std::filesystem::path(root) / "remotes";
    bool all = false;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(base)) {
        const std::filesystem::path& found = entry.path();
        if (!entry.is_regular_file() || found.extension() != ".json") {
            continue;
        }
        const std::string uri =
            "http://localhost:1234/" + found.lexically_relative(base).generic_string();
        if (const auto added = registry.add(uri, boost::json::parse(read_file(found))); !added) {
            std::cout << "remote refused: " << uri << '\n';
            return false;
        }
        all = true;
    }
    return all;
}

/** A schema emitted and compiled again, or why that did not give the schema it began with. */
template <class Validator>
struct round_trip_of {
    std::string why;
    std::optional<js::diagnostic> refused;
    std::optional<compiled_of<Validator>> reloaded;
};

/** The URI of the document that holds the components of what is emitted as OpenAPI 3.0. */
inline constexpr std::string_view components_uri = "urn:webcpp:components";

/** Points every `$ref` of `schema` to a component, `#/components/...`, into the document `uri`. */
inline void point_into(boost::json::value& schema, std::string_view uri) {
    std::vector<boost::json::value*> work{&schema};
    while (!work.empty()) {
        boost::json::value& value = *work.back();
        work.pop_back();
        if (auto* array = value.if_array()) {
            for (auto& item : *array) {
                work.push_back(&item);
            }
        }
        if (auto* object = value.if_object()) {
            for (auto& member : *object) {
                auto* text = member.value().if_string();
                if (member.key() == "$ref" && text != nullptr &&
                    text->starts_with("#/components/")) {
                    text->insert(0, uri);
                }
                work.push_back(&member.value());
            }
        }
    }
}

/**
 Compiles what was emitted as `target`, without the registry of `compile`: the text holds every
 document it refers to, and one that the emitter lost would be found there again.

 The components of OpenAPI 3.0 are given as a program gives them, in a whole document, which the
 references of the schema then point into.
*/
template <class Validator, class Options>
compiled_of<Validator> reload(const Validator& validator, js::emitted& out, js::dialect target,
                              Options compile) {
    std::remove_pointer_t<decltype(compile.registry)> registry;
    compile.default_dialect = target;
    compile.registry = nullptr;
    if (target == js::dialect::openapi3_0) {
        const boost::json::object document{
            {"openapi", "3.0.4"},
            {"info", {{"title", "components"}, {"version", "1"}}},
            {"paths", boost::json::object()},
            {"components", {{"schemas", out.components}}},
        };
        if (const auto added = registry.add(components_uri, document); !added) {
            return added.error();
        }
        point_into(out.schema, components_uri);
        compile.registry = &registry;
    }
    return validator.compile(out.schema, compile);
}

/**
 Emits `schema` as `target`, compiles the text with `compile` and compares the two graphs.

 @return The schema compiled again, and a reason when there is none or it is not equivalent.
*/
template <class Validator, class Schema, class Options>
round_trip_of<Validator> round_trip(const Validator& validator, const Schema& schema,
                                    js::dialect target, const Options& compile) {
    round_trip_of<Validator> result;
    auto out = js::emit(schema.ir(), target);
    if (!out) {
        result.refused = out.error();
        return result;
    }
    result.reloaded.emplace(reload(validator, *out, target, compile));
    if (!*result.reloaded) {
        result.why = "reload refused: " + std::string(result.reloaded->error().where) + " " +
                     std::string(result.reloaded->error().what);
    } else if (!js::ir::equivalent(schema.ir(), schema.ir().root(), (**result.reloaded).ir(),
                                   (**result.reloaded).ir().root())) {
        result.why = "not equivalent";
    }
    return result;
}

/** Whether the original and the schema compiled again agree on a test's verdict. */
template <class Schema>
bool same_verdict(const Schema& original, const Schema& again, const boost::json::value& data) {
    return original.is_valid(data) == again.is_valid(data);
}

template <class Validator>
void run_case(const Validator& validator, const run_options& options,
              registry_of<Validator>& registry, const std::string& file,
              const boost::json::object& c,
              const typename compiled_of<Validator>::value_type* output_schema, ledger& l) {
    typename Validator::compile_options compile;
    compile.registry = &registry;
    compile.default_dialect = options.default_dialect;
    compile.format_assertion = uses_format_assertion(file);
    compile.content_assertion = uses_content_assertion(options.dialect, file);
    const auto schema = validator.compile(c.at("schema"), compile);
    round_trip_of<Validator> again;
    if (options.round_trip && schema) {
        again = round_trip(validator, *schema, *options.round_trip, compile);
    }
    // The schema the tests run against: the one compiled again, when there is one.
    const auto* tested = schema ? &*schema : nullptr;
    if (again.reloaded && *again.reloaded) {
        tested = &**again.reloaded;
    }
    for (const auto& t : c.at("tests").as_array()) {
        const auto& test = t.as_object();
        const test_id id{
            .file = file,
            .case_description = boost::json::value_to<std::string>(c.at("description")),
            .test_description = boost::json::value_to<std::string>(test.at("description")),
        };
        if (!schema) {
            l.seen[id] = false;
            note_refusal(l, options, id, schema.error());
            continue;
        }
        if (again.refused) {
            l.seen[id] = false;
            note_refusal(l, options, id, *again.refused, "emit_refusal");
            continue;
        }
        std::string why = again.why;
        if (why.empty()) {
            why = check_test(*tested, test, output_schema);
        }
        if (why.empty() && tested != &*schema && !same_verdict(*schema, *tested, test.at("data"))) {
            why = "the verdict changed";
        }
        l.seen[id] = why.empty();
        if (why.empty()) {
            ++l.passed;
        } else {
            note_unexpected(l, options, id, why);
        }
    }
}

inline int report(const ledger& l, const run_options& options) {
    if (options.record) {
        if (l.unexpected != 0) {
            return 1;
        }
        std::cout << boost::json::serialize(l.recorded) << '\n';
        return 0;
    }
    int stale = 0;
    for (const auto& [id, refusal] : l.known) {
        const auto it = l.seen.find(id);
        if (it == l.seen.end() || it->second) {
            ++stale;
            print_id(std::cout,
                     it == l.seen.end() ? "listed, not found: " : "listed, passes: ", id);
            std::cout << '\n';
        }
    }
    std::cout << "suite " << options.dialect << ": " << l.passed << " passed, " << l.matched
              << " known failures, " << l.unexpected << " unexpected, " << stale << " stale\n";
    return l.unexpected == 0 && stale == 0 ? 0 : 1;
}

/** Reads the list of `options` into `l`, but in record mode, which writes it; false if it cannot.
 */
inline bool read_list(const run_options& options, ledger& l) {
    if (options.record) {
        return true;
    }
    boost::system::error_code parse_error;
    const auto list = boost::json::parse(read_file(options.known_failures), parse_error);
    auto known = !parse_error && list.is_array() ? read_known(list.as_array()) : std::nullopt;
    if (!known) {
        std::cerr << "invalid known-failure list: " << options.known_failures << '\n';
        return false;
    }
    l.known = std::move(*known);
    return true;
}

/**
 Runs every test of the dialect. In a normal run the listed refusals must match exactly.
 In record mode the runner writes the list only if every refusal matches an explicit rule.
*/
template <class Validator>
int run(const Validator& validator, const run_options& options) {
    ledger l;
    if (!read_list(options, l)) {
        return 1;
    }
    registry_of<Validator> registry;
    if (!add_remotes(registry, options.root)) {
        return 1;
    }
    // The official output schema, compiled once, when the reports are checked.
    const std::filesystem::path output_path = std::filesystem::path(options.root) / "output-tests" /
                                              options.dialect / "output-schema.json";
    const auto output_schema = validator.compile(
        options.output ? boost::json::parse(read_file(output_path)) : boost::json::value(true));
    if (!output_schema) {
        std::cout << "output schema refused: " << output_path << '\n';
        return 1;
    }
    const auto* checked = options.output ? &*output_schema : nullptr;
    for_each_case(options.root, options.dialect,
                  [&](const std::string& file, const boost::json::object& c) {
                      run_case(validator, options, registry, file, c, checked, l);
                  });
    return report(l, options);
}

/**
 Whether the member `key` of a draft 4 schema, whose value is `value`, is the Schema Object's and
 means the same there.

 Tip: a reference to another document is left out, since the suite's remotes are draft 4's own and
 hold `definitions`.
*/
inline bool schema_object_member(std::string_view key, const boost::json::value& value) {
    static constexpr auto names = std::to_array<std::string_view>({
        "title",         "multipleOf",
        "maximum",       "exclusiveMaximum",
        "minimum",       "exclusiveMinimum",
        "maxLength",     "minLength",
        "pattern",       "maxItems",
        "minItems",      "uniqueItems",
        "maxProperties", "minProperties",
        "required",      "enum",
        "allOf",         "oneOf",
        "anyOf",         "not",
        "properties",    "additionalProperties",
        "description",   "format",
        "default",
    });
    if (key == "type") {
        return value.is_string() && value.get_string() != "null";
    }
    if (key == "items") {
        return value.is_object();
    }
    if (key == "$ref") {
        return value.is_string() && value.get_string().starts_with('#');
    }
    return std::ranges::find(names, key) != names.end();
}

/** Adds to `work` the schemas the member `key` of a schema holds in `value`. */
inline void add_subschemas(std::string_view key, const boost::json::value& value,
                           std::vector<const boost::json::value*>& work) {
    if (key == "properties") {
        for (const auto& member : value.as_object()) {
            work.push_back(&member.value());
        }
    } else if (key == "allOf" || key == "anyOf" || key == "oneOf") {
        for (const auto& schema : value.as_array()) {
            work.push_back(&schema);
        }
    } else if (key == "items" || key == "not" ||
               (key == "additionalProperties" && value.is_object())) {
        work.push_back(&value);
    }
}

/** Whether a draft 4 schema is a Schema Object of OpenAPI 3.0 too, meaning the same. */
inline bool schema_object_only(const boost::json::value& schema) {
    std::vector<const boost::json::value*> work{&schema};
    while (!work.empty()) {
        const auto* object = work.back()->if_object();
        work.pop_back();
        if (object == nullptr) {
            return false;
        }
        for (const auto& member : *object) {
            if (!schema_object_member(member.key(), member.value())) {
                return false;
            }
            add_subschemas(member.key(), member.value(), work);
        }
    }
    return true;
}

/**
 Runs a case whose schema its meta-schema refuses: its `refused` is where, and any other outcome is
 a failure no list may hold.
*/
template <class Validator>
void run_refusal(const Validator& validator, const run_options& options, const std::string& file,
                 const boost::json::object& c, ledger& l) {
    typename Validator::compile_options compile;
    compile.default_dialect = js::dialect::openapi3_0;
    const auto schema = validator.compile(c.at("schema"), compile);
    const test_id id{
        .file = file,
        .case_description = boost::json::value_to<std::string>(c.at("description")),
        .test_description = "refused",
    };
    std::string why;
    if (schema) {
        why = "compiled";
    } else if (schema.error().code != js::errc::meta_schema_violation ||
               std::string_view(schema.error().where) != c.at("refused").as_string()) {
        why = "refused at " + std::string(schema.error().where) + ": " +
              schema.error().code.message();
    }
    l.seen[id] = why.empty();
    if (why.empty()) {
        ++l.passed;
    } else {
        note_unexpected(l, options, id, why);
    }
}

/**
 Runs OpenAPI 3.0, which has no suite: the required cases of draft 4 whose schemas are Schema
 Objects, then every case of the files of the directory `cases`, in the suite's form but for one
 with a `refused`, which @ref run_refusal reads.
*/
template <class Validator>
int run_openapi(const Validator& validator, const run_options& options, std::string_view cases) {
    ledger l;
    if (!read_list(options, l)) {
        return 1;
    }
    registry_of<Validator> registry;
    for_each_case(options.root, "draft4",
                  [&](const std::string& file, const boost::json::object& c) {
                      if (!file.starts_with("optional/") && schema_object_only(c.at("schema"))) {
                          run_case(validator, options, registry, "draft4/" + file, c, nullptr, l);
                      }
                  });
    const std::size_t borrowed = l.seen.size();
    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::directory_iterator(cases)) {
        files.push_back(entry.path());
    }
    std::ranges::sort(files);
    for (const auto& path : files) {
        const std::string file = "openapi/" + path.filename().generic_string();
        const boost::json::value all = boost::json::parse(read_file(path));
        for (const auto& each : all.as_array()) {
            const boost::json::object& c = each.as_object();
            if (c.contains("refused")) {
                run_refusal(validator, options, file, c, l);
            } else {
                run_case(validator, options, registry, file, c, nullptr, l);
            }
        }
    }
    if (borrowed == 0 || l.seen.size() == borrowed) {
        std::cerr << "no case of draft 4, or none of " << cases << '\n';
        return 1;
    }
    return report(l, options);
}

}  // namespace webcpp::test::suite

#endif  // WEBCPP_TEST_JSON_SCHEMA_SUITE_RUNNER_HPP
