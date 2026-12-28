// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Hostile input as values, never a crash (spec 16.5, the deep-input ruling, the reviewer's
// reproductions): text nested deeper than the parser's bound, a schema nested past the compile's,
// instances nested 100,000 levels, runaway or deeply nested patterns, and items chosen for their
// hashes. Every deep value is
// built in code, never parsed from text deeper than the bound.

#include <webcpp/json_schema.hpp>
#include <webcpp/json_schema/detail/json/hash.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/json.hpp>

#include <cstddef>
#include <cstdint>
#include <memory_resource>
#include <string>
#include <string_view>
#include <utility>

namespace js = webcpp::json_schema;

namespace {

const js::validator_for<js::draft2020_12> validator;

/** `{"key": {"key": ... {}}}`, `depth` levels, in `storage`. */
boost::json::value nested(boost::json::monotonic_resource& storage, const char* key,
                          std::size_t depth) {
    boost::json::value v = boost::json::object(&storage);
    for (std::size_t i = 0; i < depth; ++i) {
        boost::json::object outer(&storage);
        outer[key] = std::move(v);
        v = std::move(outer);
    }
    return v;
}

void deep_text_is_refused_as_a_value() {
    // reproductions: 100,000 '[' crashed natively, 1,124 levels of {"items": ...} trapped on wasip2
    const std::string brackets(100000, '[');
    BOOST_TEST(js::parse(brackets).error().code == boost::json::error::too_deep);
    std::string items;
    for (int i = 0; i < 1124; ++i) {
        items += R"({"items": )";
    }
    items += "true" + std::string(1124, '}');
    BOOST_TEST(js::parse(items).error().code == boost::json::error::too_deep);
}

void a_deep_schema_is_refused_and_freed() {
    boost::json::monotonic_resource storage;
    const auto schema = nested(storage, "not", 100000);
    BOOST_TEST(validator.load(schema).error().code == js::errc::schema_too_deep);
    const auto four_hundred = nested(storage, "items", 400);  // the recursive copy trapped here
    BOOST_TEST(validator.compile(four_hundred, {.max_schema_depth = 1000}).has_value());
}

void deep_instances_never_reach_the_stack() {
    boost::json::monotonic_resource storage;
    // A value, not an array: an array given where a value is taken would be copied, recursively.
    boost::json::value pair = boost::json::array(&storage);
    pair.get_array().push_back(nested(storage, "a", 100000));
    pair.get_array().push_back(nested(storage, "a", 100000));
    const auto unique = validator.compile(boost::json::parse(R"({"uniqueItems": true})"));
    BOOST_TEST(!unique->is_valid(pair));  // the two copies are equal, compared iteratively
    const std::size_t levels = js::default_max_depth + 100;
    const auto descending = validator.compile(nested(storage, "additionalProperties", levels),
                                              {.max_schema_depth = levels + 1});
    const auto outcome = descending->validate(pair.at(0));
    BOOST_TEST(!outcome->valid());
    BOOST_TEST(outcome->errors()[0].kind() == js::error_kind::depth_limit);
    BOOST_TEST_EQ(outcome->errors()[0].instance_location().size(), 2 * (js::default_max_depth + 1));
    // deep received, copied iteratively
    const auto report = outcome->to_json(js::output_format::basic, &storage);
    BOOST_TEST(report.has_value());
}

void hostile_patterns_are_values() {
    const auto runaway = validator.compile(boost::json::parse(R"({"pattern": "^(\\w+\\s?)*$"})"));
    const boost::json::value sentence =
        "A long sentence of words that ends with something refused!";
    BOOST_TEST(!runaway->is_valid(sentence));
    BOOST_TEST(runaway->validate(sentence)->errors()[0].kind() == js::error_kind::pattern_limit);
    // Valid ECMA-262 nested past lexical's ceiling: unsupported, never invalid (design D5).
    const std::string groups = std::string(10000, '(') + "a" + std::string(10000, ')');
    boost::json::object schema;
    schema["pattern"] = groups;
    BOOST_TEST(validator.compile(schema).error().code == js::errc::unsupported_regex);
}

/** A schema whose root refers to the first of `length` references, each to the next. */
boost::json::value chain_of(boost::json::monotonic_resource& storage, std::size_t length) {
    boost::json::object defs(&storage);
    for (std::size_t i = 1; i < length; ++i) {
        defs["d" + std::to_string(i)] =
            boost::json::object{{"$ref", "#/$defs/d" + std::to_string(i + 1)}};
    }
    defs["d" + std::to_string(length)] = boost::json::object{{"type", "integer"}};
    boost::json::object schema(&storage);
    schema["$defs"] = std::move(defs);
    schema["$ref"] = "#/$defs/d1";
    return schema;
}

// A failing validate records an error for each reference of a chain, each with its whole path, so
// a compile bounds the chain; a program that raises the bound gets a schema that runs on the heap.
void a_long_chain_of_references_is_bounded() {
    boost::json::monotonic_resource storage;
    constexpr std::size_t most = js::default_max_schema_depth;
    const auto longest = validator.compile(chain_of(storage, most));
    if (BOOST_TEST(longest.has_value())) {
        const boost::json::value text = "x";
        const auto outcome = longest->validate(text);
        BOOST_TEST_EQ(outcome->errors().size(), most + 1);
    }
    for (const std::size_t length : {most + 1, std::size_t{100000}}) {
        const auto refused =
            validator.compile(chain_of(storage, length), {.validate_schema = false});
        BOOST_TEST(refused.error().code == js::errc::schema_too_deep);
    }
    const auto raised = validator.compile(chain_of(storage, 100000),
                                          {.validate_schema = false, .max_schema_depth = 100000});
    if (BOOST_TEST(raised.has_value())) {
        BOOST_TEST(raised->is_valid(boost::json::value(1)));
        BOOST_TEST(!raised->is_valid(boost::json::value("x")));
    }
}

void a_recursive_schema_meets_a_deep_instance() {
    boost::json::monotonic_resource storage;
    boost::json::value deep = boost::json::array(&storage);
    for (int i = 0; i < 100000; ++i) {
        boost::json::array outer(&storage);
        outer.push_back(std::move(deep));
        deep = std::move(outer);
    }
    const auto recursive = validator.compile(boost::json::parse(R"({"items": {"$ref": "#"}})"));
    const auto outcome = recursive->validate(deep);
    BOOST_TEST(outcome->errors()[0].kind() == js::error_kind::depth_limit);
}

// As many references as there are anchors they may find: the search for a cycle reads each once.
void many_dynamic_references_and_anchors() {
    boost::json::monotonic_resource storage;
    boost::json::object defs(&storage);
    boost::json::array all(&storage);
    for (int i = 0; i < 20000; ++i) {
        defs["d" + std::to_string(i)] = boost::json::object{
            {"$id", "urn:r" + std::to_string(i)},
            {"$dynamicAnchor", "t"},
        };
        all.push_back(boost::json::object{{"$dynamicRef", "urn:r0#t"}});
    }
    boost::json::object schema(&storage);
    schema["$defs"] = std::move(defs);
    schema["allOf"] = std::move(all);
    const auto many = validator.compile(schema, {.validate_schema = false});
    BOOST_TEST(many.has_value() && many->is_valid(boost::json::value(1)));
}

// A cycle as long as the schema is refused as a value, its text cut.
void a_long_cycle_is_a_value() {
    boost::json::monotonic_resource storage;
    boost::json::object defs(&storage);
    constexpr int length = 100000;
    for (int i = 0; i < length; ++i) {
        defs["d" + std::to_string(i)] =
            boost::json::object{{"$ref", "#/$defs/d" + std::to_string((i + 1) % length)}};
    }
    boost::json::object schema(&storage);
    schema["$ref"] = "#/$defs/d0";
    schema["$defs"] = std::move(defs);
    const auto cycle = validator.compile(schema, {.validate_schema = false});
    const js::diagnostic refusal = cycle.error();
    BOOST_TEST(refusal.code == js::errc::reference_cycle);
    const std::string_view what = refusal.what;
    BOOST_TEST_EQ(what.size(), decltype(js::diagnostic::what)::static_capacity);
    BOOST_TEST(what.ends_with("..."));
}

// Each schema refers to the next twice: 2^60 ways through them, and the search takes each once.
void many_ways_to_one_schema() {
    boost::json::object defs;
    for (int i = 0; i < 60; ++i) {
        const boost::json::object next{{"$ref", "#/$defs/d" + std::to_string(i + 1)}};
        defs["d" + std::to_string(i)] = boost::json::object{{"anyOf", {next, next}}};
    }
    defs["d60"] = true;
    const auto ways = validator.compile(boost::json::object{{"$defs", std::move(defs)}});
    BOOST_TEST(ways.has_value());
}

// The hash of an array is the sum of its parts', each a step that can be undone: what `spread` and
// `followed_by` (hash.hpp) make, back to what they were given.
constexpr std::uint64_t inverse_of(std::uint64_t odd) noexcept {
    std::uint64_t x = odd;  // right in 3 bits, then in twice as many each time
    for (int i = 0; i < 5; ++i) {
        x *= 2 - (odd * x);
    }
    return x;
}

constexpr std::uint64_t unshifted(std::uint64_t x, unsigned by) noexcept {
    std::uint64_t out = x;
    for (unsigned done = by; done < 64; done += by) {
        out = x ^ (out >> by);
    }
    return out;
}

constexpr std::uint64_t gathered(std::uint64_t x) noexcept {
    x = unshifted(x, 31) * inverse_of(0x94D0'49BB'1331'11EBU);
    x = unshifted(x, 27) * inverse_of(0xBF58'476D'1CE4'E5B9U);
    return unshifted(x, 30);
}

static_assert(gathered(js::detail::spread(20261228)) == 20261228);

constexpr std::uint64_t golden = 0x9E37'79B9'7F4A'7C15U;

/** What `next` followed, when it made `hash`. */
constexpr std::uint64_t before(std::uint64_t hash, std::uint64_t next) noexcept {
    return gathered(hash) - golden - js::detail::spread(next);
}

/** `count` arrays of two integers, each different, whose hashes are all one. */
boost::json::array arrays_of_one_hash(std::size_t count) {
    namespace d = js::detail;
    std::pmr::monotonic_buffer_resource scratch;
    const std::uint64_t place =
        d::followed_by(0, static_cast<std::uint64_t>(d::hashed_kind::array));
    const std::uint64_t second = d::followed_by(d::followed_by(place, 1),
                                                static_cast<std::uint64_t>(d::hashed_kind::number));
    boost::json::array out;
    for (std::uint64_t first = 1; out.size() < count; ++first) {
        // The hash of [first, 0], whose second item is taken off, and its place, leaves the
        // first's.
        const std::uint64_t zero = d::hash_number(second, *d::decompose_value(0));
        const boost::json::value with_zero = {first, 0};
        const std::uint64_t others = d::hash(with_zero, scratch)->bits - zero;
        // The second item must add up to 1: undo its sign, its exponent and its high word.
        const std::uint64_t low = before(before(before(1 - others, 0), 0), 0);
        const std::uint64_t item = gathered(gathered(low) - second - golden);
        if (item % 10 != 0) {  // else its decimal has an exponent
            out.push_back({first, item});
        }
    }
    return out;
}

void hashes_made_equal_end_at_the_budget() {
    std::pmr::monotonic_buffer_resource scratch;
    boost::json::array items = arrays_of_one_hash(2'000);
    for (const boost::json::value& item : items) {
        if (!BOOST_TEST_EQ(js::detail::hash(item, scratch)->bits, 1U)) {
            return;  // the hash changed, and what undoes it must
        }
    }
    const auto schema = validator.compile(boost::json::parse(R"({"uniqueItems": true})"));
    const boost::json::value few(boost::json::array(items.begin(), items.begin() + 100));
    const boost::json::value many(std::move(items));
    BOOST_TEST(schema->is_valid(few));  // each compared with each other, and none equal
    BOOST_TEST(!schema->is_valid(many, {.work_budget = 1'000'000}));
    const auto outcome = schema->validate(many, {.work_budget = 1'000'000});
    if (BOOST_TEST_EQ(outcome->errors().size(), 1U)) {
        BOOST_TEST(outcome->errors()[0].kind() == js::error_kind::work_limit);
    }
    // As many others, whose hashes nobody chose, take far less.
    boost::json::array others;
    for (int i = 0; i < 2'000; ++i) {
        others.push_back({i, i});
    }
    BOOST_TEST(schema->is_valid(boost::json::value(std::move(others)), {.work_budget = 1'000'000}));
}

}  // namespace

int main() {
    deep_text_is_refused_as_a_value();
    a_deep_schema_is_refused_and_freed();
    deep_instances_never_reach_the_stack();
    hostile_patterns_are_values();
    a_long_chain_of_references_is_bounded();
    a_recursive_schema_meets_a_deep_instance();
    many_dynamic_references_and_anchors();
    a_long_cycle_is_a_value();
    many_ways_to_one_schema();
    hashes_made_equal_end_at_the_budget();
    return boost::report_errors();
}
