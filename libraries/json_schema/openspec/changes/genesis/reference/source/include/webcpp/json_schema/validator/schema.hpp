// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 A compiled schema: a shared handle on what a compile built, which validates instances.

 @see "Validating", in the guide.
*/
#ifndef WEBCPP_JSON_SCHEMA_VALIDATOR_SCHEMA_HPP
#define WEBCPP_JSON_SCHEMA_VALIDATOR_SCHEMA_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/compiler/explain.hpp>
#include <webcpp/json_schema/detail/compiler/plan.hpp>
#include <webcpp/json_schema/detail/content/document_stack.hpp>
#include <webcpp/json_schema/detail/json/exact_values.hpp>
#include <webcpp/json_schema/detail/memory/resource.hpp>
#include <webcpp/json_schema/detail/vm/collecting_sink.hpp>
#include <webcpp/json_schema/detail/vm/flag_sink.hpp>
#include <webcpp/json_schema/detail/vm/machine.hpp>
#include <webcpp/json_schema/errors.hpp>
#include <webcpp/json_schema/ir/document.hpp>
#include <webcpp/json_schema/json/parse.hpp>
#include <webcpp/json_schema/output/error.hpp>
#include <webcpp/json_schema/output/message_hook.hpp>
#include <webcpp/json_schema/output/outcome.hpp>
#include <webcpp/json_schema/traits.hpp>
#include <webcpp/json_schema/validator/options.hpp>

#include <boost/json/value.hpp>

#include <concepts>
#include <cstdint>
#include <memory>
#include <memory_resource>
#include <new>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace webcpp::json_schema {

template <traits Traits>
class basic_schema;

namespace detail {

/** The one way a compile makes a schema from what it built. */
struct schema_access {
    /** The schema that shares `compiled`. */
    template <traits Traits>
    static basic_schema<Traits> make(std::shared_ptr<const compiled_schema<Traits>> compiled) {
        return basic_schema<Traits>(std::move(compiled));
    }
};

/**
 What a validation allocates for its outcome: the state the outcome shares, and the documents its
 errors point into, which are freed first, into the state's resource.

 @tparam Traits The traits of the schema that validates.
*/
template <traits Traits>
struct validation_state {
    /** The state of a validation that collects `what`, in `allocator`, and no document. */
    validation_state(const Traits::allocator_type& allocator,
                     std::shared_ptr<const compiled_schema<Traits>> compiled,
                     const std::optional<basic_message_hook<Traits>>& hook, collect what)
        : outcome(allocator, std::move(compiled), hook, what), documents(outcome.resource.get()) {}

    /** What the outcome shares between its copies. */
    outcome_state<Traits> outcome;

    /** The documents read from the instance's strings that the outcome's errors point into. */
    document_stack documents;
};

}  // namespace detail

/**
 A compiled schema: a handle that shares the immutable document and plan a compile built.

 Copies share one compiled schema, which lives as long as the last of them, in the allocator the
 compile was given. Every member is `const` and the compiled schema is never changed, so one schema
 validates any number of instances, on any number of threads at once, as its regex backend's
 thread strategy allows: the default backend's is `shared`.

 @tparam Traits The traits of the validator that compiled it.
 @see "Validating", in the guide.
*/
template <traits Traits>
class basic_schema {
public:
    /** The allocator of the compiled schema, and of a validation's scratch. */
    using allocator_type = Traits::allocator_type;

    /** The options of a validation. */
    using validate_options = basic_validate_options<Traits>;

    /** What a validation found. */
    using outcome_type = basic_outcome<Traits>;

    /**
     Whether `instance` is valid against the schema.

     It records nothing and short-circuits: a node stops at its first failing keyword, `allOf` at
     its first failing subschema, `anyOf` at its first passing one and `oneOf` at its second. It
     runs on an explicit stack, so no nesting of the schema or of the instance reaches the C++
     stack. It allocates nothing
     for an instance nesting at most 32 levels, whose names are shorter than about 240 bytes, but
     what a pattern's search, a format's check or a content that is parsed asks, and past that
     through `allocator`.

     It fails closed: when it reaches a limit, a value nested deeper than `options.max_depth`, the
     step budget of a pattern's search or its own budget of work, the instance is invalid, wherever
     in the schema that is, also where a failed subschema would make it valid. So it is where a
     pattern would search a string or a name that is not UTF-8, which it is never given. So it is
     too when a user keyword answers an error, when an assertion needs the number of an infinity or
     a NaN, and, with exceptions, when the storage runs out: @ref validate gives each of these three
     as its error.

     @param instance The instance.
     @param options The options; `is_valid` reads `max_depth`, `max_content_depth` and
     `work_budget`.
     @param allocator The allocator of the validation's scratch and of the patterns' searches.
     @return Whether the instance is valid, and was found so within the limits.
     @note When the allocator throws `std::bad_alloc`, the answer is `false`; without exceptions,
     the program ends.
     @see "Validating", in the guide.
    */
    [[nodiscard]] bool is_valid(const boost::json::value& instance,
                                const validate_options& options = validate_options(),
                                allocator_type allocator = {}) const {
        return guarded_decide(instance, nullptr, options, allocator);
    }

    /**
     Whether `instance`, read by @ref parse, is valid against the schema, its numbers those that its
     text writes.

     It is as the other overload, which has the numbers of a `boost::json::value`: one that a double
     does not hold is the nearest double there. A number that an assertion needs, and that the
     traits' number type cannot hold, makes the instance invalid: @ref validate says that it is why.

     Tip: a template, so that a value written in braces is still a `boost::json::value`.

     @tparam Parsed @ref basic_parsed_json of the schema's traits.
     @param instance The instance.
     @param options The options, as the other overload's.
     @param allocator The allocator of the validation's scratch and of the patterns' searches.
     @return Whether the instance is valid, and was found so within the limits.
     @see "Exact numbers", in the guide.
    */
    template <std::same_as<basic_parsed_json<Traits>> Parsed>
    [[nodiscard]] bool is_valid(const Parsed& instance,
                                const validate_options& options = validate_options(),
                                allocator_type allocator = {}) const {
        return guarded_decide(instance.value, &instance.exact_numbers, options, allocator);
    }

    /**
     Validates `instance`, collecting what `options.what` asks.

     Every branch is evaluated in full, so every error is reported, a keyword's own error after
     its subschemas'. A failed alternative of `anyOf` or `oneOf` does not count when the
     applicator passes, nor the operand of `not`, nor a failed `if`, nor an item that does not
     match `contains`. When the instance is invalid and an `anyOf` or `oneOf` failed with no
     passing alternative, the plan runs once more from the top, keeping that applicator's failed
     alternatives: at most two runs, whatever the nesting, and @ref is_valid's when a limit was
     reached.

     A value nested deeper than `options.max_depth` is an error of kind `depth_limit`, as a content
     that asserts is when it nests too deep to be parsed, and a pattern whose search reaches its
     step budget one of kind `pattern_limit`. Either makes the instance invalid, wherever in the
     schema it is, and the outcome holds the error: it says that the validation could not finish,
     not that the instance is wrong, and a higher limit, where an option sets it, may accept it.
     Only a branch @ref is_valid does not reach, such as an alternative after one that passed, may
     meet a limit and leave the instance valid, without that branch's annotations.

     A string or a member's name that is not UTF-8 is never given to a pattern: where one would
     search it, it rejects the instance in the same way, with an error of kind `invalid_utf8`.

     A run that needs more steps than `options.work_budget` ends, and what it collected is dropped.
     The verdict is then @ref is_valid's with the same options, whose own run is shorter: an
     instance invalid has one error, of kind `work_limit` at the root. For one that is valid, the
     answer is the error @ref errc::work_limit when annotations were asked for, since they are lost.
     Each run has the whole budget.

     A user keyword that answers an error ends the validation, wherever in the schema it is, also in
     a branch that @ref is_valid does not reach. So does an assertion that needs the number of an
     infinity, which is what Boost.JSON makes of a number past every double, or of a NaN.

     With `options.what` past `collect::errors`, the outcome holds the annotations of the keywords
     of every node that passed, with its parents: the values of the meta-data, `format`, content
     and unknown keywords, and the names or the items the applicators evaluated. Nothing is
     annotated on a name `propertyNames` reads.

     @param instance The instance; it must outlive the outcome, whose errors point into it.
     @param options The options: what to collect, the message hook and the limits.
     @param allocator The allocator of the outcome and of the validation's scratch.
     @return The outcome, which keeps the compiled schema alive; or an error, a user keyword's own,
     its code, with the keyword's location in the schema and its name,
     @ref errc::invalid_number, with the place in the instance of an infinity or a NaN, or of the
     string whose content holds it, and the keyword that needed its number,
     @ref errc::work_limit, which names nothing, for annotations the budget did not suffice for, or
     @ref errc::not_enough_memory, which names nothing, when the allocator threw `std::bad_alloc`,
     or a format's check or a user keyword did: whose memory ran out is not known.
     @note Without exceptions, an allocator that has no more storage ends the program.
     @see "Validating", in the guide.
    */
    [[nodiscard]] result<outcome_type> validate(
        const boost::json::value& instance, const validate_options& options = validate_options(),
        allocator_type allocator = {}) const {
        return guarded_collect(instance, nullptr, options, allocator);
    }

    /**
     Validates `instance`, read by @ref parse, its numbers those that its text writes.

     It is as the other overload, but for the numbers: one that an assertion needs, and that the
     traits' number type cannot hold, ends the validation, wherever in the schema it is.
     The errors' `received()` is the document's value, whose double may denote another number than
     the one judged.

     @tparam Parsed @ref basic_parsed_json of the schema's traits.
     @param instance The instance; it must outlive the outcome, whose errors point into it.
     @param options The options: what to collect, the message hook and the limits.
     @param allocator The allocator of the outcome and of the validation's scratch.
     @return The outcome, or an error as the other overload's, or @ref errc::invalid_number, `where`
     the number's pointer in the instance, or its location in the schema for one of a `const` or an
     `enum`, and `what` the keyword that needed it.
     @see "Exact numbers", in the guide.
    */
    template <std::same_as<basic_parsed_json<Traits>> Parsed>
    [[nodiscard]] result<outcome_type> validate(
        const Parsed& instance, const validate_options& options = validate_options(),
        allocator_type allocator = {}) const {
        return guarded_collect(instance.value, &instance.exact_numbers, options, allocator);
    }

    /**
     The plan @ref is_valid runs, as text, for a reader who asks what a schema compiled to.

     A block is a line `block <n> <resource URI>#<pointer>`, one for each schema applied, in the
     order a breadth-first walk from the root reaches them; each of its instructions is a line with
     its index, its name, its operands in words and, after a semicolon between spaces, the absolute
     location of its keyword. After the blocks comes a line for each pattern that compiled though
     dangerous, its reasons accepted.

     @note The text is for a person: the instructions, and what the compiler makes of a schema,
     change between versions.

     @param allocator The allocator of the text and of the scratch.
     @return The text.
     @throws std::bad_alloc When the allocator throws it; without exceptions, the program ends.
     @see "The plan", in the guide.
    */
    [[nodiscard]] basic_string<Traits> explain(allocator_type allocator = {}) const {
        detail::resource_of<allocator_type> resource(allocator);
        const std::pmr::string text = detail::explain(compiled_->document, compiled_->code,
                                                      detail::plan_list::flag, resource.get());
        using rebound = std::allocator_traits<allocator_type>::template rebind_alloc<char>;
        return basic_string<Traits>(std::string_view(text), rebound(allocator));
    }

    /**
     The document of the IR the schema was compiled from.

     @return The document, which lives as long as the schema.
    */
    [[nodiscard]] const ir::basic_document<Traits>& ir() const noexcept {
        return compiled_->document;
    }

    /**
     The allocator of the compiled schema.

     @return The allocator the compile was given.
    */
    [[nodiscard]] allocator_type get_allocator() const noexcept {
        return compiled_->document.get_allocator();
    }

private:
    friend struct detail::schema_access;

    explicit basic_schema(std::shared_ptr<const detail::compiled_schema<Traits>> compiled) noexcept
        : compiled_(std::move(compiled)) {}

    /** The numbers of an instance that its values do not hold. */
    using exact_numbers = detail::exact_values<Traits>;

    /** What a validation allocates for its outcome. */
    using validation = detail::validation_state<Traits>;

    /** How a run that collects ended. */
    struct run_end {
        /** Its verdict. */
        bool valid = false;
        /** Whether it reached a limit. */
        bool limited = false;
        /** Whether the error of one is in the record. */
        bool limit_kept = false;
        /** Whether it ended at its budget, so that the record holds a part of what it is about. */
        bool out_of_work = false;
        /** The error that ended it: a user keyword's, or that of a number. */
        std::optional<diagnostic> erred{};
    };

    /**
     Calls `use` with the numbers that `exact` has of `instance`, or null where there is no `exact`:
     the instance was not read with one.
    */
    template <class Use>
    static auto with_numbers(const boost::json::value& instance,
                             const detail::exact_table<Traits>* exact,
                             const allocator_type& allocator, Use use) {
        if (exact == nullptr) {
            return use(static_cast<const exact_numbers*>(nullptr));
        }
        detail::resource_of<allocator_type> scratch(allocator);
        exact_numbers numbers(allocator);
        numbers.add(instance, *exact, {}, scratch.get());
        return use(static_cast<const exact_numbers*>(&numbers));
    }

    /** What @ref is_valid answers, of an instance read with `exact`, or with null for a value. */
    [[nodiscard]] bool guarded_decide(const boost::json::value& instance,
                                      const detail::exact_table<Traits>* exact,
                                      const validate_options& options,
                                      const allocator_type& allocator) const {
        const auto answer = [&] {
            return with_numbers(instance, exact, allocator, [&](const exact_numbers* numbers) {
                return decide(instance, numbers, options, allocator);
            });
        };
#ifndef WEBCPP_JSON_SCHEMA_NO_EXCEPTIONS
        try {
            return answer();
        } catch (const std::bad_alloc&) {
            return false;
        }
#else
        return answer();
#endif
    }

    /** What @ref validate answers, of an instance read with `exact`, or with null for a value. */
    [[nodiscard]] result<outcome_type> guarded_collect(const boost::json::value& instance,
                                                       const detail::exact_table<Traits>* exact,
                                                       const validate_options& options,
                                                       const allocator_type& allocator) const {
        const auto answer = [&] {
            return with_numbers(instance, exact, allocator, [&](const exact_numbers* numbers) {
                return collect_outcome(instance, numbers, options, allocator);
            });
        };
#ifndef WEBCPP_JSON_SCHEMA_NO_EXCEPTIONS
        try {
            return answer();
        } catch (const std::bad_alloc&) {
            return detail::make_diagnostic(errc::not_enough_memory, {}, {});
        }
#else
        return answer();
#endif
    }

    /** The limits of `options`, for a run that records nothing, with the instance's `numbers`. */
    static detail::machine_options limits_of(const validate_options& options,
                                             const exact_numbers* numbers) {
        return {
            .max_depth = options.max_depth,
            .max_content_depth = options.max_content_depth.levels(),
            .work_budget = options.work_budget,
            .exact = numbers != nullptr,
        };
    }

    /** `numbers`, for a run: null when there is none, so that no value is looked for in it. */
    static const exact_numbers* unless_empty(const exact_numbers* numbers) noexcept {
        return numbers == nullptr || numbers->empty() ? nullptr : numbers;
    }

    /** What @ref is_valid answers, but that it throws what the allocator throws. */
    [[nodiscard]] bool decide(const boost::json::value& instance, const exact_numbers* numbers,
                              const validate_options& options,
                              const allocator_type& allocator) const {
        detail::resource_of<allocator_type> resource(allocator);
        detail::flag_sink sink;
        detail::machine<Traits, detail::flag_sink> evaluation(
            *compiled_, sink, allocator, resource.get(), limits_of(options, numbers),
            unless_empty(numbers));
        return evaluation.run(instance);
    }

    /**
     Runs the plan over `instance` as `options` say, into the record of `whole` in place of what it
     holds.

     Tip: each machine is in a function of its own, so that one is on the stack at a time. One is
     8 KiB, and a target may have 64 KiB of stack.
    */
    run_end collect_run(const boost::json::value& instance, const exact_numbers* numbers,
                        detail::machine_options options, validation& whole,
                        const allocator_type& allocator) const {
        detail::outcome_state<Traits>& state = whole.outcome;
        state.events.reset();
        whole.documents.clear();
        options.names = state.events.storage();
        detail::collecting_sink sink(state.events);
        detail::machine<Traits, detail::collecting_sink> run(
            *compiled_, sink, allocator, state.resource.get(), std::move(options),
            unless_empty(numbers));
        run_end end;
        end.valid = run.run(instance);
        end.limited = run.limited();
        end.limit_kept = run.limit_kept();
        end.out_of_work = run.out_of_work();
        end.erred = run.user_error();
        if (const auto bad = run.unsupported_number(); bad.value != nullptr) {
            const bool kept = bad.source != nullptr;  // by js::parse, else it is the instance's
            end.erred = exact_numbers::refusal(kept ? *bad.source->root : instance,
                                               kept ? bad.source->uri : std::string_view{},
                                               *bad.value, bad.keyword, state.resource.get());
        }
        run.take_documents(whole.documents);
        state.steps += run.steps();
        ++state.runs;
        return end;
    }

    /** The record of `whole`, of a run out of work: the verdict alone, and its error. */
    void collect_verdict(const boost::json::value& instance, const validate_options& options,
                         validation& whole, const allocator_type& allocator) const {
        detail::outcome_state<Traits>& state = whole.outcome;
        state.events.reset();
        whole.documents.clear();
        detail::collecting_sink sink(state.events);
        detail::machine<Traits, detail::collecting_sink> verdict(
            *compiled_, sink, allocator, state.resource.get(), limits_of(options, nullptr));
        verdict.conclude(instance, state.valid);
    }

    /** What @ref validate answers, but that it throws what the allocator throws. */
    [[nodiscard]] result<outcome_type> collect_outcome(const boost::json::value& instance,
                                                       const exact_numbers* numbers,
                                                       const validate_options& options,
                                                       const allocator_type& allocator) const {
        using rebound = std::allocator_traits<allocator_type>::template rebind_alloc<validation>;
        const auto whole = std::allocate_shared<validation>(
            rebound(allocator), allocator, compiled_, options.messages, options.what);
        const std::shared_ptr<detail::outcome_state<Traits>> state(whole, &whole->outcome);
        detail::alternative_bits noted{
            std::pmr::polymorphic_allocator<std::uint64_t>(&state->resource.get())};
        detail::machine_options first = limits_of(options, numbers);
        first.noted = &noted;
        run_end end = collect_run(instance, numbers, std::move(first), *whole, allocator);
        if (end.erred) {
            return *end.erred;
        }
        // At a limit the verdict is is_valid's, which ends at those it reaches.
        state->valid = end.limited ? decide(instance, numbers, options, allocator) : end.valid;
        // P4: once more, from the top, never nested
        if (!end.out_of_work && !state->valid &&
            (detail::any_bit(noted) || (end.limited && !end.limit_kept))) {
            detail::machine_options second = limits_of(options, numbers);
            second.replayed = &noted;
            second.report_limit = end.limited;
            end = collect_run(instance, numbers, std::move(second), *whole, allocator);
            if (end.erred) {
                return *end.erred;
            }
        }
        if (end.out_of_work && state->valid && options.what != collect::errors) {
            return detail::make_diagnostic(errc::work_limit, {}, {});
        }
        if (end.out_of_work) {
            collect_verdict(instance, options, *whole, allocator);
        }
        state->events.finish();
        return detail::outcome_access::make<Traits>(state);
    }

    std::shared_ptr<const detail::compiled_schema<Traits>> compiled_;
};

/**
 A compiled schema, with the default traits.

 @see "Validating", in the guide.
*/
using schema = basic_schema<default_traits>;

}  // namespace webcpp::json_schema

#endif  // WEBCPP_JSON_SCHEMA_VALIDATOR_SCHEMA_HPP
