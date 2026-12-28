// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The check of a schema against its dialect's meta-schema, which a compile runs on each document
 before it reads it; and the last step of a compile, a document and its plan made one.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_LOADER_META_CHECK_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_LOADER_META_CHECK_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/compiler/compile.hpp>
#include <webcpp/json_schema/detail/dialects/draft4.hpp>
#include <webcpp/json_schema/detail/json/exact_handler.hpp>
#include <webcpp/json_schema/detail/json/exact_values.hpp>
#include <webcpp/json_schema/detail/json/pointer.hpp>
#include <webcpp/json_schema/detail/json/value_arena.hpp>
#include <webcpp/json_schema/detail/loader/dialects.hpp>
#include <webcpp/json_schema/detail/loader/resources.hpp>
#include <webcpp/json_schema/detail/loader/walk.hpp>
#include <webcpp/json_schema/detail/memory/resource.hpp>
#include <webcpp/json_schema/detail/meta_schemas/index.hpp>
#include <webcpp/json_schema/detail/vm/first_error_sink.hpp>
#include <webcpp/json_schema/detail/vm/flag_sink.hpp>
#include <webcpp/json_schema/detail/vm/machine.hpp>
#include <webcpp/json_schema/dialects/dialect.hpp>
#include <webcpp/json_schema/errors.hpp>
#include <webcpp/json_schema/ir/document.hpp>
#include <webcpp/json_schema/json/parse.hpp>
#include <webcpp/json_schema/registry/registry.hpp>
#include <webcpp/json_schema/traits.hpp>
#include <webcpp/json_schema/validator/options.hpp>

#include <boost/json/object.hpp>
#include <boost/json/value.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <memory_resource>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace webcpp::json_schema::detail {

/** A compiled schema, shared. */
template <traits Traits>
using compiled_handle = std::shared_ptr<const compiled_schema<Traits>>;

/**
 Compiles `document`, which @ref ir::basic_document::check accepts, and holds it with its plan, and
 with `numbers`, the exact numbers of its values, when there are some.

 @return The compiled schema, in `allocator`, or @ref compile_plan's refusal.
*/
template <traits Traits>
result<compiled_handle<Traits>> compile_document(ir::basic_document<Traits>&& document,
                                                 const basic_compile_options<Traits>& options,
                                                 const typename Traits::allocator_type& allocator,
                                                 std::optional<exact_values<Traits>> numbers = {}) {
    if (numbers && numbers->empty()) {
        numbers.reset();
    }
    auto code = compile_plan(document, allocator, options);
    if (!code) {
        return code.error();
    }
    using compiled = compiled_schema<Traits>;
    using rebound =
        std::allocator_traits<typename Traits::allocator_type>::template rebind_alloc<compiled>;
    return compiled_handle<Traits>(std::allocate_shared<compiled>(
        rebound(allocator), std::move(document), std::move(*code), std::move(numbers)));
}

/**
 Checks documents against their meta-schemas, each compiled once: for one compile, or, for a
 dialect's own and with a registry, for every compile given that registry.

 A dialect's own meta-schema is the bundled one, read with the options' defaults, whatever those of
 the compile are, and never from the registry's documents or the resolver: what checks a schema is
 not for the schema's options to change. The dangers of a pattern that the compile accepts are the
 one exception, since the same backend searches the meta-schema's patterns. A custom one is the
 program's, read with the compile's options; and since what it refers to may come from the resolver,
 no registry keeps it.

 A meta-schema is compiled without being checked against its own. So one compile runs inside
 another, never more, however many meta-schemas a resolver answers; and the load still refuses a
 keyword's value of the wrong shape.

 Tip: a validation as @ref basic_schema::validate runs it, so that the first error is the one it
 would give, but it keeps that error alone (@ref first_error_sink).

 @tparam Traits The traits of the compile.
*/
template <traits Traits>
class meta_checker {
public:
    /** The allocator of the compile. */
    using allocator_type = Traits::allocator_type;

    /**
     A checker for one compile, whose dialects `dialects` finds, with `options`; both must outlive
     it.
     Everything it makes is in `allocator`, but what it keeps in the options' registry.
    */
    meta_checker(dialect_finder<Traits>& dialects, const basic_compile_options<Traits>& options,
                 allocator_type allocator)
        : dialects_(dialects),
          options_(options),
          allocator_(allocator),
          compiled_(rebind<compiled_entry>(allocator)) {}

    /**
     Checks `schema` against the meta-schema of the dialect it is read by.

     A Reference Object of OpenAPI 3.0 is not checked: its meta-schema is not the Schema Object's,
     and asks what the load does, that its `$ref` be a string.

     The check uses the parsed numbers where the double differs. When a numeric assertion needs
     a number the traits cannot represent, it returns @ref errc::invalid_number at its source.

     @param schema The document, or the schema inside one.
     @return Nothing when it is valid; else @ref errc::meta_schema_violation, `where` the first
     error's place in the document, after its URI and a `#` when there is one, and `what` its
     keyword;
     @ref errc::schema_too_deep in its place when it nests deeper than any schema a load with these
     options reads; @ref errc::work_limit when the check needs more steps than the options'
     `work_budget`, `where` the schema's place and `what` the meta-schema's URI; the own error of a
     user keyword a custom meta-schema has, at the keyword; or the refusal of the meta-schema
     itself, which of a bundled one only the traits' regex backend can give.
    */
    result<void> check(const checked_schema<Traits>& schema) {
        const auto* object = schema.value->if_object();
        if (schema.read->dialect->id == dialect::openapi3_0 && object != nullptr &&
            object->contains("$ref")) {
            return {};
        }
        const auto meta = meta_schema(*schema.read);
        return meta ? judge(**meta, schema) : result<void>(meta.error());
    }

private:
    template <class T>
    using rebind = std::allocator_traits<allocator_type>::template rebind_alloc<T>;

    /** What ended a check without a verdict, when something did. */
    struct interruption {
        /** A number the traits cannot represent. */
        number_fault number{};
        /** The own error of a user keyword. */
        std::optional<diagnostic> user{};
        /** The end of the budget of work. */
        bool out_of_work = false;

        /** Whether something did. */
        [[nodiscard]] bool happened() const noexcept {
            return number.value != nullptr || user || out_of_work;
        }
    };

    /**
     Checks `schema` against `meta`, as @ref check says.

     Tip: each machine is in a function of its own, so that one is on the stack at a time, and none
     while the meta-schema is compiled. One is 8 KiB, and a target may have 64 KiB of stack.
    */
    result<void> judge(const compiled_schema<Traits>& meta, const checked_schema<Traits>& schema) {
        resource_of<allocator_type> resource(allocator_);
        const boost::json::value& value = *schema.value;
        exact_values<Traits> values(allocator_);
        if (schema.exact != nullptr) {
            values.add_inside(*schema.document, value, schema.exact_place, *schema.exact,
                              schema.uri, resource.get());
        }
        const auto* numbers = values.empty() ? nullptr : &values;
        bool limited = false;
        interruption ended;
        if (is_valid(meta, value, resource.get(), numbers, limited, ended)) {
            return {};
        }
        first_error_sink sink(resource.get());
        if (!ended.happened()) {
            find_first(meta, value, limited, sink, resource.get(), numbers, ended);
        }
        if (ended.user) {
            return in_meta_schema(*ended.user, schema.read->custom);
        }
        if (const number_fault& unsupported = ended.number; unsupported.value != nullptr) {
            const exact_value* const kept = unsupported.source;  // else it is the schema's
            return exact_values<Traits>::refusal(kept != nullptr ? *kept->root : *schema.document,
                                                 kept != nullptr ? kept->uri : schema.uri,
                                                 *unsupported.value, unsupported.keyword,
                                                 resource.get());
        }
        auto where = basic_string<Traits>(schema.pointer, rebind<char>(allocator_));
        if (!ended.out_of_work) {
            where.append(sink.instance_location());
        }
        if (!schema.uri.empty()) {
            make_absolute(where, schema.uri);
        }
        if (ended.out_of_work) {
            return make_diagnostic(errc::work_limit, where,
                                   schema.read->custom.empty()
                                       ? meta_schema_of(schema.read->dialect->id)
                                       : std::string_view(schema.read->custom));
        }
        if (sink.kind() == error_kind::depth_limit) {
            return make_diagnostic(errc::schema_too_deep, where, "");
        }
        return make_diagnostic(errc::meta_schema_violation, where, sink.keyword());
    }

    /**
     How deep a check descends: past every value a meta-schema reads of a schema the load accepts,
     so that what is deeper is a schema too deep. A schema lies at most two steps below the one
     around it, as `/properties/a`, and what its keywords hold three below it, as
     `/dependentRequired/a/0`.
    */
    [[nodiscard]] std::size_t deepest() const noexcept {
        constexpr std::size_t most = std::numeric_limits<std::uint32_t>::max();
        constexpr std::size_t below = 3;
        return options_.max_schema_depth > (most - below) / 2
                   ? most
                   : (2 * options_.max_schema_depth) + below;
    }

    /**
     Whether `document` is valid against `meta`, in `limited` whether a limit was reached, and in
     `ended` what ended the check without a verdict.
    */
    bool is_valid(const compiled_schema<Traits>& meta, const boost::json::value& document,
                  std::pmr::memory_resource& resource, const exact_values<Traits>* numbers,
                  bool& limited, interruption& ended) {
        flag_sink flags;
        machine<Traits, flag_sink> verdict(meta, flags, allocator_, resource,
                                           {
                                               .max_depth = deepest(),
                                               .work_budget = options_.work_budget,
                                               .exact = true,
                                           },
                                           numbers);
        const bool valid = verdict.run(document);
        limited = verdict.limited();
        ended = what_ended(verdict);
        return valid;
    }

    /** Leaves the first error in `sink`, or in `ended` what ended the check without a verdict. */
    void find_first(const compiled_schema<Traits>& meta, const boost::json::value& document,
                    bool limited, first_error_sink& sink, std::pmr::memory_resource& resource,
                    const exact_values<Traits>* numbers, interruption& ended) {
        // The name an error of `propertyNames` is about, which the error refers to.
        value_arena<allocator_type> names(allocator_);
        alternative_bits noted{std::pmr::polymorphic_allocator<std::uint64_t>(&resource)};
        const bool limit_kept = run_first(meta, document, sink, resource,
                                          {
                                              .max_depth = deepest(),
                                              .work_budget = options_.work_budget,
                                              .exact = true,
                                              .noted = &noted,
                                              .names = names.storage(),
                                          },
                                          numbers, ended);
        if (!ended.happened() && (any_bit(noted) || (limited && !limit_kept))) {
            sink.make_room();
            (void)run_first(meta, document, sink, resource,
                            {
                                .max_depth = deepest(),
                                .work_budget = options_.work_budget,
                                .exact = true,
                                .replayed = &noted,
                                .names = names.storage(),
                                .report_limit = limited,
                            },
                            numbers, ended);
        }
    }

    /** Runs `document` against `meta` into `sink`, and gives whether the error of a limit stayed.
     */
    bool run_first(const compiled_schema<Traits>& meta, const boost::json::value& document,
                   first_error_sink& sink, std::pmr::memory_resource& resource,
                   const machine_options& options, const exact_values<Traits>* numbers,
                   interruption& ended) {
        machine<Traits, first_error_sink> run(meta, sink, allocator_, resource, options, numbers);
        (void)run.run(document);
        ended = what_ended(run);
        return run.limit_kept();
    }

    /** What ended `run` without a verdict, when something did. */
    template <class Machine>
    static interruption what_ended(Machine& run) {
        return {
            .number = run.unsupported_number(),
            .user = run.user_error(),
            .out_of_work = run.out_of_work(),
        };
    }

    /** The compiled meta-schema of `read`. */
    result<compiled_handle<Traits>> meta_schema(const resource_dialect& read) {
        const auto known = std::ranges::find(compiled_, &read, &compiled_entry::read);
        if (known != compiled_.end()) {
            return known->schema;
        }
        auto compiled =
            read.custom.empty() ? own_meta_schema(read.dialect->id) : compile_custom(read.custom);
        if (compiled) {
            compiled_.push_back({.read = &read, .schema = *compiled});
        }
        return compiled;
    }

    /** The compiled meta-schema of the dialect `d`, its own: the registry's, else compiled. */
    result<compiled_handle<Traits>> own_meta_schema(dialect d) {
        basic_registry<Traits>* registry = options_.registry;
        if (registry == nullptr) {
            return compile_own(d, allocator_);
        }
        const std::string_view uri = meta_schema_of(d);
        if (auto kept = registry_access::meta_schema(*registry, uri)) {
            // Another compile may have accepted a danger that this one refuses, in its own words.
            return accepts_dangers_of(*kept) ? kept : compile_own(d, allocator_);
        }
        auto compiled = compile_own(d, registry->get_allocator());
        if (compiled) {
            registry_access::keep_meta_schema(*registry, uri, *compiled);
        }
        return compiled;
    }

    /** Whether the options accept each reason a pattern of `meta` is dangerous for. */
    [[nodiscard]] bool accepts_dangers_of(const compiled_schema<Traits>& meta) const noexcept {
        return std::ranges::all_of(meta.code.accepted_regexes, [&](const accepted_regex& a) {
            return without(a.reasons, options_.accept_dangerous_regex) == regex_danger::none;
        });
    }

    /**
     Compiles the meta-schema of the dialect `d` in `allocator`: a bundled document, or, for
     OpenAPI 3.0, a reference to one of its definitions.

     Tip: OpenAPI 3.0's is written in draft 4, which the validator's set may not have, so it is
     read with a set of its own. None of them asserts a format, and naming no format set keeps the
     default one's code out of a program whose own options never name it.
    */
    [[nodiscard]] result<compiled_handle<Traits>> compile_own(dialect d, allocator_type allocator) {
        const basic_compile_options<Traits> options{
            .formats = {},
            .accept_dangerous_regex = options_.accept_dangerous_regex,
        };
        const std::string_view uri = meta_schema_of(d);
        if (d != dialect::openapi3_0) {
            const auto parsed = parse<Traits>(find_meta_schema(uri)->text, allocator);
            return parsed ? compile_value(parsed->value, &parsed->exact_numbers, dialects_, options,
                                          allocator)
                          : result<compiled_handle<Traits>>(parsed.error());
        }
        const std::array<dialect_keywords, 1> draft4_alone{tables_of<draft4>()};
        dialect_finder<Traits> dialects(draft4_alone, options, allocator);
        value_arena<allocator_type> arena(allocator);
        boost::json::value reference(boost::json::object_kind, arena.storage());
        reference.get_object().emplace("$ref", uri);
        return compile_value(reference, nullptr, dialects, options, allocator);
    }

    /** Compiles the custom meta-schema `uri`; what it is refused for is spelled from its URI. */
    result<compiled_handle<Traits>> compile_custom(std::string_view uri) {
        basic_compile_options<Traits> options = options_;
        options.base_uri = uri;
        // What the caller asks of unknown keywords, of formats and of content is about the schema,
        // not about what checks it, whose own vocabularies say whether its formats assert.
        options.unknown = unknown_keywords::dialect_default;
        options.format_assertion = false;
        options.content_assertion = false;
        const basic_parsed_json<Traits>& meta = dialects_.document(uri);
        auto compiled =
            compile_value(meta.value, &meta.exact_numbers, dialects_, options, allocator_);
        if (compiled) {
            return compiled;
        }
        return in_meta_schema(compiled.error(), uri);
    }

    /**
     `fault`, found in the custom meta-schema `uri`, spelled from its URI: a pointer is a place in
     the root's resource, and in another the URI comes first already.
    */
    [[nodiscard]] diagnostic in_meta_schema(const diagnostic& fault, std::string_view uri) const {
        if (!fault.where.empty() && fault.where.front() != '/') {
            return fault;
        }
        auto where = basic_string<Traits>(fault.where, rebind<char>(allocator_));
        make_absolute(where, uri);
        return make_diagnostic(fault.code, where, fault.what);
    }

    /** Compiles `schema`, unchecked, in the dialects of `dialects`, with `options`. */
    result<compiled_handle<Traits>> compile_value(const boost::json::value& schema,
                                                  const exact_table<Traits>* exact,
                                                  dialect_finder<Traits>& dialects,
                                                  const basic_compile_options<Traits>& options,
                                                  allocator_type allocator) {
        exact_values<Traits> numbers(allocator);
        walker<Traits> walk(dialects, options, allocator, std::nullopt, &numbers);
        auto document = walk.run(schema, exact);
        if (!document) {
            return document.error();
        }
        return compile_document<Traits>(std::move(*document), options, allocator,
                                        std::move(numbers));
    }

    /** A meta-schema compiled, or found in the registry. */
    struct compiled_entry {
        /** What it is the meta-schema of. */
        const resource_dialect* read = nullptr;
        /** It. */
        compiled_handle<Traits> schema;
    };

    dialect_finder<Traits>& dialects_;
    const basic_compile_options<Traits>& options_;
    allocator_type allocator_;
    /** The meta-schemas documents were checked against; few, so a scan finds one. */
    std::vector<compiled_entry, rebind<compiled_entry>> compiled_;
};

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_LOADER_META_CHECK_HPP
