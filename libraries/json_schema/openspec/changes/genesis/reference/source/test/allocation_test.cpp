// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// What json_schema allocates outside the two allocators it is given (spec 14), counted by the
// global operator new replaced here, over every case of the 2020-12 suite: a schema without a
// pattern, parsed, compiled and validated, allocates nothing globally; a schema with one allocates
// globally only Boost.Regex's compiled program and backtracking stack, the stated exception, which
// this test measures. It also checks the VM's inline frame capacity and the URL policy.

#include <webcpp/json_schema.hpp>

#include <webcpp/json_schema/detail/json/value_arena.hpp>

#include "counting_resource.hpp"
#include "suite/runner.hpp"

#include <boost/config.hpp>
#include <boost/core/lightweight_test.hpp>
#include <boost/static_string/static_string.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory_resource>
#include <new>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#ifdef _MSC_VER
#include <malloc.h>
#endif

namespace js = webcpp::json_schema;

namespace {

// This program's own instruments, the one place the replaced operators can record what they see:
// whether they count now, and the calls of the global operator new counted.
bool counting = false;               // NOLINT(cppcoreguidelines-avoid-non-const-global-variables)
std::size_t global_allocations = 0;  // NOLINT(cppcoreguidelines-avoid-non-const-global-variables)

}  // namespace

// The replacements of the global operator new and operator delete, for this program alone, which
// count every allocation, an over-aligned one included (a Number whose alignment is above
// __STDCPP_DEFAULT_NEW_ALIGNMENT__ is allocated through the align_val_t forms). The standard
// library declares them with parameter names reserved to the implementation, which a program may
// not use, hence the exemption on each. None is ever inlined: GCC, seeing the malloc or the free
// inside one, would pair it with the other's call and warn of a mismatch (-Wmismatched-new-delete).

// NOLINTNEXTLINE(readability-inconsistent-declaration-parameter-name)
BOOST_NOINLINE void* operator new(std::size_t size) {
    if (counting) {
        ++global_allocations;
    }
    void* memory = std::malloc(size == 0 ? 1 : size);
    if (memory == nullptr) {
        std::abort();
    }
    return memory;
}

// NOLINTNEXTLINE(readability-inconsistent-declaration-parameter-name)
BOOST_NOINLINE void operator delete(void* memory) noexcept {
    std::free(memory);
}

// NOLINTNEXTLINE(readability-inconsistent-declaration-parameter-name)
BOOST_NOINLINE void operator delete(void* memory, std::size_t /*size*/) noexcept {
    std::free(memory);
}

namespace {

/**
 Memory of `size` bytes aligned to `alignment`: from aligned_alloc, whose size must be a multiple
 of the alignment; or, under _MSC_VER, from _aligned_malloc, which needs no such multiple but
 takes the same rounded size regardless.

 Tip: the UCRT of MSVC has no aligned_alloc, and memory from its _aligned_malloc is given back with
 _aligned_free, never free, hence the two below.
*/
void* aligned_memory(std::size_t size, std::size_t alignment) {
    const std::size_t rounded =
        size == 0 ? alignment : (size + alignment - 1) / alignment * alignment;
#ifdef _MSC_VER
    return _aligned_malloc(rounded, alignment);
#else
    return std::aligned_alloc(alignment, rounded);
#endif
}

/** Gives back what aligned_memory took. */
void free_aligned_memory(void* memory) noexcept {
#ifdef _MSC_VER
    _aligned_free(memory);
#else
    std::free(memory);
#endif
}

}  // namespace

/** The aligned allocation, from aligned_memory. */
// NOLINTNEXTLINE(readability-inconsistent-declaration-parameter-name)
BOOST_NOINLINE void* operator new(std::size_t size, std::align_val_t alignment) {
    if (counting) {
        ++global_allocations;
    }
    void* memory = aligned_memory(size, static_cast<std::size_t>(alignment));
    if (memory == nullptr) {
        std::abort();
    }
    return memory;
}

// NOLINTNEXTLINE(readability-inconsistent-declaration-parameter-name)
BOOST_NOINLINE void operator delete(void* memory, std::align_val_t /*alignment*/) noexcept {
    free_aligned_memory(memory);
}

// NOLINTNEXTLINE(readability-inconsistent-declaration-parameter-name)
BOOST_NOINLINE void operator delete(void* memory, std::size_t /*size*/,
                                    std::align_val_t /*alignment*/) noexcept {
    free_aligned_memory(memory);
}

namespace {

/** The counting resources' upstream: aligned memory that never passes through operator new. */
class malloc_resource final : public std::pmr::memory_resource {
    void* do_allocate(std::size_t bytes, std::size_t alignment) override {
        return aligned_memory(bytes, std::max(alignment, alignof(std::max_align_t)));
    }

    void do_deallocate(void* p, std::size_t /*bytes*/, std::size_t /*alignment*/) override {
        free_aligned_memory(p);
    }

    [[nodiscard]] bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override {
        return this == &other;
    }
};

/** A case of the suite: its schema and its instances, as text. */
struct sample {
    std::string schema;
    std::vector<std::string> instances;
};

/**
 The distinct patterns of `ir`, each one Boost.Regex compiled: those of every document the schema
 refers to as well, as the meta-schema's.
*/
std::size_t patterns_of(const js::ir::document& ir) {
    std::set<js::ir::string_id> texts;
    for (std::uint32_t id = 0; id < ir.size(); ++id) {
        for (const js::ir::keyword& k : ir.keywords(js::ir::node_id{id})) {
            if (k.kind == js::ir::keyword_kind::pattern) {
                texts.insert(std::get<js::ir::text>(k.data).value);
            } else if (k.kind == js::ir::keyword_kind::pattern_properties) {
                for (const auto& e :
                     ir.entries(std::get<js::ir::named_subschemas>(k.data).entries)) {
                    texts.insert(e.name);
                }
            }
        }
    }
    return texts.size();
}

/** Every case of the suite, read before counting starts. */
std::vector<sample> read_samples() {
    std::vector<sample> samples;
    webcpp::test::suite::for_each_case(
        WEBCPP_TEST_JSON_SCHEMA_TEST_SUITE, "draft2020-12",
        [&](const std::string& /*file*/, const boost::json::object& c) {
            sample s{
                .schema = boost::json::serialize(c.at("schema")),
                .instances = {},
            };
            for (const auto& t : c.at("tests").as_array()) {
                s.instances.push_back(boost::json::serialize(t.as_object().at("data")));
            }
            samples.push_back(std::move(s));
        });
    return samples;
}

/** What the samples with patterns allocated globally: the stated exception, measured. */
struct exception_measured {
    std::size_t compiles = 0;
    std::size_t most_per_pattern = 0;
    std::size_t most_per_validation = 0;
};

/** The URL policy works in its buffers alone, whatever the URI or the error. */
void resolving_allocates_nothing() {
    const std::string long_base = "http://example.com/" + std::string(3000, 'a') + "/b/../c";
    const std::string too_long(5000, 'x');
    boost::static_strings::static_string<js::boost_url<>::capacity> out;
    const std::size_t before = global_allocations;
    counting = true;
    for (const std::string_view ref : {
             std::string_view("../x/%7e/%2e%2e/y?q#f"),
             std::string_view("urn:webcpp:root"),
             std::string_view("a b"),
             std::string_view(too_long),
         }) {
        static_cast<void>(js::boost_url<>::resolve(long_base, ref, out));
    }
    counting = false;
    BOOST_TEST_EQ(global_allocations, before);
}

// A chain of in-place applicators uses frames even when the instance is a single value.
void flag_frames_start_inline() {
    const js::validator_for<js::draft2020_12> validator;
    const boost::json::value instance(1);
    malloc_resource upstream;
    for (const std::size_t frames : {32U, 33U}) {
        std::string schema = "true";
        for (std::size_t i = 1; i < frames; ++i) {
            schema.insert(0, R"({"allOf":[)");
            schema += "]}";
        }
        const auto compiled = validator.compile(*js::parse(schema));
        if (!BOOST_TEST(compiled.has_value())) {
            continue;
        }
        webcpp::test::counting_resource memory(&upstream);
        const std::pmr::polymorphic_allocator<std::byte> allocator(&memory);
        const std::size_t before = global_allocations;
        counting = true;
        const bool valid = compiled->is_valid(instance, js::validate_options(), allocator);
        counting = false;
        BOOST_TEST(valid);
        BOOST_TEST_EQ(global_allocations, before);
        BOOST_TEST_EQ(memory.allocations == 0, frames == 32);
        BOOST_TEST_EQ(memory.live, 0U);
    }
}

// A content that asserts is decoded, parsed and checked in the validation's allocator alone.
void content_allocates_nothing_globally() {
    const js::validator_for<js::draft2020_12> validator;
    const auto compiled = validator.compile(boost::json::parse(R"({"items": {
        "contentEncoding": "base64",
        "contentMediaType": "application/json",
        "contentSchema": {"items": {"type": "string"}}
    }})"),
                                            {.content_assertion = true});
    if (!BOOST_TEST(compiled.has_value())) {
        return;
    }
    const std::string_view strings = "WyJhIiwiYiJd";  // ["a","b"]
    const std::string_view number = "WzFd";           // [1]
    const boost::json::value instance{strings, number, strings};
    malloc_resource upstream;
    webcpp::test::counting_resource memory(&upstream);
    const std::pmr::polymorphic_allocator<std::byte> allocator(&memory);
    const std::size_t before = global_allocations;
    counting = true;
    const bool valid = compiled->is_valid(instance, js::validate_options(), allocator);
    {
        const auto outcome =
            compiled->validate(instance, {.what = js::collect::everything}, allocator);
        counting = false;
        BOOST_TEST(outcome.has_value() && !outcome->valid());
        counting = true;
    }
    counting = false;
    BOOST_TEST(!valid);
    BOOST_TEST_EQ(global_allocations, before);
    BOOST_TEST_EQ(memory.live, 0U);
}

/** Makes `resource` the default one for as long as it lives. */
class default_resource_scope {
public:
    explicit default_resource_scope(std::pmr::memory_resource& resource)
        : previous_(std::pmr::set_default_resource(&resource)) {}

    default_resource_scope(const default_resource_scope&) = delete;
    default_resource_scope& operator=(const default_resource_scope&) = delete;

    ~default_resource_scope() { std::pmr::set_default_resource(previous_); }

private:
    std::pmr::memory_resource* previous_;
};

// The emitter allocates in the storage and the scratch it is given, or in the default resource,
// and gives all of it back. The schema holds 300 anchors, three to a node, since a sort that takes
// a buffer may take none for a few.
void emitting_allocates_nothing_globally() {
    boost::json::object defs;
    for (int i = 0; i < 100; ++i) {
        const std::string n = std::to_string(i);
        defs["d" + n] = boost::json::object{
            {"$anchor", "plain" + n},
            {"$dynamicAnchor", "dynamic" + n},
        };
    }
    const boost::json::value source = boost::json::object{{"$defs", std::move(defs)}};
    const js::validator_for<js::draft2020_12> validator;
    const auto document = validator.load(source);
    if (!BOOST_TEST(document.has_value())) {
        return;
    }
    BOOST_TEST_EQ(document->anchors().size(), 300U);

    malloc_resource upstream;
    webcpp::test::counting_resource memory(&upstream);
    webcpp::test::counting_resource scratch(&upstream);
    const std::size_t before = global_allocations;
    {
        js::detail::arena_resource arena(memory);
        counting = true;
        const auto out = js::emit(*document, js::dialect::draft2020_12,
                                  {
                                      .write_schema_keyword = false,
                                      .storage = boost::json::storage_ptr(&arena),
                                      .scratch = &scratch,
                                  });
        counting = false;
        BOOST_TEST(out.has_value() && out->schema == source);
    }
    BOOST_TEST_EQ(global_allocations, before);
    BOOST_TEST_GT(memory.allocations, 0U);
    BOOST_TEST_EQ(memory.live, 0U);
    BOOST_TEST_EQ(scratch.live, 0U);

    webcpp::test::counting_resource defaults(&upstream);
    {
        const default_resource_scope scope(defaults);
        counting = true;
        const auto out =
            js::emit(*document, js::dialect::draft2020_12, {.write_schema_keyword = false});
        counting = false;
        BOOST_TEST(out.has_value() && out->schema == source);
    }
    BOOST_TEST_EQ(global_allocations, before);
    BOOST_TEST_GT(defaults.allocations, 0U);
    BOOST_TEST_EQ(defaults.live, 0U);
}

}  // namespace

int main() {
    emitting_allocates_nothing_globally();
    resolving_allocates_nothing();
    flag_frames_start_inline();
    content_allocates_nothing_globally();
    const std::vector<sample> samples = read_samples();
    const js::validator_for<js::draft2020_12> validator;
    malloc_resource upstream;
    webcpp::test::counting_resource schema_memory(&upstream);
    webcpp::test::counting_resource validation_memory(&upstream);
    const std::pmr::polymorphic_allocator<std::byte> schema_alloc(&schema_memory);
    const std::pmr::polymorphic_allocator<std::byte> validation_alloc(&validation_memory);
    std::size_t compiled = 0;
    exception_measured regex;
    // The meta-schema every compile checks its schema against, compiled before the count: its two
    // patterns are the exception too, once for a registry.
    js::registry registry(schema_alloc);
    const js::compile_options options{.registry = &registry};
    (void)validator.compile(boost::json::value(true), options, schema_alloc);
    counting = true;
    for (const sample& s : samples) {
        const std::size_t before_compile = global_allocations;
        const auto text = js::parse(s.schema, schema_alloc);
        const auto schema = validator.compile(*text, options, schema_alloc);
        const std::size_t by_compile = global_allocations - before_compile;
        if (!schema) {
            continue;  // a known failure until its track
        }
        ++compiled;
        counting = false;  // the test's own
        const std::size_t patterns = patterns_of(schema->ir());
        counting = true;
        const std::size_t before_validation = global_allocations;
        for (const std::string& i : s.instances) {
            const auto instance = js::parse(i, validation_alloc);
            (void)schema->validate(instance->value, {.what = js::collect::errors_and_annotations},
                                   validation_alloc);
            (void)schema->is_valid(instance->value, js::validate_options(), validation_alloc);
        }
        const std::size_t by_validation = global_allocations - before_validation;
        if (patterns != 0) {
            ++regex.compiles;
            // rounded up: a pattern's share of its schema's compile
            const std::size_t per_pattern = (by_compile + patterns - 1) / patterns;
            regex.most_per_pattern = std::max(regex.most_per_pattern, per_pattern);
            regex.most_per_validation = std::max(regex.most_per_validation, by_validation);
        } else if (!BOOST_TEST_EQ(by_compile + by_validation, 0U)) {
            std::printf("global allocations: %zu compiling, %zu validating %s\n", by_compile,
                        by_validation, s.schema.c_str());
        }
    }
    counting = false;
    std::printf(
        "schemas with patterns: %zu compiled, at most %zu global allocations a pattern, "
        "%zu a case's validations\n",
        regex.compiles, regex.most_per_pattern, regex.most_per_validation);
    // The stated exception's ceilings (Limits): a pattern's compile, the mean of a schema's
    // measured over the suite, most for the two of the 2020-12 meta-schema, 9 and 18 allocations;
    // and a search's backtracking stack, Boost's block cap.
    BOOST_TEST(regex.compiles > 0);
    BOOST_TEST(regex.most_per_pattern <= 14U);
    BOOST_TEST(regex.most_per_validation <= std::size_t{BOOST_REGEX_MAX_BLOCKS});
    BOOST_TEST(compiled > 300);
    BOOST_TEST(schema_memory.allocations > 0);
    return boost::report_errors();
}
