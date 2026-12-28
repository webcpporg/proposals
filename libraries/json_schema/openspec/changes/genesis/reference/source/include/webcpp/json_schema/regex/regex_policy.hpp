// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 What a regex policy provides: a pattern compiled once, in the schema's allocator, with a step
 budget, and searched in the validation's; and what json_schema judges it by: the limits it
 proves, its thread strategy, and its table of lexical's features.

 @see "Regular expressions", in the guide.
*/
#ifndef WEBCPP_JSON_SCHEMA_REGEX_REGEX_POLICY_HPP
#define WEBCPP_JSON_SCHEMA_REGEX_REGEX_POLICY_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/lexical/regex/features.hpp>
#include <webcpp/lexical/regex/walk.hpp>

#include <boost/system/result.hpp>

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace webcpp::json_schema {

/**
 What a search answers: found, not found, or stopped by one of the backend's limits.

 @see "Regular expressions", in the guide.
*/
enum class match_result : std::uint8_t {
    /** The pattern matches somewhere in the text. */
    found,
    /** It matches nowhere. */
    not_found,
    /** A runaway search, stopped: the keyword fails with the limit's error. */
    limit,
};

/**
 The limits a backend proves, each enforced inside its engine, in the engine's own unit, and each
 ending a search as `match_result::limit` without an exception.

 A backend that lacks one is "dangerous: unbounded".

 @see "Regular expressions", in the guide.
*/
struct regex_engine_limits {
    /** A bound on the time of a search: the step budget. */
    bool time = false;
    /** A ceiling on what a search allocates. */
    bool heap = false;
    /** A bound on the native stack a search takes. */
    bool stack = false;

    /**
     Whether all three are proven.

     @return `true` when `time`, `heap` and `stack` all are.
    */
    [[nodiscard]] constexpr bool all() const noexcept { return time && heap && stack; }
};

/**
 How a backend lets several threads search one compiled pattern, which a compiled schema shared
 between threads needs.

 @see "Regular expressions", in the guide.
*/
enum class regex_threading : std::uint8_t {
    /** A compiled pattern is searched from any thread at once, as it is. */
    shared,
    /** Each search takes its own scratch, and the compiled pattern is read only. */
    per_call,
    /** Each thread searches its own copy, compiled again from the text. */
    per_thread_copy,
    /** Each search borrows a copy from a pool, compiled again from the text. */
    pool,
    /** One search at a time, behind a mutex. */
    serialised,
};

/**
 A backend's thread strategy and whether json_schema's threads test, under ThreadSanitizer and
 AddressSanitizer, proves it.

 An unproven strategy is "dangerous: unsynchronised".

 @see "Regular expressions", in the guide.
*/
struct regex_thread_safety {
    /** The strategy. */
    regex_threading strategy = regex_threading::serialised;
    /** Whether the threads test proves it. */
    bool proven = false;
};

/**
 What a backend's conformance test found of one of lexical's features: the share of the compiled
 patterns that have it whose every answer is ECMA-262's, against a threshold, 95% for now, a
 provisional value; a wrong answer counts against every feature of its pattern.

 @note `not_measured` is 0, so that a table nobody filled verifies nothing.
 @see "Regular expressions", in the guide.
*/
enum class feature_status : std::uint8_t {
    /** Too few of the feature's patterns ran on the backend: "dangerous: unverified". */
    not_measured = 0,
    /** At least the threshold of the feature's patterns gave ECMA-262's answers. */
    verified = 1,
    /** Fewer than the threshold did: "dangerous: unverified". */
    wrong = 2,
    /** The backend refuses every pattern that has the feature: `errc::unsupported_regex`. */
    refused = 3,
};

/**
 A backend's table of lexical's features (`lexical::ecma262::feature`), which its conformance test
 produces and its author commits.

 @see "Regular expressions", in the guide.
*/
struct feature_table {
    /** Each feature's status, by its number; a number no feature has stays `not_measured`. */
    std::array<feature_status, 128> status{};
    /** The Unicode version of the backend's property features, when its tables are its own. */
    std::string_view unicode_version;

    /**
     The status of `f`.

     @param f The feature.
     @return Its status, `not_measured` when nobody filled it.
    */
    [[nodiscard]] constexpr feature_status of(lexical::ecma262::feature f) const noexcept {
        return status[static_cast<std::size_t>(f)];
    }
};

/**
 Why a runnable pattern is dangerous, as flags a program combines to accept them.

 @see "Regular expressions", in the guide.
*/
enum class regex_danger : std::uint8_t {
    /** Not dangerous, or nothing accepted. */
    none = 0,
    /** It uses a feature the backend's table marks `wrong` or `not_measured`. */
    unverified = 1,
    /** The backend does not prove all three of its limits. */
    unbounded = 2,
    /** The backend's thread strategy is not proven. */
    unsynchronised = 4,
};

/**
 Both sets of reasons.

 @param a A set.
 @param b Another.
 @return Every reason in `a` or in `b`.
*/
[[nodiscard]] constexpr regex_danger operator|(regex_danger a, regex_danger b) noexcept {
    return static_cast<regex_danger>(static_cast<std::uint8_t>(a) | static_cast<std::uint8_t>(b));
}

/**
 The reasons in both sets.

 @param a A set.
 @param b Another.
 @return Every reason in `a` and in `b`.
*/
[[nodiscard]] constexpr regex_danger operator&(regex_danger a, regex_danger b) noexcept {
    return static_cast<regex_danger>(static_cast<std::uint8_t>(a) & static_cast<std::uint8_t>(b));
}

/**
 The reasons of `a` that are not in `b`.

 @param a The set taken from.
 @param b The reasons taken off.
 @return What is left of `a`.
*/
[[nodiscard]] constexpr regex_danger without(regex_danger a, regex_danger b) noexcept {
    return static_cast<regex_danger>(
        static_cast<std::uint8_t>(static_cast<unsigned>(a) & ~static_cast<unsigned>(b)));
}

/**
 A set of lexical's features of a pattern: the ones a backend's table does not verify, in a
 compiled plan.

 The rest of json_schema names lexical's features through this header alone.
*/
using regex_features = lexical::ecma262::features;

/**
 The bounds of a pattern, given to lexical's walk for every pattern: a pattern past one is
 `errc::unsupported_regex`.

 @see "Regular expressions", in the guide.
*/
struct regex_limits {
    /** lexical's ceiling of the nesting, 64, which `max_nesting` is clamped to. */
    static constexpr std::size_t nesting_ceiling = lexical::ecma262::limits::nesting_ceiling;

    /** The longest pattern, in bytes. */
    std::size_t max_length = 65536;
    /**
     The deepest groups and lookarounds may nest.

     Above lexical's ceiling of 64 it is clamped, and the compile says so: in the refusal of a
     pattern that passes the ceiling, and once in `explain`.
    */
    std::size_t max_nesting = 32;
};

namespace detail {

/** The steps of a regex policy, of a search or of a compile, that count as one of the machine's. */
inline constexpr std::uint64_t regex_steps_per_step = 16;

/** Whether `T` is `Expected` once its `const` is taken off. */
template <class T, class Expected>
concept stated_as = std::same_as<std::remove_cvref_t<T>, Expected>;

}  // namespace detail

/**
 A regex policy: `R::compile(text, schema_allocator, step_budget)` compiles an ECMA-262 pattern in
 `u` mode, unanchored, over UTF-8, already judged valid by lexical's walk, into the schema's
 allocator, and `R::search(re, text, validation_allocator)` searches well-formed UTF-8, its state
 in the validation's allocator.

 `compile` never applies the defaults of @ref regex_limits: the options' limits, which the caller
 may raise and `compile` is not told, have judged the pattern before. It may refuse a pattern its
 engine cannot run.

 A validation searches no other text: it checks that each one is UTF-8 first.

 `R::limits`, `R::threading` and `R::features` state, as constant
 expressions, what json_schema judges the backend by.

 `R::search(re, text, validation_allocator, taken)` is optional: the same search, which leaves the
 steps it took in a `std::uint64_t`, for the budget of the whole validation. A search of a policy
 without it counts a step a byte of the text, whatever it costs.

 `R::compile(text, schema_allocator, step_budget, taken)` is optional too, and says in the same
 steps what the compile took: a schema's compile counts it in the `work_budget` of its options, and
 a wrapper that compiles a copy for a search adds it to the search's. A compile of a policy without
 it counts 16, one step of the validation, for each byte of the pattern.

 @tparam R The policy.
 @tparam SchemaAlloc The schema's allocator.
 @tparam ValidationAlloc The validation's allocator.
 @see "Regular expressions", in the guide.
*/
template <class R, class SchemaAlloc, class ValidationAlloc>
concept regex_policy =
    requires(std::string_view text, const SchemaAlloc& schema_allocator,
             const ValidationAlloc& validation_allocator, std::size_t step_budget,
             const R::template compiled<SchemaAlloc>& re) {
        {
            R::compile(text, schema_allocator, step_budget)
        } -> std::same_as<boost::system::result<typename R::template compiled<SchemaAlloc>>>;
        { R::search(re, text, validation_allocator) } -> std::same_as<match_result>;
        { R::limits } -> detail::stated_as<regex_engine_limits>;
        { R::threading } -> detail::stated_as<regex_thread_safety>;
        { R::features } -> detail::stated_as<feature_table>;
        // Constant expressions: a program's compile judges them, never its run.
        typename std::integral_constant<bool, R::limits.all()>;
        typename std::integral_constant<bool, R::threading.proven>;
        typename std::integral_constant<feature_status, R::features.status[0]>;
    };

namespace detail {

/**
 The bytes of a search's results kept on the stack before they reach the validation's allocator.

 Measured: the smallest power of two at which every pattern of the 2020-12 suite's `pattern.json`,
 `patternProperties.json` and `optional/ecmascript-regex.json` searches each of its strings of up
 to 64 bytes without spilling, natively (64-bit, the widest `sub_match`):

 | Inline bytes | Searches that spill, of 114 |
 | --- | --- |
 | 64 | 114 |
 | 128 | 0 |

 A pattern with more groups spills into the validation's allocator, never globally (Limits).
*/
inline constexpr std::size_t regex_inline_bytes = 128;

/**
 Searches `text` with `R`.

 @tparam R The policy.
 @param re The pattern.
 @param text The text, well-formed UTF-8.
 @param allocator The validation's allocator.
 @param taken The steps `R` says the search took, or the text's bytes when it does not say.
 @return `R`'s answer.
*/
template <class R, class Compiled, class ValidationAlloc>
match_result counted_search(const Compiled& re, std::string_view text,
                            const ValidationAlloc& allocator, std::uint64_t& taken) {
    if constexpr (requires { R::search(re, text, allocator, taken); }) {
        return R::search(re, text, allocator, taken);
    } else {
        taken = text.size();
        return R::search(re, text, allocator);
    }
}

/** The steps of any compile, in those of a validation: a pattern of one byte takes some. */
inline constexpr std::uint64_t least_compile_work = 32;

/**
 Compiles `text` with `R`, for a search of a wrapper.

 @tparam R The policy.
 @param text The pattern.
 @param allocator The allocator of the copy.
 @param step_budget The step budget of its searches; 0 for `R`'s default.
 @param taken The steps `R` says the compile took, or, when it does not say, those of its bytes.
 @return `R`'s answer.
*/
template <class R, class Allocator>
auto counted_compile(std::string_view text, const Allocator& allocator, std::size_t step_budget,
                     std::uint64_t& taken) {
    if constexpr (requires { R::compile(text, allocator, step_budget, taken); }) {
        return R::compile(text, allocator, step_budget, taken);
    } else {
        taken = regex_steps_per_step * (least_compile_work + text.size());
        return R::compile(text, allocator, step_budget);
    }
}

}  // namespace detail

}  // namespace webcpp::json_schema

#endif  // WEBCPP_JSON_SCHEMA_REGEX_REGEX_POLICY_HPP
