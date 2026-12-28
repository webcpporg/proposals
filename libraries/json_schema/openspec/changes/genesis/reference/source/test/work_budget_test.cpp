// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The work of a validation is bounded: schemas that double it at each step, a meta-schema that
// does, long arrays and slow patterns end at the budget, with an error of kind `work_limit`, and
// `is_valid` and `validate` agree at every budget.

#include <webcpp/json_schema.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/json/array.hpp>
#include <boost/json/object.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/value.hpp>
#include <boost/system/result.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <variant>

namespace js = webcpp::json_schema;

namespace {

const js::validator validator;

/** A schema of `n` definitions, each `keyword` of the one before, twice: 2^n ways to `leaf`. */
std::string doubling(int n, std::string_view leaf, std::string_view keyword) {
    std::string text = R"("$ref":"#/$defs/d)" + std::to_string(n) + R"(","$defs":{"d0":)";
    text += leaf;
    for (int i = 1; i <= n; ++i) {
        const std::string before = R"({"$ref":"#/$defs/d)" + std::to_string(i - 1) + "\"}";
        text += ",\"d" + std::to_string(i) + "\":{\"";
        text += keyword;
        text += "\":[";
        text += before;
        text += ',';
        text += before;
        text += "]}";
    }
    return text + "}";
}

js::schema compiled(std::string_view text) {
    auto made = validator.compile(boost::json::parse(text));
    if (!BOOST_TEST(made.has_value())) {
        std::cerr << "  refused: " << text.substr(0, 200) << '\n';
    }
    return *std::move(made);
}

/** `outcome` is invalid for one error, that of the budget `budget`, at the instance's root. */
void is_the_limit(const js::outcome& outcome, std::uint64_t budget) {
    BOOST_TEST(!outcome.valid());
    if (!BOOST_TEST_EQ(outcome.errors().size(), 1U)) {
        return;
    }
    const js::error& e = outcome.errors()[0];
    BOOST_TEST(e.kind() == js::error_kind::work_limit);
    BOOST_TEST_EQ(e.keyword(), "");
    BOOST_TEST_EQ(e.instance_location(), "");
    BOOST_TEST_EQ(e.keyword_location(), "");
    const auto* const steps = std::get_if<std::uint64_t>(&e.details().value);
    BOOST_TEST(steps != nullptr && *steps == budget);
    BOOST_TEST_EQ(
        std::string_view(outcome.message(e)),
        "The validation needs more work than its limit of " + std::to_string(budget) + " steps.");
}

/** By default too, a schema of 3 KB does not hold the program; the error has the whole limit. */
void a_schema_that_doubles_ends_by_default() {
    const auto schema = compiled("{" + doubling(60, R"({"type":"array"})", "allOf") + "}");
    const boost::json::value four_values = {1, 2, 3};
    BOOST_TEST(!schema.is_valid(four_values));
    is_the_limit(*schema.validate(four_values), 10'000'000 + (4 * 64));
}

void a_schema_that_doubles_ends_at_its_budget() {
    constexpr std::uint64_t budget = 50'000;
    const boost::json::value instance = 1;
    for (const std::string_view keyword : {"allOf", "anyOf", "oneOf"}) {
        for (const std::string_view leaf : {R"({"type":"integer"})", R"({"type":"string"})"}) {
            const auto schema = compiled("{" + doubling(60, leaf, keyword) + "}");
            const js::validate_options options{.work_budget = budget};
            const auto outcome = schema.validate(instance, options);
            BOOST_TEST_EQ(outcome->valid(), schema.is_valid(instance, options));
            if (!outcome->valid()) {
                is_the_limit(*outcome, budget);
            }
        }
    }
}

void a_reference_to_itself_twice_a_level_ends() {
    const auto schema = compiled(R"({"items": {"allOf": [{"$ref": "#"}, {"$ref": "#"}]}})");
    boost::json::value deep = 1;
    for (int i = 0; i < 100; ++i) {
        deep = boost::json::array{std::move(deep)};
    }
    const js::validate_options options{.work_budget = 50'000};
    BOOST_TEST(!schema.is_valid(deep, options));
    is_the_limit(*schema.validate(deep, options), 50'000);
}

/** A meta-schema of the program's checks a schema with a budget as well. */
void a_meta_schema_that_doubles_ends_the_compile() {
    js::registry registry;
    const std::string meta =
        R"({"$schema":"https://json-schema.org/draft/2020-12/schema","$id":"https://e.com/meta",)" +
        doubling(60, R"({"type":["object","boolean"]})", "allOf") + "}";
    BOOST_TEST(registry.add("https://e.com/meta", boost::json::parse(meta)).has_value());
    const auto schema = boost::json::parse(R"({"$schema":"https://e.com/meta","type":"integer"})");
    const auto refused = validator.compile(
        schema, js::compile_options{.registry = &registry, .work_budget = 50'000});
    if (BOOST_TEST(refused.has_error())) {
        const js::diagnostic why = refused.error();
        BOOST_TEST(why.code == js::errc::work_limit);
        BOOST_TEST_EQ(std::string_view(why.where), "");
        BOOST_TEST_EQ(std::string_view(why.what), "https://e.com/meta");
    }
    BOOST_TEST(
        validator
            .compile(schema, js::compile_options{.registry = &registry, .validate_schema = false})
            .has_value());
}

/** The options' budget is the check's: one too small for what the default suffices for. */
void a_compile_takes_the_budget_of_its_options() {
    js::registry registry;
    const std::string meta =
        R"({"$schema":"https://json-schema.org/draft/2020-12/schema","$id":"https://e.com/meta",)" +
        doubling(12, R"({"type":["object","boolean"]})", "allOf") + "}";
    BOOST_TEST(registry.add("https://e.com/meta", boost::json::parse(meta)).has_value());
    const auto schema = boost::json::parse(R"({"$schema":"https://e.com/meta","type":"integer"})");
    BOOST_TEST(validator.compile(schema, js::compile_options{.registry = &registry}).has_value());
    const auto refused =
        validator.compile(schema, js::compile_options{.registry = &registry, .work_budget = 5'000});
    BOOST_TEST(refused.has_error() && refused.error().code == js::errc::work_limit);
}

/** The steps are counted inside a step too: of a search, a comparison and a long loop. */
void what_one_instruction_does_counts() {
    boost::json::array numbers;
    boost::json::object members;
    for (int i = 0; i < 3000; ++i) {
        numbers.push_back(i);
        members.emplace("k" + std::to_string(i), i);
    }
    const boost::json::array texts(20, boost::json::string(200, 'a'));
    const boost::json::array long_texts(20, boost::json::string(2000, 'a'));
    const js::validate_options little{.work_budget = 2'000};
    const js::validate_options enough{.work_budget = 100'000'000};

    struct row {
        std::string_view schema;
        const boost::json::value instance;
    };

    const auto rows = std::to_array<row>({
        {.schema = R"({"uniqueItems": true})", .instance = numbers},
        {.schema = R"({"items": {"not": {"pattern": "a*a*a*b"}}})", .instance = texts},
        // a search that ends at once, of a text that is read whole to see that it is UTF-8
        {.schema = R"({"items": {"pattern": "a"}})", .instance = long_texts},
        {.schema = R"({"patternProperties": {"x$": false}})", .instance = members},
        {
            .schema = R"({"unevaluatedProperties": false, "properties": {"a": true},
                       "patternProperties": {"k": true}})",
            .instance = members,
        },
    });
    for (const row& r : rows) {
        const auto schema = compiled(r.schema);
        BOOST_TEST(!schema.is_valid(r.instance, little));
        is_the_limit(*schema.validate(r.instance, little), 2'000);
        if (!BOOST_TEST(schema.is_valid(r.instance, enough))) {
            std::cerr << "  " << r.schema << '\n';
        }
        BOOST_TEST(schema.validate(r.instance, enough)->valid());
    }
}

/** The object of one member, `name`. */
boost::json::object named(std::string_view name) {
    boost::json::object o;
    o[name] = 1;
    return o;
}

/**
 What a comparison, a hash or a copy reads counts wherever it is read: the bytes of members' names,
 which may be most of an instance, and what comparing two large values looks at before it finds
 where they differ.
*/
void names_and_what_is_compared_count() {
    const std::string name(200'000, 'k');
    boost::json::array one_of_nine = {1, 2, 3, 4, 5, 6, 7, 8, named(name)};
    boost::json::array zeros(30'000, 0);
    boost::json::array and_one = zeros;
    and_one.back() = 1;
    boost::json::object members;
    for (int i = 0; i < 3000; ++i) {
        members["k" + std::to_string(i)] = i;
    }
    boost::json::object with_x = members;
    with_x["x"] = 1;
    boost::json::object with_y = members;
    with_y["y"] = 1;
    boost::json::array objects;
    for (int i = 0; i < 9; ++i) {
        objects.push_back(named(std::string(20'000, 'k') + std::to_string(i)));
    }

    struct row {
        std::string_view what;
        boost::json::value schema;
        boost::json::value instance;
    };

    const auto rows = std::to_array<row>({
        {"a name in a const", {{"const", named(name)}}, named(name)},
        {"a name in two items", {{"uniqueItems", true}}, {named(name), named(name + "k"), 1}},
        {"names in nine items, hashed", {{"uniqueItems", true}}, objects},
        {"a name in a hashed enum", {{"enum", one_of_nine}}, named(name)},
        {"a name read by propertyNames", {{"propertyNames", {{"type", "string"}}}}, named(name)},
        {
            "a name whose schema fails",
            {{"not", {{"properties", {{name, false}}}}}},
            named(name),
        },
        {"items before the one that differs", {{"not", {{"const", and_one}}}}, zeros},
        {"names before the one that is missing", {{"not", {{"const", with_x}}}}, with_y},
    });
    for (const row& r : rows) {
        const auto schema = validator.compile(r.schema);
        BOOST_TEST(schema.has_value());
        bool counted = BOOST_TEST(!schema->is_valid(r.instance, {.work_budget = 2'000}));
        const auto outcome = schema->validate(r.instance, {.work_budget = 2'000});
        counted = BOOST_TEST_EQ(outcome->errors().size(), 1U) && counted;
        counted = counted && BOOST_TEST(outcome->errors()[0].kind() == js::error_kind::work_limit);
        if (!counted || !BOOST_TEST(schema->is_valid(r.instance))) {
            std::cerr << "  " << r.what << '\n';
        }
    }
}

/** The names an error lists are copied into the outcome, and count as the rest of a record does. */
void the_names_of_an_error_count() {
    const std::string name(200'000, 'k');
    const auto steps = [](const boost::json::value& schema) {
        const auto outcome = validator.compile(schema)->validate(boost::json::object());
        BOOST_TEST_EQ(outcome->errors().size(), 1U);
        return outcome->state().steps;
    };
    const std::uint64_t looked_for = 2 * (name.size() / 64);  // to know, and to say which
    BOOST_TEST_GT(steps({{"required", {name}}}), looked_for + (name.size() / 16));
    BOOST_TEST_LT(steps({{"required", {"k"}}}), 200U);
}

/** The pattern of `n` groups, each with a name: its reader looks each one up among all before it.
 */
std::string named_groups(int n) {
    std::string pattern;
    for (int i = 0; i < n; ++i) {
        pattern += "(?<g" + std::to_string(i) + ">a)";
    }
    return pattern;
}

/** A check that its format says is long is not begun without the steps for it. */
void a_format_counts_what_it_says() {
    static int calls = 0;
    calls = 0;
    const auto check = [](std::string_view) noexcept {
        ++calls;
        return true;
    };
    const auto work = [](std::string_view s) noexcept { return std::uint64_t{1000} * s.size(); };
    const auto formats = std::to_array<js::format_entry>({
        {.name = "slow", .check = check, .work = work},
        {
            .name = "regex",
            .check = js::default_formats().back().check,
            .work = js::default_formats().back().work,
        },
    });
    const js::compile_options options{.format_assertion = true, .formats = formats};
    const auto slow = validator.compile(boost::json::parse(R"({"format": "slow"})"), options);
    BOOST_TEST(slow->is_valid("abc", {.work_budget = 4'000}));
    BOOST_TEST_EQ(calls, 1);
    BOOST_TEST(!slow->is_valid("abc", {.work_budget = 2'000}));
    is_the_limit(*slow->validate("abc", {.work_budget = 2'000}), 2'000);
    BOOST_TEST_EQ(calls, 1);

    const auto regex = validator.compile(boost::json::parse(R"({"format": "regex"})"), options);
    BOOST_TEST(regex->is_valid(boost::json::string(named_groups(50))));
    BOOST_TEST(!regex->is_valid(boost::json::string(named_groups(5000))));
}

/** A user keyword that says it is long is not asked without the steps for it, nor weighed for a
    value of another type. */
void a_user_keyword_counts_what_it_says() {
    static int calls = 0;
    calls = 0;
    const auto check = [](const boost::json::value&) { return boost::system::result<void>(); };
    const auto validate = [](const js::user_call&) -> boost::system::result<bool> {
        ++calls;
        return true;
    };
    const auto work = [](const js::user_call& call) noexcept {
        const boost::json::string* const text = call.instance.if_string();
        const std::int64_t* const each = call.value.if_int64();
        return text != nullptr && each != nullptr ? static_cast<std::uint64_t>(*each) * text->size()
                                                  : std::numeric_limits<std::uint64_t>::max();
    };
    const auto keywords = std::to_array<js::basic_user_keyword<js::default_traits>>({
        {
            .name = "slow",
            .check = check,
            .validate = validate,
            .work = work,
            .applies_to = js::ir::type_set{js::ir::type_set::string},
        },
        {.name = "silent", .check = check, .validate = validate},
    });
    const auto vocabularies = std::to_array<js::basic_vocabulary<js::default_traits>>(
        {{.uri = "https://example.com/slow", .keywords = keywords}});
    const js::compile_options options{.vocabularies = vocabularies};
    const auto slow = validator.compile(boost::json::parse(R"({"slow": 1000})"), options);
    BOOST_TEST(slow->is_valid("abc", {.work_budget = 4'000}));
    BOOST_TEST_EQ(calls, 1);
    BOOST_TEST(!slow->is_valid("abc", {.work_budget = 2'000}));
    is_the_limit(*slow->validate("abc", {.work_budget = 2'000}), 2'000);
    BOOST_TEST_EQ(calls, 1);
    BOOST_TEST(slow->is_valid(7, {.work_budget = 2'000}));
    BOOST_TEST_EQ(calls, 1);

    const auto silent = validator.compile(boost::json::parse(R"({"silent": 1000})"), options);
    BOOST_TEST(silent->is_valid("abc", {.work_budget = 10}));
    BOOST_TEST_EQ(calls, 2);
}

/** The most steps a function can say end the validation: the count never starts again from 0. */
void the_most_steps_do_not_wrap() {
    static int calls = 0;
    calls = 0;
    constexpr std::uint64_t most = std::numeric_limits<std::uint64_t>::max();
    const auto schema = boost::json::parse(R"({"items": {"format": "endless", "endless": true}})");
    const boost::json::value instance = {"a", "b", "c"};

    const auto passes = [](std::string_view) noexcept {
        ++calls;
        return true;
    };
    const auto of_text = [](std::string_view) noexcept { return most; };
    const auto formats =
        std::to_array<js::format_entry>({{.name = "endless", .check = passes, .work = of_text}});
    const auto format = validator.compile(schema, {.format_assertion = true, .formats = formats});

    const auto check = [](const boost::json::value&) { return boost::system::result<void>(); };
    const auto validate = [](const js::user_call&) -> boost::system::result<bool> {
        ++calls;
        return true;
    };
    const auto of_call = [](const js::user_call&) noexcept { return most; };
    const auto keywords = std::to_array<js::basic_user_keyword<js::default_traits>>(
        {{.name = "endless", .check = check, .validate = validate, .work = of_call}});
    const auto vocabularies = std::to_array<js::basic_vocabulary<js::default_traits>>(
        {{.uri = "https://example.com/endless", .keywords = keywords}});
    const auto keyword = validator.compile(schema, {.vocabularies = vocabularies});

    for (const auto* const compiled : {&format, &keyword}) {
        if (!BOOST_TEST(compiled->has_value())) {
            continue;
        }
        BOOST_TEST(!(*compiled)->is_valid(instance, {.work_budget = 1'000}));
        is_the_limit(*(*compiled)->validate(instance, {.work_budget = 1'000}), 1'000);
    }
    BOOST_TEST_EQ(calls, 0);

    // Eight answers are more than any budget, the largest too, which counts as 2^63.
    const boost::json::value eight = {"a", "b", "c", "d", "e", "f", "g", "h"};
    for (const std::uint64_t budget : {std::uint64_t{1} << 62U, std::uint64_t{1} << 63U, most}) {
        for (const auto* const compiled : {&format, &keyword}) {
            calls = 0;
            BOOST_TEST(!(*compiled)->is_valid(eight, {.work_budget = budget}));
            BOOST_TEST_LT(calls, 4);
            is_the_limit(*(*compiled)->validate(eight, {.work_budget = budget}),
                         std::min(budget, std::uint64_t{1} << 63U));
        }
    }
}

/** As the format, a schema's patterns are not read past a budget. */
void a_pattern_counts_its_names() {
    const auto compile = [](int groups) {
        return validator.compile({{"properties", {{"a/b", {{"pattern", named_groups(groups)}}}}}});
    };
    BOOST_TEST(compile(50).has_value());
    const auto refused = compile(5000);
    if (BOOST_TEST(refused.has_error())) {
        const js::diagnostic why = refused.error();
        BOOST_TEST(why.code == js::errc::work_limit);
        BOOST_TEST_EQ(std::string_view(why.where), "/properties/a~1b/pattern");
    }
}

template <class Policy>
struct traits_of : js::default_traits {
    using regex_policy = Policy;
};

/** What a compile of `pattern` within 100,000 steps says: "compiled", or its code and its place. */
template <class Policy>
std::string compile_within(std::string_view pattern) {
    static const js::basic_validator<traits_of<Policy>, js::draft2020_12> with_policy;
    js::basic_compile_options<traits_of<Policy>> options;
    options.work_budget = 100'000;
    options.accept_dangerous_regex = js::regex_danger::unbounded | js::regex_danger::unsynchronised;
    const auto compiled =
        with_policy.compile({{"properties", {{"a/b", {{"pattern", pattern}}}}}}, options);
    if (compiled) {
        return "compiled";
    }
    const js::diagnostic why = compiled.error();
    return std::to_string(why.code.value()) + " " + std::string(why.where);
}

/** A compile counts what its backend does for a pattern: a range under `i` asks for the case
   foldings of its members, ten thousand for a wide one of a few bytes, once a class, whatever its
   ranges; and it says so with any policy. */
template <class Policy>
void a_pattern_counts_its_compile() {
    const std::string limited = std::to_string(static_cast<int>(js::errc::work_limit));
    std::string classes;
    std::string ranges;
    for (int i = 0; i < 100; ++i) {
        classes += "[!-\u{10FFFF}]";
        ranges += "!-\u{10FFFF}";
    }
    BOOST_TEST_EQ(compile_within<Policy>("(?i:[!-\u{10FFFF}])"), "compiled");
    BOOST_TEST_EQ(compile_within<Policy>(classes), "compiled");  // no i: nothing to fold
    BOOST_TEST_EQ(compile_within<Policy>("(?i:[" + ranges + "])"), "compiled");
    BOOST_TEST_EQ(compile_within<Policy>("(?i:" + classes + ")"),
                  limited + " /properties/a~1b/pattern");
    // Boost makes a table for each alternative and each repeat.
    const auto times = [](int n, std::string_view unit) {
        std::string text = "(?i:";
        for (int i = 0; i < n; ++i) {
            text += unit;
        }
        return text + ")";
    };
    for (const std::string_view unit : {"a|", "a*", "a{2,3}"}) {
        BOOST_TEST_EQ(compile_within<Policy>(times(500, unit)), "compiled");
        BOOST_TEST_EQ(compile_within<Policy>(times(5'000, unit)),
                      limited + " /properties/a~1b/pattern");
    }
    // A pattern that is none is that, whatever it would have taken.
    const std::string invalid = std::to_string(static_cast<int>(js::errc::invalid_regex));
    BOOST_TEST_EQ(compile_within<Policy>("(?i:" + classes), invalid + " /properties/a~1b/pattern");
}

/** What the emitter does for a pattern ends with its steps, not with the pattern. */
void the_emitter_stops_at_its_steps() {
    namespace e = webcpp::lexical::ecma262;
    std::string pattern = "(?i:";
    for (int i = 0; i < 1'000; ++i) {
        pattern += "[!-\u{10FFFF}]";
    }
    pattern += ")";
    using allocator = std::allocator<std::byte>;
    js::boost_regex::emitter<allocator> written(pattern, allocator());
    written.end_after(10'000);
    std::array<e::group_facts, 1> scratch{};
    BOOST_TEST(e::walk(pattern, written, scratch).verdict == e::verdict::valid);
    BOOST_TEST_GT(written.work(), 10'000U);
    BOOST_TEST_LT(written.work(), 40'000U);  // all of it is above two millions
}

/** Whether `validate` gave an outcome, checked against the verdict; `all` annotations are whole. */
bool outcome_agrees(const js::schema& schema, const boost::json::value& instance,
                    const js::validate_options& options, bool valid, std::size_t all) {
    const bool annotates = valid && options.what == js::collect::everything;
    const auto outcome = schema.validate(instance, options);
    if (outcome.has_error()) {
        BOOST_TEST(annotates);
        BOOST_TEST(outcome.error().code == js::errc::work_limit);
        return false;
    }
    BOOST_TEST_EQ(outcome->valid(), valid);
    BOOST_TEST_EQ(outcome->annotations().size(), annotates ? all : 0U);
    if (!valid) {
        is_the_limit(*outcome, options.work_budget);
    }
    return true;
}

/** At any budget the two agree, what passes at one passes at each larger one, and a refusal says
    that it is the budget's. Annotations that it does not suffice for are an error, never missing
    without a word. */
void both_modes_agree_at_every_budget() {
    const auto schema = compiled(R"({
        "anyOf": [{"type": "object"}, {"items": {"type": "integer"}}],
        "properties": {"a": {"enum": [1, 2, 3, 4, 5, 6, 7, 8, 9, 10]}, "b": {"title": "B"}},
        "unevaluatedProperties": false
    })");
    const auto instance = boost::json::parse(R"({"a": 7, "b": [1, 2, 3]})");
    const auto annotations = schema.validate(instance, {.what = js::collect::everything});
    const std::size_t all = annotations->annotations().size();
    BOOST_TEST(all != 0);
    std::size_t lost = 0;
    bool passed = false;
    for (std::uint64_t budget = 1; budget < 1000; ++budget) {
        for (const js::collect what : {js::collect::errors, js::collect::everything}) {
            const js::validate_options options{.what = what, .work_budget = budget};
            const bool valid = schema.is_valid(instance, options);
            BOOST_TEST(valid || !passed);
            passed = passed || valid;
            lost += outcome_agrees(schema, instance, options, valid, all) ? 0U : 1U;
        }
    }
    BOOST_TEST(passed);
    BOOST_TEST(lost != 0);
}

/** An outcome that ran out of work is written in every format as any other. */
void every_format_writes_the_limit() {
    const auto schema = compiled("{" + doubling(40, R"({"type":"integer"})", "allOf") + "}");
    const js::validate_options options{.what = js::collect::everything, .work_budget = 5'000};
    const auto outcome = schema.validate(1, options);
    for (const auto format : {
             js::output_format::flag,
             js::output_format::basic,
             js::output_format::detailed,
             js::output_format::verbose,
         }) {
        const auto json = outcome->to_json(format);
        if (BOOST_TEST(json.has_value())) {
            BOOST_TEST(!json->at("valid").as_bool());
        }
    }
}

/** Without a budget of the program's, a large instance raises its own. */
void the_default_grows_with_the_instance() {
    std::pmr::monotonic_buffer_resource scratch;
    const auto weight = [&](std::string_view text) {
        return js::detail::weight_of(boost::json::parse(text), scratch);
    };
    BOOST_TEST_EQ(weight("1"), 1U);
    BOOST_TEST_EQ(weight("[1, [2, 3], {}]"), 6U);
    BOOST_TEST_EQ(weight(R"({"a": {"b": null}})"), 3U);
    BOOST_TEST_EQ(js::detail::weight_of(boost::json::string(640, 'a'), scratch), 11U);
    BOOST_TEST_EQ(js::detail::weight_of({{std::string(640, 'k'), 1}}, scratch), 12U);
    boost::json::value deep = 1;
    for (int i = 0; i < 1000; ++i) {
        deep = boost::json::array{std::move(deep), 2};
    }
    BOOST_TEST_EQ(js::detail::weight_of(deep, scratch), 2001U);
}

}  // namespace

int main() {
    a_schema_that_doubles_ends_by_default();
    a_schema_that_doubles_ends_at_its_budget();
    a_reference_to_itself_twice_a_level_ends();
    a_meta_schema_that_doubles_ends_the_compile();
    a_compile_takes_the_budget_of_its_options();
    what_one_instruction_does_counts();
    names_and_what_is_compared_count();
    the_names_of_an_error_count();
    a_format_counts_what_it_says();
    a_user_keyword_counts_what_it_says();
    the_most_steps_do_not_wrap();
    a_pattern_counts_its_names();
    a_pattern_counts_its_compile<js::boost_regex>();
    a_pattern_counts_its_compile<js::serialised<js::boost_regex>>();
    a_pattern_counts_its_compile<js::pool<js::boost_regex, 2>>();
    a_pattern_counts_its_compile<js::per_thread_copy<js::boost_regex>>();
    the_emitter_stops_at_its_steps();
    both_modes_agree_at_every_budget();
    every_format_writes_the_limit();
    the_default_grows_with_the_instance();
    std::cout << "work budget checks done\n";
    return boost::report_errors();
}
