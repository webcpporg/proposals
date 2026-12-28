// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The options of a compile and of a validation, and their depth limits.

 @see "Options", in the guide.
*/
#ifndef WEBCPP_JSON_SCHEMA_VALIDATOR_OPTIONS_HPP
#define WEBCPP_JSON_SCHEMA_VALIDATOR_OPTIONS_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/dialects/dialect.hpp>
#include <webcpp/json_schema/formats/default_formats.hpp>
#include <webcpp/json_schema/formats/format_set.hpp>
#include <webcpp/json_schema/json/parse.hpp>
#include <webcpp/json_schema/output/error.hpp>
#include <webcpp/json_schema/output/message_hook.hpp>
#include <webcpp/json_schema/registry/registry.hpp>
#include <webcpp/json_schema/registry/resolver.hpp>
#include <webcpp/json_schema/traits.hpp>
#include <webcpp/json_schema/vocabulary/vocabulary.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace webcpp::json_schema {

/**
 The deepest nesting of schemas a compile reads by default; a schema nested deeper is
 `errc::schema_too_deep`.

 Measured (test/measure/schema_depth_probe.cpp): the largest power of two at which loading,
 compiling and validating `[]` against `{"items": ...}` nested that deep, then destroying it all,
 peaks at most 1 MiB of the given allocators' memory on wasip2 at -O0, without the check against
 the meta-schema, which adds its own validation: 1,593,575 bytes in all at 2,048 on wasip2. Nothing
 recurses, so the bound is memory, never stack:

 | Depth | wasip2, wasip3, emscripten (32-bit) | native, macOS (64-bit) |
 | --- | --- | --- |
 | 1,024 | 335,900 bytes | 411,396 bytes |
 | 2,048 | 672,428 bytes | 690,564 bytes |
 | 4,096 | 1,345,468 bytes | 1,380,004 bytes |

 @see "Limits", in the guide.
*/
inline constexpr std::size_t default_max_schema_depth = 2048;

/**
 The deepest nesting of an instance a validation descends into by default; a value nested deeper
 is an error of kind `error_kind::depth_limit`.

 Measured (test/measure/meta_depth_probe.cpp): the largest power of two at which validating
 `{"properties": ...}` nested that deep against the 2020-12 meta-schema, with `collect::errors`,
 peaks at most 1 MiB of the validation's memory on wasip2 at -O0. Each level runs the meta-schema's
 `$dynamicRef`, its `allOf` and the applicator vocabulary's loops, some frames a level:

 | Depth | wasip2, wasip3, emscripten (32-bit) | native, macOS (64-bit) |
 | --- | --- | --- |
 | 256 | 303,480 bytes | 467,496 bytes |
 | 512 | 522,664 bytes | 847,544 bytes |
 | 1,024 | 1,234,744 bytes | 1,892,424 bytes |
 | 2,048 | 2,120,128 bytes | 3,424,096 bytes |

 @see "Limits", in the guide.
*/
inline constexpr std::size_t default_max_depth = 512;

/**
 What a compile does with a keyword that no dialect, vocabulary or user vocabulary it reads knows.

 @see "Options", in the guide.
*/
enum class unknown_keywords : std::uint8_t {
    /**
     As its dialect says: an annotation in 2019-09 and 2020-12, inert in drafts 4 to 7, and
     `errc::unknown_keyword` in OpenAPI 3.0, but for a name that starts with `x-`.
    */
    dialect_default,

    /** An annotation of its value, in every dialect. */
    annotate,

    /** Inert, in every dialect: it neither asserts nor annotates. */
    ignore,

    /**
     `errc::unknown_keyword`, naming the keyword, in every dialect, but for a name that starts with
     `x-`, an extension, which is as its dialect says.
    */
    reject,
};

/**
 How a schema is compiled: where its references are found, which formats and vocabularies it
 knows, and how strictly it is read.

 A program names the members it sets, as in `js::compile_options{.format_assertion = true}`. The
 objects the options refer to (the registry, the resolver's callable, the formats and the
 vocabularies) must outlive the compile; the formats' and the vocabularies' functions must also
 outlive every schema compiled with them.

 @tparam Traits The traits of the validator that compiles.
 @see "Options", in the guide.
*/
template <traits Traits>
struct basic_compile_options {
    /**
     The user's documents, looked up by references after the document's own resources; a compile
     also keeps in it the official meta-schemas it compiles, for later compiles.
    */
    basic_registry<Traits>* registry = nullptr;

    /**
     Asked for each absolute URI that neither the document, the registry nor the bundled
     meta-schemas know, once, and once more for one that a custom meta-schema refers to too; without
     it such a URI is `errc::unresolvable_reference`, or `errc::unknown_dialect` in a `$schema`.
    */
    std::optional<resolver_ref> resolver{};

    /** The root's retrieval URI, the base of its relative references; else `urn:webcpp:root`. */
    std::string_view base_uri{};

    /** The dialect of a schema whose root has no `$schema`; else the first of the validator's. */
    std::optional<dialect> default_dialect{};

    /**
     Whether `format` asserts in every dialect and resource, not only where a vocabulary makes it:
     2020-12's `format-assertion`, or 2019-09's `format` listed as `true`.

     It annotates too either way. It is about the instances of the schema: a meta-schema that checks
     the schema does not assert formats for it.
    */
    bool format_assertion = false;

    /**
     The formats `format` checks when it asserts, by name; an empty set checks none.

     @note Options that keep the default set are no constant expression, since Boost's
     `function_ref` is made at run time: a `constexpr` object names a set, as `.formats = {}`.
    */
    format_set formats = default_formats();

    /**
     Whether `contentEncoding`, `contentMediaType` and `contentSchema` assert, on strings:
     `base64` (RFC 4648, section 4) is decoded, `application/json` parsed, and `contentSchema`
     applied to the document read, a failure of kind `error_kind::content`; else they annotate only.

     They annotate too either way. Neither name is case sensitive: `BASE64` is `base64`, and
     `Application/JSON` is `application/json`, with any parameters, which are not read. A compile
     refuses any other encoding, @ref errc::unsupported_encoding, since none of the three could be
     checked; beside any other media type `contentSchema` does not assert. JSON nested deeper than
     `validate_options::max_content_depth`, 256 levels, is not read: a limit, an error of kind
     `error_kind::depth_limit`, and the instance is invalid. As `format_assertion`, it is about the
     instances of the schema, not about the schema as a meta-schema's instance.

     @note A document takes several times its text in memory, and one that an error of an outcome
     points into lives as long as the outcome.
    */
    bool content_assertion = false;

    /**
     The step budget of each search of a `pattern` or a `patternProperties` key, in the regex
     backend's steps; 0, the default, means 10,000,000 plus 64 per byte of the text, and there is
     no unlimited budget.

     Past it the search stops, an error of kind `error_kind::pattern_limit`, and the instance is
     invalid. A higher budget lets a slow pattern finish, and lets a hostile text take as much
     longer: raise it for schemas and instances you trust.

     @note The step is the backend's own unit: with the default backend, Boost.Regex, a step of
     its matcher's iterator over the text's code points.
    */
    std::size_t regex_step_budget = 0;

    /**
     The most steps the check of a schema against its meta-schema takes, as
     `validate_options::work_budget` counts them; 0 for its default.

     Reading and compiling the patterns has as many of its own, 10,000,000 by default. Past either
     the compile is refused, @ref errc::work_limit. It is about the compile: a validation with the
     schema has the budget of its own options.
    */
    std::uint64_t work_budget = 0;

    /**
     The bounds of every pattern, given to lexical's walk: a longer or deeper pattern is
     `errc::unsupported_regex`.

     A `max_nesting` above lexical's ceiling of 64 is clamped to it,
     and the compile says so.
    */
    json_schema::regex_limits regex_limits = {};

    /**
     The reasons a pattern may be dangerous for and still compile, combined with `|`: none by
     default, so that a pattern the backend is not proven safe for is `errc::dangerous_regex`.

     They are accepted for the patterns of the meta-schema that `validate_schema` checks the schema
     against too. A backend that is not proven safe for any pattern needs them for every schema,
     also one without a pattern, unless `validate_schema` is off.

     `explain` lists each accepted pattern with its reasons.
    */
    regex_danger accept_dangerous_regex = regex_danger::none;

    /** What a keyword no dialect or vocabulary read knows becomes. */
    unknown_keywords unknown = unknown_keywords::dialect_default;

    /**
     Whether 2019-09 and 2020-12 read `definitions` and `dependencies` as drafts 4 to 7 do, as
     `$defs` and as `dependentRequired` and `dependentSchemas`; else they are unknown keywords.

     Both names of one keyword in one schema are `errc::duplicate_keyword`: `definitions` beside
     `$defs`, or `dependencies` beside the one its members are entries of.
    */
    bool compatibility_keywords = true;

    /**
     Whether a compile validates the schema, and each document it reaches, against its
     meta-schema first; a violation is `errc::meta_schema_violation`, naming where the schema breaks
     it.

     A compile compiles the meta-schema for it, an official one once for a `registry`. A load never
     does.
    */
    bool validate_schema = true;

    /**
     The user vocabularies whose keywords the compile reads, as active as each one says.

     An active keyword whose name another active one has, or its dialect, is
     `errc::vocabulary_conflict`.
    */
    std::span<const basic_vocabulary<Traits>> vocabularies = {};

    /**
     The deepest nesting of schemas the compile reads; deeper is `errc::schema_too_deep`.

     It also bounds the schemas applied to one value one from another, through `$ref`,
     `$dynamicRef`, `allOf` and the other keywords that stay on the value: `validate` records an
     error for each, with its whole path, so a failure at the end of such a chain costs the square
     of its length.
    */
    std::size_t max_schema_depth = default_max_schema_depth;

    /**
     The budget of the scope analysis used to recheck a possible cycle or a long chain.

     Past it the compile returns @ref errc::schema_analysis_limit. Zero allows only the first
     check, which accepts a schema when all candidate paths are safe.
    */
    std::size_t max_schema_analysis_steps = 1'048'576;
};

/** The compile options of the default traits. */
using compile_options = basic_compile_options<default_traits>;

namespace detail {

/** Not a constant: what the compiler names when a @ref content_depth is past 256 levels. */
inline void a_content_depth_past_256_is_written_with_unchecked() noexcept {}

}  // namespace detail

/**
 How deep the JSON of a string is read when it asserts (`compile_options::content_assertion`): 256
 levels of arrays and objects, or what a program says.

 Boost.JSON's parser recurses once a level, so a text nested past what the stack holds ends the
 program, where a text past this depth is an error of kind `error_kind::depth_limit`. 256 fits the
 64 KiB of stack that the WebAssembly targets give by default. A deeper one is written with
 @ref unchecked, by a program that gives each thread that validates the stack for it.

 @see "Limits", in the guide.
*/
class content_depth {
public:
    /** 256 levels. */
    constexpr content_depth() noexcept = default;

    /**
     A depth that every default stack holds, known as the program compiles.

     @param levels The levels, at most 256: more do not compile.
    */
    explicit consteval content_depth(std::size_t levels) noexcept : levels_(levels) {
        if (levels > detail::max_parse_depth) {
            detail::a_content_depth_past_256_is_written_with_unchecked();
        }
    }

    /**
     Any depth, also one known only as the program runs, which nothing checks.

     @param levels The levels. Past 256, a text nested as deep may end the program, unless its
     stack holds that many: "Limits", in the guide, says how many were measured.
     @return The depth.
    */
    [[nodiscard]] static constexpr content_depth unchecked(std::size_t levels) noexcept {
        content_depth depth;
        depth.levels_ = levels;
        return depth;
    }

    /**
     The levels.

     @return How many arrays and objects may nest one in another.
    */
    [[nodiscard]] constexpr std::size_t levels() const noexcept { return levels_; }

private:
    std::size_t levels_ = detail::max_parse_depth;
};

/**
 How an instance is validated: how its messages are written, what is collected, and how deep it
 is read.

 @tparam Traits The traits of the schema that validates.
 @see "Options", in the guide.
*/
template <traits Traits>
struct basic_validate_options {
    /**
     The hook that writes each error's message, in place of the English templates; its callable
     must outlive every outcome that writes a message with it.
    */
    std::optional<basic_message_hook<Traits>> messages{};

    /** What `validate` collects, which decides the output formats the outcome can write. */
    collect what = collect::errors;

    /**
     The deepest nesting of the instance the validation descends into; a value deeper is an error
     of kind `error_kind::depth_limit`, and the instance is invalid.

     A higher limit accepts deeper instances, and lets a hostile one take as much more memory:
     raise it for instances you trust.
    */
    std::size_t max_depth = default_max_depth;

    /**
     How deep the JSON of a string is read when it asserts; one nested deeper is an error of kind
     `error_kind::depth_limit`, and the instance is invalid.

     `max_depth` counts the levels a `contentSchema` descends into as well, from the string's own.
    */
    content_depth max_content_depth{};

    /**
     The most steps a validation takes; 0 for the default, 10,000,000 and 64 more for each value of
     the instance.

     Past it the instance is invalid, with one error of kind `error_kind::work_limit` at the root.
     The default takes `is_valid` less than 0.2 seconds of a computer of 2021 and `validate` less
     than 0.7, in the hostile cases measured, and `validate` may keep some 30 bytes for each step:
     the guide has the table. A search of a pattern counts when it ends, so a validation may pass
     its budget by one.

     A schema of a few hundred bytes can ask for more work than any machine has, so there is no
     value for a validation without a budget. A higher one lets a validation that needs more finish,
     and lets a hostile schema or instance take as much longer: raise it for those you trust. One
     past 2^63 counts as 2^63.

     @see "Limits", in the guide.
    */
    std::uint64_t work_budget = 0;
};

/** The validate options of the default traits. */
using validate_options = basic_validate_options<default_traits>;

}  // namespace webcpp::json_schema

#endif  // WEBCPP_JSON_SCHEMA_VALIDATOR_OPTIONS_HPP
