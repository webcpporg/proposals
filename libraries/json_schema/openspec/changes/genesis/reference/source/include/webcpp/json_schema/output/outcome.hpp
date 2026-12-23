// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 What a validation found: whether the instance is valid, its errors and annotations, kept with the
 compiled schema they point into.

 @see "Output", in the guide.
*/
#ifndef WEBCPP_JSON_SCHEMA_OUTPUT_OUTCOME_HPP
#define WEBCPP_JSON_SCHEMA_OUTPUT_OUTCOME_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/memory/resource.hpp>
#include <webcpp/json_schema/detail/output/record.hpp>
#include <webcpp/json_schema/detail/output/render.hpp>
#include <webcpp/json_schema/detail/vm/machine.hpp>
#include <webcpp/json_schema/errors.hpp>
#include <webcpp/json_schema/output/error.hpp>
#include <webcpp/json_schema/output/message_hook.hpp>
#include <webcpp/json_schema/output/messages.hpp>
#include <webcpp/json_schema/traits.hpp>

#include <boost/json/storage_ptr.hpp>
#include <boost/json/value.hpp>

#include <cstdint>
#include <memory>
#include <memory_resource>
#include <optional>
#include <span>
#include <utility>

namespace webcpp::json_schema {

/**
 The output formats of JSON Schema 2020-12 (core, section 12.4): `flag`, the verdict alone;
 `basic`, the errors as a flat list; `detailed`, as a tree of the failing nodes; `verbose`, every
 node evaluated.

 @see "Output", in the guide.
*/
enum class output_format : std::uint8_t {
    /** The verdict alone. */
    flag,
    /** The errors, as a flat list. */
    basic,
    /** The failing nodes, as a tree. */
    detailed,
    /** Every node evaluated, as a tree. */
    verbose,
};

template <traits Traits>
class basic_outcome;

namespace detail {

/**
 What an outcome shares between its copies: the validation's resource, the compiled schema its
 errors point into, the message hook, and the record, in the validation's allocator.

 @tparam Traits The traits of the schema that validated.
*/
template <traits Traits>
struct outcome_state {
    /**
     The validation's allocator.

     Tip: not named `allocator_type`, which would make `std::allocate_shared` through a
     polymorphic allocator construct the state with the allocator a second time.
    */
    using validation_allocator = Traits::allocator_type;

    /**
     The state of a validation that collects `what`, in `allocator`.

     @param allocator The validation's allocator; the record's arena is over its resource.
     @param compiled The compiled schema, kept alive while the outcome lives.
     @param hook The message hook, whose callable must outlive the outcome.
     @param what What the validation collects.
    */
    outcome_state(validation_allocator allocator,
                  std::shared_ptr<const compiled_schema<Traits>> compiled,
                  const std::optional<basic_message_hook<Traits>>& hook, collect what)
        : allocator(allocator),
          resource(allocator),
          scratch(&resource.get()),
          schema(std::move(compiled)),
          messages(hook),
          events(resource.get(), what) {}

    /** Not copyable: the record's views refer to its own arena. */
    outcome_state(const outcome_state&) = delete;
    /** Not copyable: the record's views refer to its own arena. */
    outcome_state& operator=(const outcome_state&) = delete;
    /** Not movable: the record's arena is over its own resource. */
    outcome_state(outcome_state&&) = delete;
    /** Not movable: the record's arena is over its own resource. */
    outcome_state& operator=(outcome_state&&) = delete;
    /** Gives back the record's arena, then the schema's share. */
    ~outcome_state() = default;

    /** The validation's allocator, which a message is written in. */
    validation_allocator allocator;

    /** The validation's resource, which the record's arena allocates from: first, so it lasts. */
    resource_of<validation_allocator> resource;

    /** The same resource, for the scratch of a report. */
    std::pmr::memory_resource* scratch;

    /** The compiled schema, which the errors' `expected` and keywords point into. */
    std::shared_ptr<const compiled_schema<Traits>> schema;

    /** The hook that writes the messages, in place of the English templates. */
    std::optional<basic_message_hook<Traits>> messages;

    /** What the validation recorded. */
    record events;

    /** Whether the instance is valid. */
    bool valid = false;

    /** The steps of both runs, for the hostile tests. */
    std::uint64_t steps = 0;

    /** How many times the plan ran: 1, or 2 when a failing applicator's alternatives count. */
    std::uint8_t runs = 0;
};

/** The one way a validation makes an outcome from its state. */
struct outcome_access {
    /** The outcome that shares `state`. */
    template <traits Traits>
    static basic_outcome<Traits> make(std::shared_ptr<const outcome_state<Traits>> state) {
        return basic_outcome<Traits>(std::move(state));
    }
};

}  // namespace detail

/**
 What a validation found: the verdict, the errors and the annotations that count, in evaluation
 order.

 Copies share one state, which keeps the compiled schema alive, so an outcome outlives every
 handle on its schema; the instance must outlive the outcome, since each error's `received`
 points into it. Its memory is the validation's allocator's, given back when the last copy goes.

 @tparam Traits The traits of the schema that validated.
 @see "Output", in the guide.
*/
template <traits Traits>
class basic_outcome {
public:
    /**
     Whether the instance is valid.

     @return The verdict, the same `is_valid` gives.
    */
    [[nodiscard]] bool valid() const noexcept { return state_->valid; }

    /**
     The errors that count, in evaluation order: a keyword's own error after its subschemas'.

     @return The errors, which live as long as the outcome.
    */
    [[nodiscard]] std::span<const error> errors() const noexcept { return state_->events.errors(); }

    /**
     The annotations that count, in evaluation order; none under `collect::errors`.

     @return The annotations, which live as long as the outcome.
    */
    [[nodiscard]] std::span<const annotation> annotations() const noexcept {
        return state_->events.annotations();
    }

    /**
     What the validation collected, as its options asked.

     @return The `collect` of the validation.
    */
    [[nodiscard]] collect collected() const noexcept { return state_->events.collected(); }

    /**
     The message of `e`: the hook's, when the validation was given one, else the English template
     of its kind, filled.

     A message is built only when asked.

     @param e An error of this outcome.
     @return The message, in the validation's allocator.
     @throws std::bad_alloc When the allocator throws it; without exceptions, the program ends.
     @see "Output", in the guide.
    */
    [[nodiscard]] basic_string<Traits> message(const error& e) const {
        return detail::message_of(*state_, e);
    }

    /**
     The outcome as a report of 2020-12 (core, section 12.4), in `format`.

     `flag` writes the verdict; `basic` the errors as a flat list, or the annotations of a valid
     instance; `detailed` the failing nodes as the schema nests them; `verbose` every node, which
     needs `collect::everything`. Each error's message is written in it; each annotation's value
     is copied into it. The report needs neither the instance nor the outcome once written.

     @param format The format.
     @param storage The storage of the report.
     @return The report, or @ref errc::output_not_collected for a format that needs more than the
     validation collected.
     @throws std::bad_alloc When the storage or the allocator throws it; without exceptions, the
     program ends.
     @see "Output", in the guide.
    */
    [[nodiscard]] result<boost::json::value> to_json(output_format format,
                                                     boost::json::storage_ptr storage = {}) const {
        const detail::report_writer<Traits> writer(*state_, std::move(storage));
        switch (format) {
            case output_format::flag: return writer.flag();
            case output_format::basic: return writer.basic();
            case output_format::detailed: return writer.detailed();
            case output_format::verbose: return writer.verbose();
        }
        return writer.flag();
    }

    /**
     The state the output formats render: the record, the schema and the hook.

     @return The state, which lives as long as the outcome.
    */
    [[nodiscard]] const detail::outcome_state<Traits>& state() const noexcept { return *state_; }

private:
    friend struct detail::outcome_access;

    explicit basic_outcome(std::shared_ptr<const detail::outcome_state<Traits>> state) noexcept
        : state_(std::move(state)) {}

    std::shared_ptr<const detail::outcome_state<Traits>> state_;
};

/**
 What a validation found, with the default traits.

 @see "Output", in the guide.
*/
using outcome = basic_outcome<default_traits>;

}  // namespace webcpp::json_schema

#endif  // WEBCPP_JSON_SCHEMA_OUTPUT_OUTCOME_HPP
