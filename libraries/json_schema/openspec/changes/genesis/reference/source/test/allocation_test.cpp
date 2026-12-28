// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// What json_schema allocates outside the two allocators it is given (spec 14), counted by the
// global operator new replaced here, over every case of every dialect's suite, formats and content
// asserted: a schema without a pattern, parsed, compiled and validated, allocates nothing globally;
// a schema with one allocates globally only Boost.Regex's compiled program and backtracking stack,
// the stated exception, which this test measures, also on long subjects. It also checks the VM's
// inline frame capacity and the URL policy.

#include <webcpp/json_schema.hpp>

#include <webcpp/json_schema/detail/json/value_arena.hpp>

#include "counting_resource.hpp"
#include "suite/runner.hpp"

#include <boost/config.hpp>
#include <boost/core/lightweight_test.hpp>
#include <boost/static_string/static_string.hpp>

#include <algorithm>
#include <array>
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

namespace suite = webcpp::test::suite;

/** A dialect, and the suite's directory whose cases are its samples. */
struct dialect_samples {
    std::string_view name;
    std::string_view directory;
    js::dialect tag;
};

constexpr auto dialects = std::to_array<dialect_samples>({
    {.name = "draft2020-12", .directory = "draft2020-12", .tag = js::dialect::draft2020_12},
    {.name = "draft2019-09", .directory = "draft2019-09", .tag = js::dialect::draft2019_09},
    {.name = "draft7", .directory = "draft7", .tag = js::dialect::draft7},
    {.name = "draft6", .directory = "draft6", .tag = js::dialect::draft6},
    {.name = "draft4", .directory = "draft4", .tag = js::dialect::draft4},
    {.name = "openapi3-0", .directory = "draft4", .tag = js::dialect::openapi3_0},
});

/** A case of the suite: its schema and its instances, as text. */
struct sample {
    std::string schema;
    std::vector<std::string> instances;
    /** Whether a meta-schema of the suite's own checks it, which no registry keeps. */
    bool custom_meta_schema;
};

/** Whether the root of `schema` names one of the suite's own meta-schemas. */
bool names_custom_meta_schema(const boost::json::value& schema) {
    const auto* object = schema.if_object();
    const auto* name = object != nullptr ? object->if_contains("$schema") : nullptr;
    return name != nullptr && name->is_string() &&
           name->get_string().starts_with("http://localhost:1234/");
}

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

/**
 Every case of a dialect, required and optional, read before counting starts.

 Tip: OpenAPI 3.0 has no suite; its samples are the required cases of draft 4 whose schemas are
 Schema Objects.
*/
std::vector<sample> read_samples(const dialect_samples& of) {
    std::vector<sample> samples;
    suite::for_each_case(
        WEBCPP_TEST_JSON_SCHEMA_TEST_SUITE, of.directory,
        [&](const std::string& file, const boost::json::object& c) {
            if (of.tag == js::dialect::openapi3_0 &&
                (file.starts_with("optional/") || !suite::schema_object_only(c.at("schema")))) {
                return;
            }
            sample s{
                .schema = boost::json::serialize(c.at("schema")),
                .instances = {},
                .custom_meta_schema = names_custom_meta_schema(c.at("schema")),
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
    std::size_t compiled = 0;
    std::size_t refused = 0;
    std::size_t with_patterns = 0;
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

// A chain of in-place applicators uses frames even when the instance is a single value; of anyOf,
// since an allOf of one member has no frame of its own.
void flag_frames_start_inline() {
    const js::validator_for<js::draft2020_12> validator;
    const boost::json::value instance(1);
    malloc_resource upstream;
    for (const std::size_t frames : {32U, 33U}) {
        std::string schema = R"({"type":"integer"})";
        for (std::size_t i = 1; i < frames; ++i) {
            schema.insert(0, R"({"anyOf":[)");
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

/** The two resources a compile and a validation are given, over memory no operator new gives. */
struct given_memory {
    malloc_resource upstream;
    webcpp::test::counting_resource schema{&upstream};
    webcpp::test::counting_resource validation{&upstream};

    std::pmr::polymorphic_allocator<std::byte> schema_alloc{&schema};
    std::pmr::polymorphic_allocator<std::byte> validation_alloc{&validation};
};

/** Compiles one sample and validates its instances, counting what each allocates globally. */
void measure(const js::validator& validator, const js::compile_options& options, const sample& s,
             const given_memory& memory, exception_measured& regex) {
    counting = true;
    const std::size_t before_compile = global_allocations;
    const auto text = js::parse(s.schema, memory.schema_alloc);
    const auto schema = validator.compile(*text, options, memory.schema_alloc);
    const std::size_t by_compile = global_allocations - before_compile;
    counting = false;  // what follows is the test's own
    if (!schema) {
        ++regex.refused;
        return;
    }
    ++regex.compiled;
    // Each compile compiles a custom meta-schema too, with the two patterns of the official one.
    const std::size_t patterns = patterns_of(schema->ir()) + (s.custom_meta_schema ? 2 : 0);
    counting = true;
    const std::size_t before_validation = global_allocations;
    for (const std::string& i : s.instances) {
        const auto instance = js::parse(i, memory.validation_alloc);
        (void)schema->validate(instance->value, {.what = js::collect::errors_and_annotations},
                               memory.validation_alloc);
        (void)schema->is_valid(instance->value, js::validate_options(), memory.validation_alloc);
    }
    counting = false;
    const std::size_t by_validation = global_allocations - before_validation;
    if (patterns != 0) {
        ++regex.with_patterns;
        // rounded up: a pattern's share of its schema's compile
        const std::size_t per_pattern = (by_compile + patterns - 1) / patterns;
        regex.most_per_pattern = std::max(regex.most_per_pattern, per_pattern);
        regex.most_per_validation = std::max(regex.most_per_validation, by_validation);
    } else if (!BOOST_TEST_EQ(by_compile + by_validation, 0U)) {
        std::printf("global allocations: %zu compiling, %zu validating %s\n", by_compile,
                    by_validation, s.schema.c_str());
    }
}

// Every case of a dialect's suite, with formats and content asserted.
void the_suite_of(const dialect_samples& of) {
    const std::vector<sample> samples = read_samples(of);
    const js::validator validator;
    const given_memory memory;
    js::registry registry(memory.schema_alloc);
    BOOST_TEST(suite::add_remotes(registry, WEBCPP_TEST_JSON_SCHEMA_TEST_SUITE));
    const js::compile_options options{
        .registry = &registry,
        .default_dialect = of.tag,
        .format_assertion = true,
        .content_assertion = true,
    };
    // The meta-schema that a compile checks its schema against, compiled before the count, and
    // those of the documents it refers to, which may be of another dialect: their patterns are the
    // exception too, once for a registry.
    for (const dialect_samples& each : dialects) {
        js::compile_options first = options;
        first.default_dialect = each.tag;
        BOOST_TEST(
            validator.compile(boost::json::object(), first, memory.schema_alloc).has_value());
    }
    exception_measured regex;
    for (const sample& s : samples) {
        measure(validator, options, s, memory, regex);
    }
    std::printf(
        "%s: %zu compiled, %zu refused, %zu with patterns, at most %zu global allocations a "
        "pattern, %zu a case's validations\n",
        std::string(of.name).c_str(), regex.compiled, regex.refused, regex.with_patterns,
        regex.most_per_pattern, regex.most_per_validation);
    // The stated exception's ceilings (Limits): a pattern's compile, the mean of a schema's
    // measured over the suite, most for the two of the 2020-12 meta-schema, 9 and 18 allocations;
    // and a search's backtracking stack, Boost's block cap.
    BOOST_TEST(regex.with_patterns > 0);
    BOOST_TEST(regex.most_per_pattern <= 14U);
    BOOST_TEST(regex.most_per_validation <= std::size_t{BOOST_REGEX_MAX_BLOCKS});
    // The one schema refused has a bound that decimal64_t cannot hold, in every suite.
    BOOST_TEST_EQ(regex.refused, of.tag == js::dialect::openapi3_0 ? 0U : 1U);
    BOOST_TEST(regex.compiled > 90);
    BOOST_TEST(memory.schema.allocations > 0);
}

/** A pattern, and the end of the subjects of 1 KB and 100 KB searched for it, all `fill` before. */
struct pattern_case {
    std::string pattern;
    char fill;
    std::string_view tail;
    /** Whether the pattern is found in the subjects. */
    bool found;
};

/** The first words of 36 whose alternation is at most 200 bytes. */
std::string alternation_of_200_bytes() {
    static constexpr auto words = std::to_array<std::string_view>({
        "alpha",  "bravo",    "charlie", "delta",  "echo",    "foxtrot",  "golf",    "hotel",
        "india",  "juliett",  "kilo",    "lima",   "mike",    "november", "oscar",   "papa",
        "quebec", "romeo",    "sierra",  "tango",  "uniform", "victor",   "whiskey", "xray",
        "yankee", "zulu",     "amber",   "basalt", "cobalt",  "dolomite", "emerald", "feldspar",
        "garnet", "hematite", "iolite",  "jasper",
    });
    std::string out = "(?:";
    for (const std::string_view word : words) {
        if (out.size() + word.size() + 2 > 200) {
            break;
        }
        if (out.size() > 3) {
            out += '|';
        }
        out += word;
    }
    return out + ")";
}

// Patterns of every shape, searched on long subjects.
void patterns_on_long_subjects() {
    const std::vector<pattern_case> cases{
        {.pattern = "^[a-z]+$", .fill = 'a', .tail = "", .found = true},
        {.pattern = R"(\p{Letter}+)", .fill = 'z', .tail = "\xc3\xa9", .found = true},
        {.pattern = alternation_of_200_bytes(), .fill = 'x', .tail = "zulu", .found = true},
        {.pattern = R"(^(?=.*\d)(?=.*[a-z]).{8,}$)", .fill = 'a', .tail = "1", .found = true},
        {.pattern = R"((\d{4})-(\d{2})-(\d{2}))", .fill = 'x', .tail = "2026-10-09", .found = true},
        {.pattern = "xyzzy", .fill = 'x', .tail = "xyzzy", .found = true},
        {.pattern = "^(?:a|ab)*$", .fill = 'a', .tail = "!", .found = false},
        {
            .pattern = R"((?<y>\d{4})-(?<m>\d{2})-(?<d>\d{2}))",
            .fill = 'x',
            .tail = "2026-10-09",
            .found = true,
        },
    };
    const js::validator validator;
    const given_memory memory;
    js::registry registry(memory.schema_alloc);
    const js::compile_options options{.registry = &registry};
    (void)validator.compile(boost::json::object(), options, memory.schema_alloc);
    for (const pattern_case& c : cases) {
        const boost::json::value source = boost::json::object{{"pattern", c.pattern}};
        std::size_t before = global_allocations;
        counting = true;
        const auto schema = validator.compile(source, options, memory.schema_alloc);
        counting = false;
        const std::size_t by_compile = global_allocations - before;
        // the program, most for the one that looks ahead twice
        BOOST_TEST_LE(by_compile, 24U);
        if (!BOOST_TEST(schema.has_value())) {
            continue;
        }
        for (const std::size_t size : {std::size_t{1024}, std::size_t{102400}}) {
            const boost::json::value subject(std::string(size - c.tail.size(), c.fill) +
                                             std::string(c.tail));
            before = global_allocations;
            counting = true;
            const bool valid =
                schema->is_valid(subject, js::validate_options(), memory.validation_alloc);
            counting = false;
            const std::size_t by_search = global_allocations - before;
            std::printf("%s: %zu global allocations to compile, %zu to search %zu bytes\n",
                        c.pattern.c_str(), by_compile, by_search, size);
            BOOST_TEST_EQ(valid, c.found);
            BOOST_TEST_LE(by_search, std::size_t{BOOST_REGEX_MAX_BLOCKS});
        }
    }
    BOOST_TEST_EQ(memory.validation.live, 0U);
}

struct copying_traits : js::default_traits {
    using regex_policy = js::per_thread_copy<js::boost_regex>;
};

// The stated exception of `per_thread_copy`: a thread's copy of a pattern is on the program's heap,
// made by its first search of the pattern and kept for the next.
void a_thread_s_copies_are_the_program_s() {
    const js::basic_validator<copying_traits, js::draft2020_12> validator;
    const given_memory memory;
    const auto schema = validator.compile(
        boost::json::parse(R"({"pattern": "^[a-z]+$"})"),
        {.accept_dangerous_regex = js::regex_danger::unsynchronised}, memory.schema_alloc);
    if (!BOOST_TEST(schema.has_value())) {
        return;
    }
    const boost::json::value subject = "abc";
    std::array<std::size_t, 2> by_search{};
    for (std::size_t& count : by_search) {
        const std::size_t before = global_allocations;
        counting = true;
        const bool valid = schema->is_valid(subject, js::basic_validate_options<copying_traits>(),
                                            memory.validation_alloc);
        counting = false;
        count = global_allocations - before;
        BOOST_TEST(valid);
    }
    BOOST_TEST_GT(by_search[0], by_search[1]);
    BOOST_TEST_LE(by_search[0], by_search[1] + 24U);  // a pattern's compile
}

}  // namespace

int main() {
    emitting_allocates_nothing_globally();
    resolving_allocates_nothing();
    flag_frames_start_inline();
    content_allocates_nothing_globally();
    patterns_on_long_subjects();
    a_thread_s_copies_are_the_program_s();
    for (const dialect_samples& each : dialects) {
        the_suite_of(each);
    }
    return boost::report_errors();
}
