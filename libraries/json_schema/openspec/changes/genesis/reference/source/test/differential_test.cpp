// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// json_schema's verdicts against those of two other implementations, Hyperjump and Corvus, over
// the schemas that differential/generate.py writes: differential/cases/<dialect>.json has the
// cases, differential/expected/<dialect>.jsonl the references' verdicts, which the own lane
// differential checks (differential/oracle). OpenAPI 3.0 has Hyperjump's alone.
//
// Where the references say the same, json_schema says it too. An instance about which they do
// not, or about which both are wrong, is in differential/divergent.json, whose `right` names the
// one that the specification proves right, `webcpp` when neither reference is, and whose
// `reason` names the section. The list holds nothing else: a mistake of json_schema's fails here
// until it is mended, and so does an entry about which everyone agrees again.

#include <webcpp/json_schema/validator/validator.hpp>

#include <webcpp/json_schema/registry/registry.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/json/array.hpp>
#include <boost/json/object.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/serialize.hpp>
#include <boost/json/string.hpp>
#include <boost/json/value.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>

namespace js = webcpp::json_schema;

namespace {

constexpr std::string_view directory = WEBCPP_TEST_JSON_SCHEMA_DIFFERENTIAL;

struct tested_dialect {
    std::string_view name;
    js::dialect tag;
};

constexpr auto dialects = std::to_array<tested_dialect>({
    {.name = "draft2020-12", .tag = js::dialect::draft2020_12},
    {.name = "draft2019-09", .tag = js::dialect::draft2019_09},
    {.name = "draft7", .tag = js::dialect::draft7},
    {.name = "draft6", .tag = js::dialect::draft6},
    {.name = "draft4", .tag = js::dialect::draft4},
    {.name = "openapi3-0", .tag = js::dialect::openapi3_0},
});

/** An instance: its dialect, its case's id and its index in the case. */
struct instance_id {
    std::string dialect;
    std::int64_t id = 0;
    std::size_t instance = 0;

    friend bool operator<(const instance_id& a, const instance_id& b) {
        return std::tie(a.dialect, a.id, a.instance) < std::tie(b.dialect, b.id, b.instance);
    }
};

/** The verdicts on one instance; there is no `corvus` in OpenAPI 3.0. */
struct verdicts {
    bool webcpp = false;
    bool hyperjump = false;
    std::optional<bool> corvus;

    [[nodiscard]] bool references_agree() const { return !corvus || *corvus == hyperjump; }

    [[nodiscard]] bool all_agree() const { return references_agree() && webcpp == hyperjump; }
};

/** Who is right about each instance of divergent.json. */
using divergences = std::map<instance_id, std::string>;

std::string read_file(const std::string& name) {
    std::ifstream in(std::string(directory) + "/" + name, std::ios::binary);
    if (!BOOST_TEST(in.good())) {
        std::printf("cannot read %s\n", name.c_str());
    }
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

divergences read_divergences() {
    divergences found;
    const boost::json::value list = boost::json::parse(read_file("divergent.json"));
    for (const boost::json::value& each : list.as_array()) {
        const boost::json::object& entry = each.as_object();
        const instance_id id{
            .dialect = std::string(entry.at("dialect").as_string()),
            .id = entry.at("id").as_int64(),
            .instance = entry.at("instance").to_number<std::size_t>(),
        };
        const boost::json::string& reason = entry.at("reason").as_string();
        BOOST_TEST(!reason.empty());
        BOOST_TEST(found.emplace(id, entry.at("right").as_string()).second);
    }
    return found;
}

/** What is wrong with the verdicts on an instance, given who is right about it when listed. */
std::string_view fault_of(const verdicts& v, const std::string* right) {
    if (right == nullptr) {
        return v.all_agree() ? "" : "differs, and is not in divergent.json";
    }
    if (v.all_agree()) {
        return "everyone agrees: the entry of divergent.json is stale";
    }
    if (*right == "webcpp") {
        return v.references_agree() ? "" : "one of the references is right: name it";
    }
    const std::optional<bool> theirs = *right == "hyperjump" ? v.hyperjump : v.corvus;
    if (!theirs || v.references_agree()) {
        return "divergent.json names a reference that is not right alone";
    }
    return v.webcpp == *theirs ? "" : "the reference that is right says otherwise";
}

const char* text_of(bool verdict) {
    return verdict ? "valid" : "invalid";
}

/** What the cases gave, for the line that ends the test. */
struct tally {
    std::size_t cases = 0;
    std::size_t verdicts = 0;
    std::size_t valid = 0;
};

/** One case, its schema and the answers of the references. */
struct tested_case {
    const boost::json::object& schema;
    const boost::json::object& expected;
};

/** Fails the test for one instance, with what whoever settles it needs. */
void report(const instance_id& id, const verdicts& v, std::string_view fault,
            const tested_case& c) {
    BOOST_ERROR("a verdict differs");
    std::printf("%s, case %lld, instance %zu: %.*s\n  webcpp %s, hyperjump %s, corvus %s\n",
                id.dialect.c_str(), static_cast<long long>(id.id), id.instance,
                static_cast<int>(fault.size()), fault.data(), text_of(v.webcpp),
                text_of(v.hyperjump), v.corvus ? text_of(*v.corvus) : "not asked");
    const boost::json::array& instances = c.schema.at("instances").as_array();
    const boost::json::value& instance = instances.at(id.instance);
    std::printf("  instance %s\n  schema %s\n  registry %s\n",
                boost::json::serialize(instance).c_str(),
                boost::json::serialize(c.schema.at("schema")).c_str(),
                boost::json::serialize(c.schema.at("registry")).c_str());
}

/** Compiles one case and compares its verdicts; takes what it finds out of `listed`. */
void run_case(const js::validator& validator, js::registry& registry, const tested_dialect& dialect,
              const tested_case& c, divergences& listed, tally& counted) {
    const std::int64_t id = c.schema.at("id").as_int64();
    const std::string name(dialect.name);
    const std::string root = "https://webcpp.test/differential/" + name + "/" + std::to_string(id);
    for (const auto& [uri, document] : c.schema.at("registry").as_object()) {
        BOOST_TEST(registry.add(uri, document).has_value());
    }
    js::validator::compile_options options;
    options.registry = &registry;
    options.base_uri = root;
    options.default_dialect = dialect.tag;
    const auto schema = validator.compile(c.schema.at("schema"), options);
    if (!BOOST_TEST(schema.has_value())) {
        std::printf("%s, case %lld: refused, %s at %s\n", name.c_str(), static_cast<long long>(id),
                    schema.error().what.c_str(), schema.error().where.c_str());
        return;
    }
    const boost::json::array& instances = c.schema.at("instances").as_array();
    const boost::json::array& hyperjump = c.expected.at("hyperjump").as_array();
    const boost::json::value* corvus = c.expected.if_contains("corvus");
    BOOST_TEST_EQ(c.expected.at("id").as_int64(), id);
    BOOST_TEST_EQ(hyperjump.size(), instances.size());
    for (std::size_t i = 0; i < instances.size(); ++i) {
        const instance_id at{.dialect = name, .id = id, .instance = i};
        verdicts v{
            .webcpp = schema->is_valid(instances[i]),
            .hyperjump = hyperjump.at(i).as_bool(),
            .corvus = std::nullopt,
        };
        if (corvus != nullptr) {
            v.corvus = corvus->as_array().at(i).as_bool();
        }
        const auto outcome = schema->validate(instances[i]);
        BOOST_TEST(outcome.has_value() && outcome->valid() == v.webcpp);
        const auto found = listed.find(at);
        const auto fault = fault_of(v, found == listed.end() ? nullptr : &found->second);
        if (!fault.empty()) {
            report(at, v, fault, c);
        }
        if (found != listed.end()) {
            listed.erase(found);
        }
        ++counted.verdicts;
        counted.valid += v.webcpp ? 1 : 0;
    }
    ++counted.cases;
}

/** Every case of a dialect, beside the line of the references' answers to it. */
void run_dialect(const js::validator& validator, const tested_dialect& dialect,
                 divergences& listed) {
    const std::string name(dialect.name);
    const boost::json::value cases = boost::json::parse(read_file("cases/" + name + ".json"));
    std::ifstream expected(std::string(directory) + "/expected/" + name + ".jsonl",
                           std::ios::binary);
    // One registry for the dialect: it keeps the compiled meta-schema, and no case names the
    // documents of another, since each URI has its case's id.
    js::registry registry;
    tally counted;
    std::string line;
    for (const boost::json::value& each : cases.as_array()) {
        if (!BOOST_TEST(static_cast<bool>(std::getline(expected, line)))) {
            return;
        }
        const boost::json::value answers = boost::json::parse(line);
        run_case(validator, registry, dialect,
                 {.schema = each.as_object(), .expected = answers.as_object()}, listed, counted);
    }
    BOOST_TEST(!std::getline(expected, line));
    BOOST_TEST_GT(counted.cases, 0U);
    std::printf("%s: %zu cases, %zu verdicts, %zu of them valid\n", name.c_str(), counted.cases,
                counted.verdicts, counted.valid);
}

}  // namespace

int main() {
    const js::validator validator;
    divergences listed = read_divergences();
    for (const tested_dialect& each : dialects) {
        run_dialect(validator, each, listed);
    }
    for (const auto& [id, right] : listed) {
        BOOST_ERROR("divergent.json names an instance that no case has");
        std::printf("%s, case %lld, instance %zu\n", id.dialect.c_str(),
                    static_cast<long long>(id.id), id.instance);
    }
    return boost::report_errors();
}
