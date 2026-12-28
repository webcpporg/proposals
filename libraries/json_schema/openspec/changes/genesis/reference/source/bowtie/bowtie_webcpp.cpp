// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// json_schema's harness for Bowtie (README.md): reads the commands of its protocol, IHOP version 1,
// a line of JSON each, from standard input, and writes each answer as a line to standard output.

#include <webcpp/json_schema.hpp>

#include <boost/json.hpp>

#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace js = webcpp::json_schema;

namespace {

boost::json::object implementation() {
    boost::json::array dialects;
    for (const js::dialect d : {
             js::dialect::draft2020_12,
             js::dialect::draft2019_09,
             js::dialect::draft7,
             js::dialect::draft6,
             js::dialect::draft4,
         }) {
        dialects.emplace_back(js::uri_of(d));
    }
    return {
        {"name", "webcpp-json-schema"},
        {"language", "c++"},
        {"homepage", "https://webcpporg.github.io/webcpp/libs/json_schema/"},
        {"issues", "https://github.com/webcpporg/json_schema/issues"},
        {"source", "https://github.com/webcpporg/json_schema"},
        {"dialects", std::move(dialects)},
    };
}

// What the library refused, and where, when it says; the answer to a test it has no verdict for.
boost::json::object errored(const js::diagnostic& refused) {
    std::string message = refused.code.message();
    if (!refused.what.empty()) {
        message.append(": ").append(std::string_view(refused.what));
    }
    if (!refused.where.empty()) {
        message.append(", at ").append(std::string_view(refused.where));
    }
    return {{"errored", true}, {"context", {{"message", message}}}};
}

// The answer to a case the library refused.
boost::json::object errored(const boost::json::value& seq, const js::diagnostic& refused) {
    boost::json::object answer{{"seq", seq}};
    const boost::json::object said = errored(refused);
    answer.insert(said.begin(), said.end());
    return answer;
}

boost::json::object annotated(const js::schema& schema, const boost::json::value& instance) {
    const auto outcome = schema.validate(instance, {.what = js::collect::errors_and_annotations});
    if (!outcome) {
        return errored(outcome.error());
    }
    boost::json::array annotations;
    for (const js::annotation& a : outcome->annotations()) {
        annotations.push_back({
            {"keyword", a.keyword()},
            {"instanceLocation", a.instance_location()},
            {"absoluteKeywordLocation", a.absolute_keyword_location()},
            {"annotation", a.value()},
        });
    }
    return {{"valid", outcome->valid()}, {"annotations", std::move(annotations)}};
}

boost::json::object run(const js::validator& validator, std::optional<js::dialect> dialect,
                        const boost::json::object& command) {
    const boost::json::value& seq = command.at("seq");
    const boost::json::object& c = command.at("case").as_object();
    js::registry registry;
    if (const auto* documents = c.if_contains("registry")) {
        for (const auto& [uri, document] : documents->as_object()) {
            if (const auto added = registry.add(uri, document); !added) {
                return errored(seq, added.error());
            }
        }
    }
    const auto schema =
        validator.compile(c.at("schema"), {.registry = &registry, .default_dialect = dialect});
    if (!schema) {
        return errored(seq, schema.error());
    }
    const bool annotate = command.at("output") == "annotations";
    boost::json::array results;
    for (const auto& test : c.at("tests").as_array()) {
        const boost::json::value& instance = test.at("instance");
        results.push_back(annotate ? annotated(*schema, instance)
                                   : boost::json::object{{"valid", schema->is_valid(instance)}});
    }
    return {{"seq", seq}, {"results", std::move(results)}};
}

}  // namespace

int main() {
    // tag::harness[]
    const js::validator validator;
    std::optional<js::dialect> dialect;
    std::string line;
    while (std::getline(std::cin, line)) {
        const boost::json::value command = boost::json::parse(line);
        const std::string_view cmd = command.at("cmd").as_string();
        boost::json::object answer;
        if (cmd == "start") {
            answer = {{"version", 1}, {"implementation", implementation()}};
        } else if (cmd == "dialect") {
            dialect = js::dialect_of_uri(command.at("dialect").as_string());
            answer = {{"ok", dialect.has_value()}};
        } else if (cmd == "run") {
            answer = run(validator, dialect, command.as_object());
        } else {
            break;  // stop, which is not answered
        }
        // Bowtie waits for each line before it sends the next.
        std::cout << boost::json::serialize(answer) << '\n' << std::flush;
    }
    // end::harness[]
}
