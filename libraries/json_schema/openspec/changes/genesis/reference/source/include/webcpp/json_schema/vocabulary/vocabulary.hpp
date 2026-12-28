// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 User vocabularies: keywords a program adds, each an assertion or an annotation that works as an
 official keyword does.

 @see "User vocabularies", in the guide.
*/
#ifndef WEBCPP_JSON_SCHEMA_VOCABULARY_VOCABULARY_HPP
#define WEBCPP_JSON_SCHEMA_VOCABULARY_VOCABULARY_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/dialects/dialect.hpp>
#include <webcpp/json_schema/ir/keyword.hpp>
#include <webcpp/json_schema/traits.hpp>

#include <boost/compat/function_ref.hpp>
#include <boost/json/storage_ptr.hpp>
#include <boost/json/value.hpp>
#include <boost/system/result.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace webcpp::json_schema {

/**
 What a user keyword's `validate` receives: the keyword's value and the instance it applies to.

 @see "User vocabularies", in the guide.
*/
struct user_call {
    /** The keyword's value in the schema. */
    const boost::json::value& value;

    /** The value at the instance location the keyword applies to; of one of its types. */
    const boost::json::value& instance;
};

/**
 A keyword of a user vocabulary: its name and the functions that check its value and decide an
 instance.

 It loads as `ir::keyword_kind::user` and fails with errors of kind `error_kind::user`. Its value is
 data, never a schema: the keyword is an assertion or an annotation, not an applicator. Its
 `validate` and `work` must outlive every schema compiled with it, and are called at once by threads
 that validate at once; the rest of it must outlive the load, the compile or the emit that is given
 it. What a function throws, the call that asked it throws; but a `std::bad_alloc` in a validation
 ends it as `errc::not_enough_memory`, whose memory it was the validation cannot tell.

 @tparam Traits The traits of the validator that reads it.
 @see "User vocabularies", in the guide.
*/
template <traits Traits>
struct basic_user_keyword {
    /** The keyword as a schema writes it; one an active official or user keyword takes conflicts.
     */
    std::string_view name{};

    /**
     Checks the keyword's value at load; an error refuses the load, naming the keyword
     (@ref errc::invalid_keyword_value).
    */
    boost::compat::function_ref<boost::system::result<void>(const boost::json::value&)> check;

    /**
     Decides an instance: true when it satisfies the keyword.

     A run asks it once for each value of a type in `applies_to` it applies the keyword to, and
     @ref basic_schema::validate may take three runs. An error is an operational failure: it ends
     the validation, `validate` returns it as its result's error, with the keyword's location, and
     `is_valid` answers `false`.
    */
    boost::compat::function_ref<boost::system::result<bool>(const user_call&)> validate;

    /**
     When set, the steps that `validate` takes for a call, for the budget of the validation
     (`validate_options::work_budget`).

     The validation ends before a `validate` it has not the steps for. A step is about 20
     nanoseconds.

     Without it, a call counts one step, whatever it does: set it for a `validate` that takes
     longer, or whose time grows with the instance.
    */
    std::optional<boost::compat::function_ref<std::uint64_t(const user_call&) noexcept>> work =
        std::nullopt;

    /**
     The instance types the keyword applies to; values of other types pass untouched.

     A number with no fraction is an `integer`, `9.0` too, as for `type` from draft 6 on.
    */
    ir::type_set applies_to = ir::type_set::all();

    /** Whether the keyword annotates its value on an instance of its types that passes it. */
    bool annotates = false;

    /**
     Writes the keyword for a target dialect, in the storage given: an object, whose members the
     emitter writes in the keyword's place, as they are, after the node's other keywords; one
     without members leaves the keyword out.

     The keyword has no form in the target (@ref errc::unrepresentable) when it answers an error,
     or what is not an object, or a member the node has already.

     Without it the emitter copies the keyword, when its name means nothing to the target.
    */
    std::optional<boost::compat::function_ref<boost::system::result<boost::json::value>(
        const boost::json::value&, dialect, const boost::json::storage_ptr&)>>
        write{};
};

/**
 Where a user vocabulary's keywords are recognized.

 @see "User vocabularies", in the guide.
*/
enum class activation : std::uint8_t {
    /** In every resource. */
    always,

    /** Only in a resource whose meta-schema's `$vocabulary` lists the vocabulary's URI. */
    when_declared,
};

/**
 A user vocabulary: its URI, its keywords, and where they are recognized.

 A required vocabulary of a meta-schema's `$vocabulary` is known when its URI is a user
 vocabulary's, as when it is an official one.

 @tparam Traits The traits of the validator that reads it.
 @see "User vocabularies", in the guide.
*/
template <traits Traits>
struct basic_vocabulary {
    /** The vocabulary's URI, as a meta-schema's `$vocabulary` names it. */
    std::string_view uri{};

    /** The vocabulary's keywords. */
    std::span<const basic_user_keyword<Traits>> keywords{};

    /** Where the keywords are recognized. */
    activation active = activation::always;
};

}  // namespace webcpp::json_schema

#endif  // WEBCPP_JSON_SCHEMA_VOCABULARY_VOCABULARY_HPP
