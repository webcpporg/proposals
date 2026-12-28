// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// What a validation answers when its storage runs out, at each allocation it makes: `validate` the
// error `not_enough_memory` and never an outcome, `is_valid` false, and everything given back.

#include <webcpp/json_schema.hpp>

#include "require.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/json/array.hpp>
#include <boost/json/object.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/serialize.hpp>
#include <boost/json/value.hpp>
#include <boost/system/result.hpp>

#include <array>
#include <cstddef>
#include <limits>
#include <memory_resource>
#include <new>
#include <string>
#include <string_view>
#include <utility>

namespace js = webcpp::json_schema;

namespace {

const js::validator validator;

// Refuses one allocation, the one after `left` others, or every one from it on.
class refusing_resource final : public std::pmr::memory_resource {
public:
    refusing_resource(std::size_t left, bool once) : left_(left), once_(once) {}

    std::size_t live = 0;
    bool refused = false;

    // Refuses nothing more.
    void relent() noexcept { left_ = std::numeric_limits<std::size_t>::max(); }

private:
    void* do_allocate(std::size_t bytes, std::size_t alignment) override {
        if (left_ == 0) {
            refused = true;
            if (once_) {
                relent();
            }
            throw std::bad_alloc();
        }
        --left_;
        void* const place = std::pmr::new_delete_resource()->allocate(bytes, alignment);
        live += bytes;
        return place;
    }

    void do_deallocate(void* p, std::size_t bytes, std::size_t alignment) override {
        live -= bytes;
        std::pmr::new_delete_resource()->deallocate(p, bytes, alignment);
    }

    [[nodiscard]] bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override {
        return this == &other;
    }

    std::size_t left_;
    bool once_;
};

using keyword = js::basic_user_keyword<js::default_traits>;
using vocabulary = js::basic_vocabulary<js::default_traits>;
using allocator = std::pmr::polymorphic_allocator<std::byte>;

js::schema compiled(std::string_view text, const js::compile_options& options = {}) {
    auto schema = validator.compile(boost::json::parse(text), options);
    webcpp::test::require(BOOST_TEST(schema.has_value()));
    return *std::move(schema);
}

std::string report(const js::outcome& outcome) {
    return boost::json::serialize(*outcome.to_json(js::output_format::basic));
}

// Refuses each allocation of a validation in turn, until one makes them all; gives how many it
// makes. An allocation refused is never an outcome, not even an invalid one.
std::size_t refuse_validate(const js::schema& s, const boost::json::value& instance,
                            const js::validate_options& options, bool once) {
    const std::string expected = report(*s.validate(instance, options));
    for (std::size_t n = 0;; ++n) {
        refusing_resource memory(n, once);
        {
            const auto outcome = s.validate(instance, options, allocator(&memory));
            if (!memory.refused) {
                memory.relent();
                BOOST_TEST(outcome.has_value() && report(*outcome) == expected);
                return n;
            }
            webcpp::test::require(BOOST_TEST(outcome.has_error()));
            BOOST_TEST(outcome.error().code == js::errc::not_enough_memory);
            BOOST_TEST(outcome.error().where.empty() && outcome.error().what.empty());
        }
        BOOST_TEST_EQ(memory.live, 0U);
    }
}

// The same of `is_valid`, which answers false.
std::size_t refuse_is_valid(const js::schema& s, const boost::json::value& instance,
                            const js::validate_options& options, bool once) {
    const bool expected = s.is_valid(instance, options);
    for (std::size_t n = 0;; ++n) {
        refusing_resource memory(n, once);
        const bool valid = s.is_valid(instance, options, allocator(&memory));
        BOOST_TEST_EQ(memory.live, 0U);
        if (!memory.refused) {
            BOOST_TEST_EQ(valid, expected);
            return n;
        }
        BOOST_TEST(!valid);
    }
}

// Refuses each allocation of both. `flag_allocates` says that `is_valid` makes one at all.
void refuse(const js::schema& s, const boost::json::value& instance, bool flag_allocates,
            const js::validate_options& options = {}) {
    for (const bool once : {true, false}) {
        BOOST_TEST_GT(refuse_validate(s, instance, options, once), 0U);
        BOOST_TEST_EQ(refuse_is_valid(s, instance, options, once) != 0, flag_allocates);
    }
}

boost::json::value nested(std::size_t depth, boost::json::value inner) {
    for (std::size_t i = 0; i < depth; ++i) {
        boost::json::array around;
        around.push_back(std::move(inner));
        inner = std::move(around);
    }
    return inner;
}

// The stacks past their inline buffers, the record, and the annotations.
void what_nests() {
    const js::schema s =
        compiled(R"({"title": "t", "type": ["array", "null"], "items": {"$ref": "#"}})");
    refuse(s, nested(40, nullptr), true);
    refuse(s, nested(40, 1), true);
    refuse(s, nested(40, nullptr), true, {.what = js::collect::everything});
}

// A second run, and the verdict of `is_valid`, which `validate` asks for at a limit: a refusal in
// it is no verdict.
void what_runs_again() {
    refuse(compiled(R"({"anyOf": [{"type": "null"}, {"required": ["a", "b"]}]})"),
           boost::json::object{}, false);
    const js::schema s = compiled(R"({
        "$ref": "#/$defs/any",
        "$defs": {"any": {"not": {"items": {"$ref": "#/$defs/any"}}}}
    })");
    refuse(s, nested(41, nullptr), true, {.max_depth = 40});
}

// A decoded document, which its errors keep.
void what_is_decoded() {
    const js::schema s = compiled(R"({"items": {
        "contentEncoding": "base64",
        "contentMediaType": "application/json",
        "contentSchema": {"items": {"type": "string"}}
    }})",
                                  {.content_assertion = true});
    // ["a"] and [1]
    refuse(s, boost::json::array{"WyJhIl0="}, true);
    refuse(s, boost::json::array{"WyJhIl0=", "WzFd", "WzFd"}, true);
}

// What a search keeps, past its buffer: an allocation refused is not a runaway search.
void what_is_searched() {
    const js::schema s = compiled(R"({"pattern": "^(a)(b)(c)(d)(e)(f)(g)(h)\\1$"})");
    refuse(s, "abcdefgha", true);
    refuse(s, "abcdefghb", true);
}

// What the names, the marks and a format's check take.
void what_is_scratch() {
    boost::json::object many;
    for (int i = 0; i < 600; ++i) {
        many.emplace(std::to_string(i), i);
    }
    refuse(compiled(R"({"minProperties": 1, "unevaluatedProperties": {"type": "integer"}})"), many,
           true);
    refuse(compiled(R"({"propertyNames": {"maxLength": 3}})"),
           boost::json::object{{std::string(400, 'n'), 1}}, true);
    std::string iri = "http://example.com/";
    for (int i = 0; i < 600; ++i) {
        iri += "\xC3\xA9";
    }
    refuse(compiled(R"({"format": "iri"})", {.format_assertion = true}), boost::json::value(iri),
           true);
}

// A user's function that runs out of memory is the same: json_schema cannot tell whose it was.
void what_a_user_keyword_asks() {
    const std::array keywords{
        keyword{
            .name = "x-a",
            .check = [](const boost::json::value&) { return boost::system::result<void>{}; },
            .validate = [](const js::user_call&) -> boost::system::result<bool> {
                throw std::bad_alloc();
            },
        },
    };
    const std::array v{vocabulary{.uri = "urn:v", .keywords = keywords}};
    const js::schema s = compiled(R"({"x-a": 1})", {.vocabularies = v});
    BOOST_TEST(!s.is_valid(nullptr));
    const auto outcome = s.validate(nullptr);
    BOOST_TEST(outcome.has_error() && outcome.error().code == js::errc::not_enough_memory);
}

// Compiles of the policy below, and whether its searches run out of memory.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): the policy's counter.
std::size_t compiles = 0;
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): the policy's switch.
bool exhausted = false;

// A policy that finds every pattern, or throws as one whose memory runs out.
struct exhaustible {
    static constexpr js::regex_engine_limits limits{};
    static constexpr js::regex_thread_safety threading{};
    static constexpr js::feature_table features{};

    template <class Allocator>
    struct compiled {};

    template <class Allocator>
    static boost::system::result<compiled<Allocator>> compile(std::string_view /*text*/,
                                                              const Allocator& /*allocator*/,
                                                              std::size_t /*step_budget*/) {
        ++compiles;
        return compiled<Allocator>{};
    }

    template <class Allocator, class ValidationAlloc>
    static js::match_result search(const compiled<Allocator>& /*re*/, std::string_view /*text*/,
                                   const ValidationAlloc& /*allocator*/) {
        if (exhausted) {
            throw std::bad_alloc();
        }
        return js::match_result::found;
    }
};

static_assert(js::regex_policy<exhaustible, allocator, allocator>);

// A search that throws gives its copy back: the next one finds a free copy and compiles none.
void what_a_pool_lent() {
    using policy = js::pool<exhaustible, 2>;
    const auto re = policy::compile("a", allocator(), 0);
    webcpp::test::require(BOOST_TEST(re.has_value()));
    BOOST_TEST_EQ(compiles, 2U);
    exhausted = true;
    for (int i = 0; i < 2; ++i) {
        BOOST_TEST_THROWS((void)policy::search(*re, "a", allocator()), std::bad_alloc);
    }
    exhausted = false;
    BOOST_TEST(policy::search(*re, "a", allocator()) == js::match_result::found);
    BOOST_TEST_EQ(compiles, 2U);
}

}  // namespace

int main() {
    what_nests();
    what_runs_again();
    what_is_decoded();
    what_is_searched();
    what_is_scratch();
    what_a_user_keyword_asks();
    what_a_pool_lent();
    return boost::report_errors();
}
