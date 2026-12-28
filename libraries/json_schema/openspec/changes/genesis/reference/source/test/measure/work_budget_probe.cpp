// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Validates small schemas and instances that ask for much work, with a budget of <steps> (0 for the
// default): the time of each call, and the most memory it held at once (work_budget).

#include <webcpp/json_schema.hpp>

#include <boost/json/array.hpp>
#include <boost/json/object.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/serialize.hpp>
#include <boost/json/value.hpp>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory_resource>
#include <span>
#include <string>

namespace js = webcpp::json_schema;

namespace {

/** Counts the most bytes taken at once. */
class peak_resource final : public std::pmr::memory_resource {
public:
    std::size_t peak = 0;

private:
    void* do_allocate(std::size_t bytes, std::size_t alignment) override {
        void* const p = std::pmr::new_delete_resource()->allocate(bytes, alignment);
        live_ += bytes;
        peak = std::max(peak, live_);
        return p;
    }

    void do_deallocate(void* p, std::size_t bytes, std::size_t alignment) override {
        live_ -= bytes;
        std::pmr::new_delete_resource()->deallocate(p, bytes, alignment);
    }

    [[nodiscard]] bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override {
        return this == &other;
    }

    std::size_t live_ = 0;
};

/** The milliseconds since `start`. */
double since(std::chrono::steady_clock::time_point start) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start)
        .count();
}

/** The time and the memory of `validate`, collecting `what`. */
void collect(const char* name, const js::schema& schema, const boost::json::value& instance,
             std::uint64_t budget, js::collect what) {
    peak_resource memory;
    const auto start = std::chrono::steady_clock::now();
    const auto outcome = schema.validate(instance, {.what = what, .work_budget = budget},
                                         js::schema::allocator_type(&memory));
    const double ms = since(start);
    const char* const verdict = outcome && outcome->valid() ? "valid" : "invalid";
    std::printf("  %-10s %7.1f ms, %6.1f MB, %s\n", name, ms,
                static_cast<double>(memory.peak) / 1e6, outcome ? verdict : "no outcome");
}

/** The three calls on one schema and one instance. */
void run(const char* name, const boost::json::value& schema, const boost::json::value& instance,
         std::uint64_t budget) {
    std::printf("%s\n", name);
    const auto compiled = js::validator().compile(schema, {.work_budget = budget});
    if (!compiled) {
        std::printf("  refused\n");
        return;
    }
    peak_resource memory;
    const auto start = std::chrono::steady_clock::now();
    const bool valid =
        compiled->is_valid(instance, {.work_budget = budget}, js::schema::allocator_type(&memory));
    std::printf("  %-10s %7.1f ms, %6.1f MB, %s\n", "is_valid", since(start),
                static_cast<double>(memory.peak) / 1e6, valid ? "valid" : "invalid");
    collect("errors", *compiled, instance, budget, js::collect::errors);
    collect("everything", *compiled, instance, budget, js::collect::everything);
}

/** `levels` definitions, each of which applies the one before it twice, the first of them `leaf`.
 */
std::string doubling(int levels, const std::string& leaf, const std::string& keyword) {
    std::string text = R"("$ref": "#/$defs/d)" + std::to_string(levels) + R"(", "$defs": {"d0": )";
    text += leaf;
    for (int i = 1; i <= levels; ++i) {
        const std::string before = R"({"$ref": "#/$defs/d)" + std::to_string(i - 1) + R"("})";
        text += R"(, "d)" + std::to_string(i) + R"(": {")" + keyword;
        text += "\": [";
        text += before;
        text += ", ";
        text += before;
        text += "]}";
    }
    return "{" + text + "}}";
}

/** An array in an array, and so on, `levels` deep. */
boost::json::value nested(int levels) {
    boost::json::value v(1);
    for (int i = 0; i < levels; ++i) {
        boost::json::array around;
        around.push_back(std::move(v));
        v = std::move(around);
    }
    return v;
}

/** A compile whose meta-schema asks for much work. */
void check_a_schema(std::uint64_t budget) {
    std::printf("a compile that a meta-schema of 60 definitions checks\n");
    std::string meta = doubling(60, R"({"type": ["object", "boolean"]})", "allOf");
    meta.insert(1, R"("$schema": "https://json-schema.org/draft/2020-12/schema",
                      "$id": "https://example.com/meta", )");
    js::registry registry;
    const auto added = registry.add("https://example.com/meta", boost::json::parse(meta));
    const auto start = std::chrono::steady_clock::now();
    const auto compiled = js::validator().compile(
        boost::json::parse(R"({"$schema": "https://example.com/meta", "type": "integer"})"),
        {.registry = &registry, .work_budget = budget});
    std::printf("  %-10s %7.1f ms, %s\n", "compile", since(start),
                added && !compiled ? "refused" : "compiled");
}

}  // namespace

int main(int argc, char** argv) {
    const std::span<char*> arguments(argv, static_cast<std::size_t>(argc));
    if (arguments.size() != 2) {
        return 2;
    }
    const std::uint64_t budget = std::strtoull(arguments[1], nullptr, 10);
    run("a schema that applies itself twice to each item, 400 levels of them",
        boost::json::parse(R"({"items": {"allOf": [{"$ref": "#"}, {"$ref": "#"}]}})"), nested(400),
        budget);
    run("60 definitions, each with an allOf of the one before it twice",
        boost::json::parse(doubling(60, R"({"type": "integer"})", "allOf")), 1, budget);
    run("60 definitions, each with an anyOf of the one before it twice, that fail",
        boost::json::parse(doubling(60, R"({"type": "string"})", "anyOf")), 1, budget);
    run("400 strings of 2,000 bytes under a slow pattern",
        boost::json::parse(R"({"items": {"pattern": "a*a*a*b"}})"),
        boost::json::array(400, boost::json::value(std::string(2000, 'a'))), budget);
    boost::json::array objects;
    for (int i = 0; i < 20000; ++i) {
        objects.push_back(boost::json::object{{"id", i}, {"x", "y"}});
    }
    run("uniqueItems of 20,000 objects", boost::json::parse(R"({"uniqueItems": true})"), objects,
        budget);
    boost::json::object members;
    for (int i = 0; i < 100000; ++i) {
        members["k" + std::to_string(i)] = i;
    }
    boost::json::object other = members;
    members["x"] = 1;
    other["y"] = 1;
    const boost::json::object is_not = {{"not", {{"const", members}}}};
    run("60 definitions over an object of 100,000 members that differs from a const in its last",
        boost::json::parse(doubling(60, boost::json::serialize(is_not), "allOf")), other, budget);
    check_a_schema(budget);
}
