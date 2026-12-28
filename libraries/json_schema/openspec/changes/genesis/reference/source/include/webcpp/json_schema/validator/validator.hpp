// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The validator: a set of dialects, as a type, which loads a schema into the IR and compiles it.

 @see "Loading a schema", in the guide.
*/
#ifndef WEBCPP_JSON_SCHEMA_VALIDATOR_VALIDATOR_HPP
#define WEBCPP_JSON_SCHEMA_VALIDATOR_VALIDATOR_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/dialects/draft2019_09.hpp>
#include <webcpp/json_schema/detail/dialects/draft2020_12.hpp>
#include <webcpp/json_schema/detail/dialects/draft4.hpp>
#include <webcpp/json_schema/detail/dialects/draft6.hpp>
#include <webcpp/json_schema/detail/dialects/draft7.hpp>
#include <webcpp/json_schema/detail/dialects/openapi3_0.hpp>
#include <webcpp/json_schema/detail/json/exact_handler.hpp>
#include <webcpp/json_schema/detail/json/exact_values.hpp>
#include <webcpp/json_schema/detail/loader/dialects.hpp>
#include <webcpp/json_schema/detail/loader/meta_check.hpp>
#include <webcpp/json_schema/detail/loader/resources.hpp>
#include <webcpp/json_schema/detail/loader/walk.hpp>
#include <webcpp/json_schema/dialects/dialect.hpp>
#include <webcpp/json_schema/errors.hpp>
#include <webcpp/json_schema/ir/document.hpp>
#include <webcpp/json_schema/json/parse.hpp>
#include <webcpp/json_schema/traits.hpp>
#include <webcpp/json_schema/validator/options.hpp>
#include <webcpp/json_schema/validator/schema.hpp>

#include <boost/assert/source_location.hpp>
#include <boost/json/value.hpp>

#include <array>
#include <cstddef>
#include <optional>
#include <string_view>
#include <utility>

namespace webcpp::json_schema {

/**
 A validator of a set of dialects: it loads a schema written in any of them into the IR, and
 compiles it into a schema that validates instances.

 It holds no state: it is the set of dialects, as a type, and every member is `const`, so one
 validator serves any number of loads, on any number of threads, as long as no two compiles share
 the registry of their options, which a compile writes. The first dialect of the set is
 the one a schema without `$schema` is read in, unless the options name another.

 A load reads the schema iteratively, over one copy of it that the document holds, so a schema
 nested however deep is read without recursion up to `max_schema_depth`, and refused past it.

 @tparam Traits The traits of the documents it builds.
 @tparam Dialects The tags of its dialects, at least one, each a @ref dialect_policy.
 @see "Loading a schema", in the guide.
*/
template <class Traits, class... Dialects>
    requires traits<Traits> && (sizeof...(Dialects) > 0) && (dialect_policy<Dialects> && ...)
class basic_validator final {
    static_assert((requires { detail::dialect_machinery<Dialects>::keywords(); } && ...),
                  "a dialect that has_machinery names has its machinery included here");

public:
    /** The traits. */
    using traits_type = Traits;

    /** The allocator of the documents it builds. */
    using allocator_type = Traits::allocator_type;

    /** The document a load builds. */
    using document_type = ir::basic_document<Traits>;

    /** The schema a compile builds. */
    using schema_type = basic_schema<Traits>;

    /** The options of a load and of a compile. */
    using compile_options = basic_compile_options<Traits>;

    /** Its dialects, in the order of its parameters; the first is the default. */
    static constexpr std::array<dialect, sizeof...(Dialects)> dialects{Dialects::id...};

    /**
     Loads a schema into a document of the IR.

     The root's dialect is its `$schema`, else the options' `default_dialect`, else the first of
     @ref dialects. A `$schema` may name a custom meta-schema, which the options' registry or their
     resolver has: its own `$schema` is the dialect, and its `$vocabulary` says which keywords are
     read, the others being unknown ones. Every keyword's value is checked for the shape its dialect
     gives it; a load never checks the schema against its meta-schema. A number is read from its
     double: the shortest text that reads back as it, which up to 17 digits hold; one the number
     type cannot hold exactly is @ref errc::invalid_number, as its text would be, never rounded.

     Every `$ref` and `$dynamicRef` is resolved: each resource it reaches, in the schema, the
     options' registry, the bundled meta-schemas or through the options' resolver, is in the
     document, whole.

     A keyword of the options' vocabularies is read where its vocabulary is active, once its `check`
     takes the value; the document names it by its place there, so what compiles or emits the
     document is given the same vocabularies.

     `validate_schema` is a compile's, which a load never runs, and `format_assertion`, `formats`
     and `content_assertion` are the compiler's: a load reads none of them.

     @param schema The schema.
     @param options The options.
     @param allocator The allocator of the document and of the load's scratch.
     @return The document, or the diagnostic of the first fault, a node's keywords read before its
     subschemas and those in document order, and the references after them all: among others
     @ref errc::not_a_schema, @ref errc::invalid_keyword_value, @ref errc::unknown_dialect,
     @ref errc::unknown_vocabulary, for one a custom meta-schema requires,
     @ref errc::unknown_keyword, for one the options reject, @ref errc::duplicate_keyword,
     @ref errc::invalid_number, @ref errc::schema_too_deep, @ref errc::invalid_uri,
     @ref errc::duplicate_resource, @ref errc::invalid_json_pointer, @ref errc::resolver_failed, and
     @ref errc::unresolvable_reference, for a reference nothing answers. A refused option's `where`
     is `"options"`, and so is that of @ref errc::vocabulary_conflict, for a user keyword whose
     name, `what`, is taken in a dialect the schema uses. A cycle of references is a compile's to
     refuse, not a load's.
     @throws std::bad_alloc When the allocator throws it; without exceptions, the program ends.
     @see "Loading a schema", in the guide.
    */
    [[nodiscard]] result<document_type> load(const boost::json::value& schema,
                                             const compile_options& options = compile_options(),
                                             allocator_type allocator = {}) const {
        return walk(schema, nullptr, options, allocator, false);
    }

    /**
     Loads a schema read by @ref parse, whose numbers are read from their text.

     It does what the other overload does, but for a number whose double denotes another decimal
     than its text: the number is the one its text writes, as @ref parse recorded it, and one that
     the number type cannot hold is @ref errc::invalid_number.

     @param schema The schema, as @ref parse read it.
     @param options The options.
     @param allocator The allocator of the document and of the load's scratch.
     @return The document, or the diagnostic of the first fault.
     @throws std::bad_alloc When the allocator throws it; without exceptions, the program ends.
     @see "Loading a schema", in the guide.
    */
    [[nodiscard]] result<document_type> load(const basic_parsed_json<Traits>& schema,
                                             const compile_options& options = compile_options(),
                                             allocator_type allocator = {}) const {
        return walk(schema.value, &schema.exact_numbers, options, allocator, false);
    }

    /**
     Compiles a schema: @ref load, each document checked against its meta-schema before it is
     read, then the compiler.

     With `validate_schema`, the default, the schema and every document it reaches through the
     registry or the resolver are validated against their meta-schema, the dialect's or a custom
     one, which the compile compiles first: most of the time a small schema takes. A registry in the
     options keeps a dialect's for the compiles that follow.

     @param schema The schema.
     @param options The options.
     @param allocator The allocator of the compiled schema, and of the compile's scratch.
     @return The schema, or the diagnostic of the first fault: @ref errc::meta_schema_violation for
     a document its meta-schema refuses, `where` the first error's place in it and `what` the
     meta-schema's keyword, empty for a `false` there, the own error of a user keyword in a custom
     meta-schema, or the load's, then the compiler's:
     @ref errc::reference_cycle, for references that lead back to themselves on the same part of the
     instance, `where` the first one's location and `what` all of theirs;
     @ref errc::schema_too_deep, for more than `max_schema_depth` schemas applied to one value one
     from another, `where` the first keyword of the chain;
     @ref errc::schema_analysis_limit if the scope recheck exhausts its budget; then
     @ref errc::invalid_regex, @ref errc::unsupported_regex or @ref errc::dangerous_regex for the
     first pattern refused, `where` its pointer and `what` the pattern; or
     @ref errc::unsupported_encoding, with `options.content_assertion`, for a `contentEncoding`
     nothing here reads, `where` its pointer and `what` its name.
     @throws std::bad_alloc When the allocator throws it; without exceptions, the program ends.
     @throws std::length_error When a table of the plan would be full; without exceptions, the
     program ends.
     @see "Validating", in the guide.
    */
    [[nodiscard]] result<schema_type> compile(const boost::json::value& schema,
                                              const compile_options& options = compile_options(),
                                              allocator_type allocator = {}) const {
        return compile_read(schema, nullptr, options, allocator);
    }

    /**
     Compiles a schema read by @ref parse, whose numbers are read from their text: @ref load, then
     the compiler.

     The numbers of `const` and `enum` are those of their text for an instance read by @ref parse
     too, and their doubles for any other. A document loaded and then compiled has their doubles
     alone.

     @param schema The schema, as @ref parse read it.
     @param options The options.
     @param allocator The allocator of the compiled schema, and of the compile's scratch.
     @return The schema, or the diagnostic of the first fault, as the other overload's.
     @throws std::bad_alloc When the allocator throws it; without exceptions, the program ends.
     @throws std::length_error When a table of the plan would be full; without exceptions, the
     program ends.
     @see "Validating", in the guide.
    */
    [[nodiscard]] result<schema_type> compile(const basic_parsed_json<Traits>& schema,
                                              const compile_options& options = compile_options(),
                                              allocator_type allocator = {}) const {
        return compile_read(schema.value, &schema.exact_numbers, options, allocator);
    }

    /**
     Compiles a document of the IR, built in code or loaded: its @ref ir::basic_document::check
     first, then the compiler, over a copy in `allocator`.

     @param document The document.
     @param options The options; the compiler reads `max_schema_depth`,
     `max_schema_analysis_steps`, `format_assertion`, `formats`, `content_assertion`,
     `regex_step_budget`, `regex_limits`, `accept_dangerous_regex` and `vocabularies`, those the
     document was loaded with.
     @param allocator The allocator of the compiled schema, and of the compile's scratch.
     @return The schema; @ref errc::invalid_ir for a document `check` refuses, or one that has a
     user keyword without a value; @ref errc::unknown_vocabulary for a user keyword the options'
     vocabularies do not have where the document says, `where` its pointer and `what` its name; or
     the first pattern or encoding refused, as the other overloads'.
     @throws std::bad_alloc When the allocator throws it; without exceptions, the program ends.
     @throws std::length_error When a table of the plan would be full; without exceptions, the
     program ends.
     @see "Validating", in the guide.
    */
    [[nodiscard]] result<schema_type> compile(const document_type& document,
                                              const compile_options& options = compile_options(),
                                              allocator_type allocator = {}) const {
        if (const auto checked = document.check(); !checked) {
            return checked.error();
        }
        return compile_checked(document_type(document, allocator), options, allocator, {});
    }

#ifndef WEBCPP_JSON_SCHEMA_NO_EXCEPTIONS
    /**
     Compiles a schema as @ref compile does, and raises its fault.

     The fault is raised as a `boost::system::system_error`, with the diagnostic's code and text.

     @param schema The schema.
     @param options The options.
     @param allocator The allocator of the compiled schema, and of the compile's scratch.
     @return The schema.
     @throws std::bad_alloc When the allocator throws it.
     @see "Validating", in the guide.
    */
    [[nodiscard]] schema_type compile_or_throw(const boost::json::value& schema,
                                               const compile_options& options = compile_options(),
                                               allocator_type allocator = {}) const {
        auto compiled = compile(schema, options, allocator);
        if (!compiled) {
            throw_exception_from_error(compiled.error(), BOOST_CURRENT_LOCATION);
        }
        return *std::move(compiled);
    }
#endif

private:
    /** Loads `schema`, with the exact numbers of `exact` when there are some, and compiles it. */
    [[nodiscard]] static result<schema_type> compile_read(const boost::json::value& schema,
                                                          const detail::exact_table<Traits>* exact,
                                                          const compile_options& options,
                                                          allocator_type allocator) {
        detail::exact_values<Traits> numbers(allocator);
        auto loaded = walk(schema, exact, options, allocator, options.validate_schema, &numbers);
        if (!loaded) {
            return loaded.error();
        }
        if (const auto checked = loaded->check(); !checked) {
            return checked.error();
        }
        return compile_checked(std::move(*loaded), options, allocator, std::move(numbers));
    }

    /** The compiler over a checked document, which the schema then holds with its plan. */
    [[nodiscard]] static result<schema_type> compile_checked(
        document_type&& document, const compile_options& options, allocator_type allocator,
        std::optional<detail::exact_values<Traits>> numbers) {
        auto compiled = detail::compile_document<Traits>(std::move(document), options, allocator,
                                                         std::move(numbers));
        if (!compiled) {
            return compiled.error();
        }
        return detail::schema_access::make<Traits>(std::move(*compiled));
    }

    /**
     Walks `schema`, with the exact numbers of `exact` when there are some, each document checked
     against its meta-schema first when `checked`; `operands`, when there is one, gets those of the
     values the document copies.
    */
    [[nodiscard]] static result<document_type> walk(
        const boost::json::value& schema, const detail::exact_table<Traits>* exact,
        const compile_options& options, allocator_type allocator, bool checked,
        detail::exact_values<Traits>* operands = nullptr) {
        const std::array<detail::dialect_keywords, sizeof...(Dialects)> tables{
            detail::tables_of<Dialects>()...,
        };
        detail::dialect_finder<Traits> finder(tables, options, allocator);
        if (!checked) {
            return detail::walker<Traits>(finder, options, allocator, std::nullopt, operands)
                .run(schema, exact);
        }
        detail::meta_checker<Traits> checker(finder, options, allocator);
        const auto check = [&](const detail::checked_schema<Traits>& value) {
            return checker.check(value);
        };
        return detail::walker<Traits>(finder, options, allocator,
                                      detail::document_check<Traits>(check), operands)
            .run(schema, exact);
    }
};

/**
 The validator of a set of dialects, with the default traits.

 @tparam Dialects The tags of its dialects; the first is the default.
 @see "Loading a schema", in the guide.
*/
template <class... Dialects>
using validator_for = basic_validator<default_traits, Dialects...>;

/**
 The validator of every dialect, with the default traits: a schema without a `$schema` is read as
 draft 2020-12, unless the options name another dialect.

 @see "Loading a schema", in the guide.
*/
using validator = validator_for<draft2020_12, draft2019_09, draft7, draft6, draft4, openapi3_0>;

}  // namespace webcpp::json_schema

#endif  // WEBCPP_JSON_SCHEMA_VALIDATOR_VALIDATOR_HPP
