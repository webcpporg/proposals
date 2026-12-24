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
#include <webcpp/json_schema/detail/memory/resource.hpp>
#include <webcpp/json_schema/detail/vm/collecting_sink.hpp>
#include <webcpp/json_schema/detail/vm/flag_sink.hpp>
#include <webcpp/json_schema/detail/vm/machine.hpp>
#include <webcpp/json_schema/errors.hpp>
#include <webcpp/json_schema/ir/document.hpp>
#include <webcpp/json_schema/output/error.hpp>
#include <webcpp/json_schema/output/message_hook.hpp>
#include <webcpp/json_schema/output/outcome.hpp>
#include <webcpp/json_schema/traits.hpp>
#include <webcpp/json_schema/validator/options.hpp>

#include <boost/json/value.hpp>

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

     It fails closed: when it reaches a limit, a value nested deeper than `options.max_depth` or the
     step budget of a pattern's search, the instance is invalid, wherever in the schema that is,
     also where a failed subschema would make it valid. So it is when a user keyword answers an
     error, and, with exceptions, when the storage runs out: @ref validate gives either as its
     error.

     @param instance The instance.
     @param options The options; `is_valid` reads `max_depth`.
     @param allocator The allocator of the validation's scratch and of the patterns' searches.
     @return Whether the instance is valid, and was found so within the limits.
     @note When the allocator throws `std::bad_alloc`, the answer is `false`; without exceptions,
     the program ends.
     @see "Validating", in the guide.
    */
    [[nodiscard]] bool is_valid(const boost::json::value& instance,
                                const validate_options& options = validate_options(),
                                allocator_type allocator = {}) const {
#ifndef WEBCPP_JSON_SCHEMA_NO_EXCEPTIONS
        try {
            return decide(instance, options, allocator);
        } catch (const std::bad_alloc&) {
            return false;
        }
#else
        return decide(instance, options, allocator);
#endif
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

     A user keyword that answers an error ends the validation, wherever in the schema it is, also in
     a branch that @ref is_valid does not reach.

     With `options.what` past `collect::errors`, the outcome holds the annotations of the keywords
     of every node that passed, with its parents: the values of the meta-data, `format`, content
     and unknown keywords, and the names or the items the applicators evaluated. Nothing is
     annotated on a name `propertyNames` reads.

     @param instance The instance; it must outlive the outcome, whose errors point into it.
     @param options The options: what to collect, the message hook and `max_depth`.
     @param allocator The allocator of the outcome and of the validation's scratch.
     @return The outcome, which keeps the compiled schema alive; or an error, a user keyword's own,
     its code, with the keyword's location in the schema and its name, or
     @ref errc::not_enough_memory, which names nothing, when the allocator threw `std::bad_alloc`.
     @note Without exceptions, an allocator that has no more storage ends the program.
     @see "Validating", in the guide.
    */
    [[nodiscard]] result<outcome_type> validate(
        const boost::json::value& instance, const validate_options& options = validate_options(),
        allocator_type allocator = {}) const {
#ifndef WEBCPP_JSON_SCHEMA_NO_EXCEPTIONS
        try {
            return collect_outcome(instance, options, allocator);
        } catch (const std::bad_alloc&) {
            return detail::make_diagnostic(errc::not_enough_memory, {}, {});
        }
#else
        return collect_outcome(instance, options, allocator);
#endif
    }

    /**
     The plan @ref is_valid runs, as text, for a reader who asks what a schema compiled to.

     A block is a line `block <n> <resource URI>#<pointer>`, one for each schema applied, in the
     order a breadth-first walk from the root reaches them; each of its instructions is a line with
     its index, its name, its operands in words and, after ` ; `, the absolute location of its
     keyword. After the blocks comes a line for each pattern that compiled though dangerous, its
     reasons accepted.

     @note The text is for a person: the instructions, and what the compiler makes of a schema,
     change between versions.

     @param allocator The allocator of the text and of the scratch.
     @return The text.
     @throws std::bad_alloc When the allocator throws it; without exceptions, the program ends.
     @see "Compiling", in the guide.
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

    /** What @ref is_valid answers, but that it throws what the allocator throws. */
    [[nodiscard]] bool decide(const boost::json::value& instance, const validate_options& options,
                              const allocator_type& allocator) const {
        detail::resource_of<allocator_type> resource(allocator);
        detail::flag_sink sink;
        detail::machine<Traits, detail::flag_sink> evaluation(*compiled_, sink, allocator,
                                                              resource.get(),
                                                              {
                                                                  .max_depth = options.max_depth,
                                                                  .noted = nullptr,
                                                                  .replayed = nullptr,
                                                                  .names = {},
                                                                  .report_limit = false,
                                                              });
        return evaluation.run(instance);
    }

    /** What @ref validate answers, but that it throws what the allocator throws. */
    [[nodiscard]] result<outcome_type> collect_outcome(const boost::json::value& instance,
                                                       const validate_options& options,
                                                       const allocator_type& allocator) const {
        using validation = detail::validation_state<Traits>;
        using rebound = std::allocator_traits<allocator_type>::template rebind_alloc<validation>;
        const auto whole = std::allocate_shared<validation>(
            rebound(allocator), allocator, compiled_, options.messages, options.what);
        const std::shared_ptr<detail::outcome_state<Traits>> state(whole, &whole->outcome);
        std::pmr::memory_resource& resource = state->resource.get();
        detail::alternative_bits noted{std::pmr::polymorphic_allocator<std::uint64_t>(&resource)};
        bool limited = false;     // a limit was reached
        bool limit_kept = false;  // and its error is in the record
        {
            detail::collecting_sink sink(state->events);
            detail::machine<Traits, detail::collecting_sink> first(
                *compiled_, sink, allocator, resource,
                {
                    .max_depth = options.max_depth,
                    .noted = &noted,
                    .replayed = nullptr,
                    .names = state->events.storage(),
                    .report_limit = false,
                });
            state->valid = first.run(instance);
            state->steps = first.steps();
            state->runs = 1;
            if (const auto erred = first.user_error()) {
                return *erred;
            }
            limited = first.limited();
            limit_kept = first.limit_kept();
            first.take_documents(whole->documents);
        }
        if (limited) {  // the verdict is is_valid's, which ends at the limits it reaches
            state->valid = decide(instance, options, allocator);
        }
        // P4: once more, from the top, never nested
        if (!state->valid && (detail::any_bit(noted) || (limited && !limit_kept))) {
            state->events.reset();
            whole->documents.clear();
            detail::collecting_sink sink(state->events);
            detail::machine<Traits, detail::collecting_sink> second(
                *compiled_, sink, allocator, resource,
                {
                    .max_depth = options.max_depth,
                    .noted = nullptr,
                    .replayed = &noted,
                    .names = state->events.storage(),
                    .report_limit = limited,
                });
            (void)second.run(instance);
            if (const auto erred = second.user_error()) {
                return *erred;
            }
            second.take_documents(whole->documents);
            state->steps += second.steps();
            state->runs = 2;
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
