// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_TEST_JSON_SCHEMA_SUITE_OUTPUT_HPP
#define WEBCPP_TEST_JSON_SCHEMA_SUITE_OUTPUT_HPP

#include <webcpp/json_schema/output/outcome.hpp>

#include <boost/json/value.hpp>

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace webcpp::test::suite {

namespace js = webcpp::json_schema;

inline constexpr std::array output_formats{
    js::output_format::flag,
    js::output_format::basic,
    js::output_format::detailed,
    js::output_format::verbose,
};

inline std::string_view output_format_name(js::output_format format) {
    switch (format) {
        case js::output_format::flag: return "flag";
        case js::output_format::basic: return "basic";
        case js::output_format::detailed: return "detailed";
        case js::output_format::verbose: return "verbose";
    }
    return "unknown";
}

inline std::optional<js::output_format> output_format_named(std::string_view name) {
    for (const auto format : output_formats) {
        if (name == output_format_name(format)) {
            return format;
        }
    }
    return std::nullopt;
}

namespace detail {

struct output_problem {
    std::string_view member{};
    std::string_view message{};
};

inline output_problem verdict_problem(const boost::json::object& unit,
                                      std::optional<bool> expected) {
    const auto* valid = unit.if_contains("valid");
    if (valid == nullptr || !valid->is_bool()) {
        return {.member = "valid", .message = "expected a Boolean"};
    }
    if (expected.has_value() && valid->get_bool() != *expected) {
        return {.member = "valid", .message = "does not match the expected verdict"};
    }
    return {};
}

inline std::string_view list_name(bool valid) {
    return valid ? "annotations" : "errors";
}

inline output_problem list_problem(const boost::json::object& unit, bool valid) {
    const auto other = list_name(!valid);
    if (unit.contains(other)) {
        return {.member = other, .message = "list disagrees with the unit's verdict"};
    }
    const auto name = list_name(valid);
    if (const auto* list = unit.if_contains(name); list != nullptr && !list->is_array()) {
        return {.member = name, .message = "expected an array"};
    }
    return {};
}

inline output_problem payload_problem(const boost::json::object& unit, bool valid, bool flat) {
    const auto* message = unit.if_contains("error");
    if (message != nullptr && (valid || !message->is_string())) {
        return {.member = "error", .message = "expected a string on a failing unit only"};
    }
    const bool annotated = unit.contains("annotation");
    if (annotated && !valid) {
        return {.member = "annotation", .message = "expected an annotation on a passing unit only"};
    }
    const auto name = list_name(valid);
    const auto* children = unit.if_contains(name);
    if (flat && children != nullptr) {
        return {.member = name, .message = "basic output units must be flat"};
    }
    if (flat && valid && !annotated) {
        return {.member = "annotation", .message = "missing annotation"};
    }
    if (!valid && message == nullptr && (children == nullptr || children->get_array().empty())) {
        return {.member = "error", .message = "expected an error or a nonempty errors array"};
    }
    return {};
}

inline output_problem unit_problem(const boost::json::value& value, std::optional<bool> expected,
                                   bool flat) {
    const auto* unit = value.if_object();
    if (unit == nullptr) {
        return {.message = "expected an output unit object"};
    }
    if (const auto why = verdict_problem(*unit, expected); !why.message.empty()) {
        return why;
    }
    for (const auto* field : {"keywordLocation", "absoluteKeywordLocation", "instanceLocation"}) {
        if (const auto* location = unit->if_contains(field);
            location == nullptr || !location->is_string()) {
            return {.member = field, .message = "expected a location string"};
        }
    }
    const bool valid = unit->at("valid").get_bool();
    if (const auto why = list_problem(*unit, valid); !why.message.empty()) {
        return why;
    }
    return payload_problem(*unit, valid, flat);
}

struct pending_unit {
    const boost::json::value* value;
    std::string path;
};

inline void queue_children(std::vector<pending_unit>& pending, const boost::json::object& unit,
                           std::string_view path) {
    const auto name = list_name(unit.at("valid").get_bool());
    if (const auto* children = unit.if_contains(name)) {
        const auto& array = children->get_array();
        const std::string prefix = std::string(path) + "/" + std::string(name) + "/";
        for (std::size_t i = array.size(); i != 0; --i) {
            pending.push_back({.value = &array[i - 1], .path = prefix + std::to_string(i - 1)});
        }
    }
}

inline std::string describe_problem(std::string path, output_problem why) {
    if (!why.member.empty()) {
        path += '/';
        path += why.member;
    }
    // Quote the pointer so an empty string identifies the root.
    return "at \"" + path + "\": " + std::string(why.message);
}

inline output_problem envelope_problem(const boost::json::object& root, bool valid) {
    if (const auto why = list_problem(root, valid); !why.message.empty()) {
        return why;
    }
    const auto* list = root.if_contains(list_name(valid));
    if (!valid && (list == nullptr || list->get_array().empty())) {
        return {.member = "errors", .message = "expected a nonempty errors array"};
    }
    if (root.size() != (list == nullptr ? 1U : 2U)) {
        return {.message = "expected only the verdict and its output list"};
    }
    return {};
}

}  // namespace detail

/** Check the requested format before applying the official schema's permissive flag branch. */
inline std::string report_shape_problem(const boost::json::value& report, js::output_format format,
                                        bool valid) {
    const auto* root = report.if_object();
    if (root == nullptr) {
        return detail::describe_problem({}, {.message = "expected a report object"});
    }
    if (const auto why = detail::verdict_problem(*root, valid); !why.message.empty()) {
        return detail::describe_problem({}, why);
    }
    if (format == js::output_format::flag) {
        return root->size() == 1
                   ? std::string()
                   : detail::describe_problem({}, {.message = "expected only the verdict"});
    }

    // Detailed output uses the basic envelope on a successful validation.
    const bool flat =
        format == js::output_format::basic || (format == js::output_format::detailed && valid);
    std::vector<detail::pending_unit> pending;
    if (flat) {
        if (const auto why = detail::envelope_problem(*root, valid); !why.message.empty()) {
            return detail::describe_problem({}, why);
        }
        detail::queue_children(pending, *root, {});
    } else {
        pending.push_back({.value = &report, .path = {}});
    }
    // Verbose units can pass or fail independently of their parent.
    const auto expected =
        format == js::output_format::verbose ? std::nullopt : std::optional(valid);
    while (!pending.empty()) {
        auto unit = std::move(pending.back());
        pending.pop_back();
        if (const auto why = detail::unit_problem(*unit.value, expected, flat);
            !why.message.empty()) {
            return detail::describe_problem(std::move(unit.path), why);
        }
        if (!flat) {
            detail::queue_children(pending, unit.value->get_object(), unit.path);
        }
    }
    return {};
}

/** Return the format and reason for a rejected report, or an empty string when it passes. */
template <class Output>
std::string report_problem(const boost::json::value& report, js::output_format format, bool valid,
                           const Output& output_schema) {
    if (const auto why = report_shape_problem(report, format, valid); !why.empty()) {
        return std::string(output_format_name(format)) + " report " + why;
    }
    if (!output_schema.is_valid(report)) {
        return std::string(output_format_name(format)) + " report fails the output schema";
    }
    return {};
}

}  // namespace webcpp::test::suite

#endif  // WEBCPP_TEST_JSON_SCHEMA_SUITE_OUTPUT_HPP
