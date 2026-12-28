// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The regex policy's concept and what json_schema judges a backend by: the judgment of a pattern's
// features against a table, the limits and the thread strategy, the words of a refusal, the clamp
// of the nesting, and the three wrappers. A test policy of its own stands for a backend: it
// "compiles" by keeping the text and "searches" for it as a substring, counting its compiles.

#include <webcpp/json_schema/detail/compiler/compile.hpp>
#include <webcpp/json_schema/detail/compiler/explain.hpp>
#include <webcpp/json_schema/detail/regex/judge.hpp>
#include <webcpp/json_schema/regex/regex_policy.hpp>
#include <webcpp/json_schema/regex/wrappers.hpp>
#include <webcpp/json_schema/validator/validator.hpp>

#include <webcpp/lexical/regex/features.hpp>
#include <webcpp/lexical/regex/walk.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>
#include <boost/system/errc.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <memory_resource>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace js = webcpp::json_schema;
namespace e = webcpp::lexical::ecma262;
namespace judge = webcpp::json_schema::detail::regex;
using f = webcpp::lexical::ecma262::feature;

// Outside the unnamed namespace: its members are declared and never defined, which a template
// of internal linkage may not be without a warning.
namespace regex_policy_test {

/** A policy that states no feature table; only the concept reads it, so nothing is defined. */
// NOLINTNEXTLINE(misc-use-internal-linkage): see the namespace's comment.
struct no_table {
    static constexpr js::regex_engine_limits limits{};
    static constexpr js::regex_thread_safety threading{};

    template <class Allocator>
    struct compiled {};

    template <class Allocator>
    static boost::system::result<compiled<Allocator>> compile(std::string_view text,
                                                              const Allocator& allocator,
                                                              std::size_t budget);

    template <class Allocator, class ValidationAlloc>
    static js::match_result search(const compiled<Allocator>& re, std::string_view text,
                                   const ValidationAlloc& allocator);
};

}  // namespace regex_policy_test

namespace {
/** Compiles counted by the test policy, on every thread. */
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): the policy's counter.
std::size_t compiles = 0;

/** A table where `core` alone is verified. */
constexpr js::feature_table core_only = [] {
    js::feature_table t;
    t.status[static_cast<std::size_t>(f::core)] = js::feature_status::verified;
    return t;
}();

/**
 The test policy: a "pattern" is its text, kept in the schema's allocator, found as a substring.
 `refuse` is refused, as a backend refuses what it cannot run.
*/
template <js::regex_engine_limits Limits =
              js::regex_engine_limits{.time = true, .heap = true, .stack = true},
          bool Proven = true>
struct substring {
    static constexpr js::regex_engine_limits limits = Limits;
    static constexpr js::regex_thread_safety threading{
        .strategy = js::regex_threading::shared,
        .proven = Proven,
    };
    static constexpr js::feature_table features = core_only;

    template <class Allocator>
    struct compiled {
        std::basic_string<char, std::char_traits<char>,
                          typename std::allocator_traits<Allocator>::template rebind_alloc<char>>
            text;
    };

    template <class Allocator>
    static boost::system::result<compiled<Allocator>> compile(std::string_view text,
                                                              const Allocator& allocator,
                                                              std::size_t /*step_budget*/) {
        ++compiles;
        if (text == "refuse") {
            return boost::system::errc::make_error_code(boost::system::errc::not_supported);
        }
        return compiled<Allocator>{.text = {text.begin(), text.end(), allocator}};
    }

    template <class Allocator, class ValidationAlloc>
    static js::match_result search(const compiled<Allocator>& re, std::string_view text,
                                   const ValidationAlloc& /*allocator*/) {
        return text.find(re.text) == std::string_view::npos ? js::match_result::not_found
                                                            : js::match_result::found;
    }
};

using heap = std::allocator<std::byte>;
using pmr = std::pmr::polymorphic_allocator<std::byte>;

static_assert(js::regex_policy<substring<>, heap, heap>);
static_assert(js::regex_policy<substring<>, pmr, heap>);
static_assert(!js::regex_policy<regex_policy_test::no_table, heap, heap>);
static_assert(js::regex_policy<js::serialised<substring<>>, pmr, pmr>);
static_assert(js::regex_policy<js::pool<substring<>>, pmr, heap>);
static_assert(js::regex_policy<js::per_thread_copy<substring<>>, pmr, pmr>);

/** The features lexical's report finds in `pattern`. */
e::features features_of(std::string_view pattern) {
    std::array<e::group_facts, 8> scratch{};
    return e::report_features(pattern, scratch).found;
}

void a_table_nobody_filled_verifies_nothing() {
    constexpr js::feature_table empty;
    BOOST_TEST(empty.of(f::core) == js::feature_status::not_measured);
    const judge::judgment j =
        judge::judge(features_of("a"), empty, substring<>::limits, substring<>::threading);
    BOOST_TEST(j.unverified.has(f::core));
    BOOST_TEST(j.dangers == js::regex_danger::unverified);
}

void features_are_judged_against_the_table() {
    js::feature_table t = core_only;
    t.status[static_cast<std::size_t>(f::lookbehind_variable)] = js::feature_status::not_measured;
    t.status[static_cast<std::size_t>(f::quantifier_lazy)] = js::feature_status::wrong;
    t.status[static_cast<std::size_t>(f::lookbehind_unbounded)] = js::feature_status::refused;
    const js::regex_engine_limits all{.time = true, .heap = true, .stack = true};
    const js::regex_thread_safety proven{.strategy = js::regex_threading::shared, .proven = true};

    const judge::judgment variable = judge::judge(features_of("(?<=ab?)c"), t, all, proven);
    BOOST_TEST(variable.dangers == js::regex_danger::unverified);
    BOOST_TEST(variable.unverified.has(f::lookbehind_variable));
    BOOST_TEST(variable.refused.empty());

    const judge::judgment lazy = judge::judge(features_of("a+?"), t, all, proven);
    BOOST_TEST(lazy.unverified.has(f::quantifier_lazy));

    const judge::judgment unbounded = judge::judge(features_of("(?<=\\$\\d*)x"), t, all, proven);
    BOOST_TEST(unbounded.refused.has(f::lookbehind_unbounded));

    const judge::judgment plain = judge::judge(features_of("ab"), t, all, proven);
    BOOST_TEST(plain.dangers == js::regex_danger::none);
    BOOST_TEST(plain.refused.empty() && plain.unverified.empty());
}

void the_backend_s_limits_and_threads_are_reasons_of_their_own() {
    const judge::judgment no_stack = judge::judge<
        substring<js::regex_engine_limits{.time = true, .heap = true, .stack = false}>>(
        features_of("ab"));
    BOOST_TEST(no_stack.dangers == js::regex_danger::unbounded);
    const judge::judgment unproven = judge::judge<
        substring<js::regex_engine_limits{.time = true, .heap = true, .stack = true}, false>>(
        features_of("ab"));
    BOOST_TEST(unproven.dangers == js::regex_danger::unsynchronised);
    constexpr js::regex_engine_limits no_limits;
    const judge::judgment both = judge::judge<substring<no_limits, false>>(features_of("a.b"));
    BOOST_TEST(both.dangers == (js::regex_danger::unverified | js::regex_danger::unbounded |
                                js::regex_danger::unsynchronised));
    // Accepting one reason leaves the others.
    BOOST_TEST(js::without(both.dangers, js::regex_danger::unbounded) ==
               (js::regex_danger::unverified | js::regex_danger::unsynchronised));
    BOOST_TEST((both.dangers & js::regex_danger::unbounded) == js::regex_danger::unbounded);
}

void the_words_of_a_refusal() {
    e::features unverified;
    unverified.set(f::lookbehind_variable).set(f::quantifier_lazy);
    judge::words w;
    judge::append_dangers(w, js::regex_danger::unverified | js::regex_danger::unsynchronised,
                          unverified);
    BOOST_TEST_EQ(std::string(w),
                  "unverified: lookbehind_variable, quantifier_lazy; unsynchronised");
    judge::words u;
    judge::append_dangers(u, js::regex_danger::unbounded, {});
    BOOST_TEST_EQ(std::string(u), "unbounded");

    BOOST_TEST_EQ(std::string(judge::pattern_and_reason("(?<=ab?)c", "")), "(?<=ab?)c");
    BOOST_TEST_EQ(std::string(judge::pattern_and_reason("(?<=ab?)c", "unbounded")),
                  "(?<=ab?)c (unbounded)");
    // A long pattern is cut so that its reason stays whole, never inside a UTF-8 sequence.
    std::string long_pattern(300, 'a');
    long_pattern.replace(200, 2, "\xC3\xA9");
    const judge::words cut = judge::pattern_and_reason(long_pattern, "unsynchronised");
    BOOST_TEST_EQ(cut.size(), 256U);
    BOOST_TEST(std::string_view(cut).ends_with("... (unsynchronised)"));
    BOOST_TEST(std::string_view(cut).starts_with(std::string(200, 'a')));
    const std::string reason(300, 'r');
    const judge::words both = judge::pattern_and_reason("p", reason);
    BOOST_TEST(std::string_view(both).starts_with("p (rrr"));
    BOOST_TEST(std::string_view(both).ends_with("...)"));
}

void the_limits_and_the_clamp_are_said() {
    const js::regex_limits asked{.max_length = 4, .max_nesting = 32};
    const e::walk_result too_long = e::walk("abcde", e::limits{.max_length = 4, .max_nesting = 32});
    BOOST_TEST(too_long.verdict == e::verdict::too_long);
    BOOST_TEST_EQ(std::string(judge::beyond_limits(too_long, asked)),
                  "longer than regex_limits.max_length, 4 bytes");

    const std::string deep_40 = std::string(40, '(') + "a" + std::string(40, ')');
    const e::walk_result deep = e::walk(deep_40, e::limits{.max_nesting = 32});
    BOOST_TEST(deep.verdict == e::verdict::beyond_bounds);
    BOOST_TEST_EQ(std::string(judge::beyond_limits(deep, js::regex_limits{})),
                  "nested past regex_limits.max_nesting, 32");

    // 100 asked: lexical clamps it to its ceiling of 64, and a pattern 70 deep says so.
    const std::string deep_70 = std::string(70, '(') + "a" + std::string(70, ')');
    const js::regex_limits hundred{.max_nesting = 100};
    const e::walk_result clamped = e::walk(deep_70, e::limits{.max_nesting = 100});
    BOOST_TEST(clamped.verdict == e::verdict::beyond_bounds);
    BOOST_TEST_EQ(clamped.nesting_applied, 64U);
    BOOST_TEST_EQ(std::string(judge::beyond_limits(clamped, hundred)),
                  "nested past lexical's ceiling of 64; regex_limits.max_nesting 100 was clamped "
                  "to it");
}

void serialised_searches_as_the_policy_does() {
    using policy = js::serialised<substring<>>;
    static_assert(policy::threading.proven);
    static_assert(policy::threading.strategy == js::regex_threading::serialised);
    const auto re = policy::compile("bc", heap(), 0);
    BOOST_TEST(re.has_value());
    BOOST_TEST(policy::search(*re, "abcd", heap()) == js::match_result::found);
    BOOST_TEST(policy::search(*re, "abd", heap()) == js::match_result::not_found);
    BOOST_TEST(!policy::compile("refuse", heap(), 0).has_value());
}

void a_pool_lends_its_copies_and_compiles_past_them() {
    using policy = js::pool<substring<>, 2>;
    static_assert(!policy::threading.proven);
    std::pmr::monotonic_buffer_resource schema;
    compiles = 0;
    const auto re = policy::compile("bc", pmr(&schema), 0);
    BOOST_TEST(re.has_value());
    BOOST_TEST_EQ(compiles, 2U);
    BOOST_TEST(policy::search(*re, "abc", heap()) == js::match_result::found);
    BOOST_TEST_EQ(compiles, 2U);  // a free copy: nothing compiled
    // Both copies busy: the third search compiles its own, in the validation's allocator.
    const auto first = re->take();
    const auto second = re->take();
    BOOST_TEST(first.has_value() && second.has_value() && !re->take().has_value());
    BOOST_TEST(policy::search(*re, "xbcx", heap()) == js::match_result::found);
    BOOST_TEST_EQ(compiles, 3U);
    if (first && second) {
        re->give_back(*first);
        re->give_back(*second);
    }
    BOOST_TEST(policy::search(*re, "b", heap()) == js::match_result::not_found);
    BOOST_TEST_EQ(compiles, 3U);
    BOOST_TEST(!policy::compile("refuse", pmr(&schema), 0).has_value());
}

void a_thread_keeps_its_copies() {
    using policy = js::per_thread_copy<substring<>, 2>;
    static_assert(policy::threading.strategy == js::regex_threading::per_thread_copy);
    compiles = 0;
    const auto a = policy::compile("a", heap(), 0);
    const auto b = policy::compile("b", heap(), 0);
    const auto c = policy::compile("c", heap(), 0);
    BOOST_TEST(a.has_value() && b.has_value() && c.has_value());
    BOOST_TEST_EQ(compiles, 3U);  // each checked once
    BOOST_TEST(policy::search(*a, "xa", heap()) == js::match_result::found);
    BOOST_TEST(policy::search(*a, "xb", heap()) == js::match_result::not_found);
    BOOST_TEST_EQ(compiles, 4U);  // the thread's copy of a, once
    BOOST_TEST(policy::search(*b, "b", heap()) == js::match_result::found);
    BOOST_TEST_EQ(compiles, 5U);
    // Two slots: c replaces the least recently used, a; b is kept.
    BOOST_TEST(policy::search(*c, "c", heap()) == js::match_result::found);
    BOOST_TEST(policy::search(*b, "b", heap()) == js::match_result::found);
    BOOST_TEST_EQ(compiles, 6U);
    BOOST_TEST(policy::search(*a, "a", heap()) == js::match_result::found);
    BOOST_TEST_EQ(compiles, 7U);
    // Two patterns of one text are two identities: neither is taken for the other.
    BOOST_TEST_NE(a->identity(), policy::compile("a", heap(), 0)->identity());
}

// A copy that a search compiles is work of the validation: the search says it, 16 steps for each
// byte of the pattern and for 32 more when the policy does not say its own.
void a_copy_a_search_compiles_counts() {
    constexpr std::uint64_t compiling = std::uint64_t{16} * (32 + 3);
    std::uint64_t taken = 0;
    using per_thread = js::per_thread_copy<substring<>, 1>;
    const auto one = per_thread::compile("one", heap(), 0);
    const auto two = per_thread::compile("two", heap(), 0);
    BOOST_TEST(per_thread::search(*one, "is one", heap(), taken) == js::match_result::found);
    BOOST_TEST_EQ(taken, compiling + 6);
    BOOST_TEST(per_thread::search(*one, "is one", heap(), taken) == js::match_result::found);
    BOOST_TEST_EQ(taken, 6U);  // the thread has the copy
    BOOST_TEST(per_thread::search(*two, "is", heap(), taken) == js::match_result::not_found);
    BOOST_TEST_EQ(taken, compiling + 2);
    BOOST_TEST(per_thread::search(*one, "is", heap(), taken) == js::match_result::not_found);
    BOOST_TEST_EQ(taken, compiling + 2);  // the one slot was taken

    using pool = js::pool<substring<>, 1>;
    const auto pooled = pool::compile("one", heap(), 0);
    BOOST_TEST(pool::search(*pooled, "is one", heap(), taken) == js::match_result::found);
    BOOST_TEST_EQ(taken, 6U);
    const auto busy = pooled->take();
    BOOST_TEST(busy.has_value());
    BOOST_TEST(pool::search(*pooled, "is one", heap(), taken) == js::match_result::found);
    BOOST_TEST_EQ(taken, compiling + 6);
}

/** The test policy with a table where lookbehind_variable is not measured and
    lookbehind_unbounded refused. */
struct partly_verified : substring<> {
    static constexpr js::feature_table features = [] {
        js::feature_table t;
        for (std::size_t n = 0; n < e::feature_count; ++n) {
            t.status[n] = js::feature_status::verified;
        }
        t.status[static_cast<std::size_t>(f::lookbehind_variable)] =
            js::feature_status::not_measured;
        t.status[static_cast<std::size_t>(f::lookbehind_unbounded)] = js::feature_status::refused;
        return t;
    }();
};

/** The same, unbounded and unsynchronised too. */
struct unsafe : partly_verified {
    static constexpr js::regex_engine_limits limits{.time = true, .heap = true, .stack = false};
    static constexpr js::regex_thread_safety threading{
        .strategy = js::regex_threading::shared,
        .proven = false,
    };
};

static_assert(js::regex_policy<partly_verified, pmr, pmr>);
static_assert(js::regex_policy<unsafe, pmr, pmr>);

template <class Policy>
struct traits_of : js::default_traits {
    using regex_policy = Policy;
};

/** What compiling `schema` with `Policy` gives: the plan's text, or the refusal. */
template <class Policy>
struct compiled_with {
    std::string text;
    /** The refusal's code; none when the schema compiled. */
    std::optional<js::errc> code;
    std::string where;
    std::string what;
};

template <class Policy>
compiled_with<Policy> compile_with(std::string_view schema,
                                   js::basic_compile_options<traits_of<Policy>> options = {}) {
    static const js::basic_validator<traits_of<Policy>, js::draft2020_12> validator;
    const auto document = validator.load(boost::json::parse(schema));
    compiled_with<Policy> out;
    if (!BOOST_TEST(document.has_value())) {
        return out;
    }
    const auto plan = js::detail::compile_plan(*document, {}, options);
    if (!plan) {
        out.code = static_cast<js::errc>(plan.error().code.value());
        out.where = std::string(plan.error().where);
        out.what = std::string(plan.error().what);
        return out;
    }
    std::pmr::monotonic_buffer_resource scratch;
    out.text =
        std::string(js::detail::explain(*document, *plan, js::detail::plan_list::flag, scratch));
    return out;
}

void invalid_comes_before_any_backend() {
    compiles = 0;
    const auto r = compile_with<partly_verified>(R"({"pattern": "(?<=xa+)b\\2"})");
    BOOST_TEST(r.code == js::errc::invalid_regex);
    BOOST_TEST_EQ(r.what, "(?<=xa+)b\\2");
    BOOST_TEST_EQ(compiles, 0U);  // the policy never saw it
}

void a_refused_feature_and_the_limits_are_unsupported() {
    compiles = 0;
    const auto refused = compile_with<partly_verified>(R"({"pattern": "(?<=\\$\\d*)x"})");
    BOOST_TEST(refused.code == js::errc::unsupported_regex);
    BOOST_TEST_EQ(refused.where, "/pattern");
    BOOST_TEST_EQ(refused.what, "(?<=\\$\\d*)x (the backend refuses lookbehind_unbounded)");
    BOOST_TEST_EQ(compiles, 0U);

    js::basic_compile_options<traits_of<partly_verified>> hundred;
    hundred.regex_limits.max_nesting = 100;
    const std::string deep_70 = std::string(70, '(') + "a" + std::string(70, ')');
    const auto clamped =
        compile_with<partly_verified>(R"({"pattern": ")" + deep_70 + R"("})", hundred);
    BOOST_TEST(clamped.code == js::errc::unsupported_regex);
    BOOST_TEST(
        clamped.what.ends_with("(nested past lexical's ceiling of 64; "
                               "regex_limits.max_nesting 100 was clamped to it)"));

    js::basic_compile_options<traits_of<partly_verified>> short_ones;
    short_ones.regex_limits.max_length = 3;
    const auto too_long = compile_with<partly_verified>(R"({"pattern": "abcd"})", short_ones);
    BOOST_TEST(too_long.code == js::errc::unsupported_regex);
    BOOST_TEST_EQ(too_long.what, "abcd (longer than regex_limits.max_length, 3 bytes)");

    // The backend's own refusal, after every judgment.
    const auto by_backend =
        compile_with<partly_verified>(R"({"patternProperties": {"refuse": true}})");
    BOOST_TEST(by_backend.code == js::errc::unsupported_regex);
    BOOST_TEST_EQ(by_backend.where, "/patternProperties/refuse");
    BOOST_TEST(by_backend.what.starts_with("refuse ("));
}

void a_text_is_compiled_once() {
    compiles = 0;
    const auto r = compile_with<partly_verified>(
        R"({"pattern": "ab", "items": {"pattern": "ab"}, "patternProperties": {"ab": true}})");
    BOOST_TEST(r.code == std::nullopt);
    BOOST_TEST_EQ(compiles, 1U);
}

void each_reason_is_accepted_apart() {
    const std::string schema = R"({"pattern": "(?<=ab?)c"})";
    const auto unverified = compile_with<partly_verified>(schema);
    BOOST_TEST(unverified.code == js::errc::dangerous_regex);
    BOOST_TEST_EQ(unverified.what, "(?<=ab?)c (dangerous: unverified: lookbehind_variable)");

    js::basic_compile_options<traits_of<partly_verified>> accept;
    accept.accept_dangerous_regex = js::regex_danger::unverified;
    const auto accepted = compile_with<partly_verified>(schema, accept);
    BOOST_TEST(accepted.code == std::nullopt);
    BOOST_TEST(accepted.text.ends_with(
        "dangerous regex 0 \"(?<=ab?)c\" ; unverified: lookbehind_variable\n"));

    // Unbounded and unsynchronised are the backend's, for every pattern, and accepted apart.
    const auto all = compile_with<unsafe>(schema);
    BOOST_TEST_EQ(
        all.what,
        "(?<=ab?)c (dangerous: unverified: lookbehind_variable; unbounded; unsynchronised)");
    js::basic_compile_options<traits_of<unsafe>> one;
    one.accept_dangerous_regex = js::regex_danger::unbounded;
    const auto still = compile_with<unsafe>(schema, one);
    BOOST_TEST(still.code == js::errc::dangerous_regex);
    BOOST_TEST_EQ(still.what,
                  "(?<=ab?)c (dangerous: unverified: lookbehind_variable; unsynchronised)");
    js::basic_compile_options<traits_of<unsafe>> every;
    every.accept_dangerous_regex = js::regex_danger::unverified | js::regex_danger::unbounded |
                                   js::regex_danger::unsynchronised;
    const auto compiled = compile_with<unsafe>(
        R"({"pattern": "ab", "patternProperties": {"(?<=ab?)c": true}})", every);
    BOOST_TEST(compiled.code == std::nullopt);
    BOOST_TEST(compiled.text.ends_with(
        "dangerous regex 0 \"ab\" ; unbounded; unsynchronised\n"
        "dangerous regex 1 \"(?<=ab?)c\" ; unverified: lookbehind_variable; "
        "unbounded; unsynchronised\n"));
}

// An accepted dangerous pattern's note is one line, its pattern a JSON string.
void a_dangerous_note_is_one_line() {
    js::basic_compile_options<traits_of<partly_verified>> accept;
    accept.accept_dangerous_regex = js::regex_danger::unverified;
    const auto r = compile_with<partly_verified>(R"({"pattern": "(?<=a\nb?)c"})", accept);
    BOOST_TEST(r.code == std::nullopt);
    BOOST_TEST(
        r.text.ends_with("dangerous regex 0 \"(?<=a\\nb?)c\" ; unverified: lookbehind_variable\n"));
}

void explain_notes_the_clamp_once() {
    js::basic_compile_options<traits_of<partly_verified>> hundred;
    hundred.regex_limits.max_nesting = 100;
    const auto r = compile_with<partly_verified>(
        R"json({"pattern": "((a))", "patternProperties": {"b": true}})json", hundred);
    BOOST_TEST(r.code == std::nullopt);
    BOOST_TEST(
        r.text.ends_with("regex_limits.max_nesting 100 clamped to lexical's ceiling of 64\n"));
    const auto plain = compile_with<partly_verified>(R"json({"pattern": "((a))"})json");
    BOOST_TEST(plain.text.find("clamped") == std::string::npos);
}

}  // namespace

int main() {
    a_table_nobody_filled_verifies_nothing();
    features_are_judged_against_the_table();
    the_backend_s_limits_and_threads_are_reasons_of_their_own();
    the_words_of_a_refusal();
    the_limits_and_the_clamp_are_said();
    serialised_searches_as_the_policy_does();
    a_pool_lends_its_copies_and_compiles_past_them();
    a_thread_keeps_its_copies();
    a_copy_a_search_compiles_counts();
    invalid_comes_before_any_backend();
    a_refused_feature_and_the_limits_are_unsupported();
    a_text_is_compiled_once();
    each_reason_is_accepted_apart();
    a_dangerous_note_is_one_line();
    explain_notes_the_clamp_once();
    return boost::report_errors();
}
