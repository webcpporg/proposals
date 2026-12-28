// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The format set: the checks `format` calls, each under the name a schema gives it.

 @see "Options", in the guide.
*/
#ifndef WEBCPP_JSON_SCHEMA_FORMATS_FORMAT_SET_HPP
#define WEBCPP_JSON_SCHEMA_FORMATS_FORMAT_SET_HPP

#include <webcpp/json_schema/config.hpp>

#include <boost/compat/function_ref.hpp>

#include <cstdint>
#include <memory_resource>
#include <optional>
#include <span>
#include <string_view>

namespace webcpp::json_schema {

/**
 One format: its name, as `format` names it, and the check of a string.

 Its functions must outlive every schema compiled with a set that holds it, and are called from
 each thread that validates with one, so at the same time.

 @see "Formats", in the guide.
*/
struct format_entry {
    /** The format's name, for example `date-time`. */
    std::string_view name{};

    /** Whether a string, UTF-8 as the instance has it, is of the format. */
    boost::compat::function_ref<bool(std::string_view) noexcept> check;

    /**
     When set, called by a validation in place of `check`, with the validation's resource, for a
     check that needs memory.

     A `std::bad_alloc` it lets through ends the validation as `errc::not_enough_memory`, whether
     the resource threw it or memory of the check's own ran out, which the validation cannot tell;
     anything else it throws, the validation throws.
    */
    std::optional<boost::compat::function_ref<bool(std::string_view, std::pmr::memory_resource&)>>
        check_in = std::nullopt;

    /**
     When set, the steps that the check of a string takes, for the budget of the validation
     (`validate_options::work_budget`).

     The validation ends before a check it has not the steps for. A step is about 20 nanoseconds.

     Without it, a check counts one step, and one more for each 8 bytes: set it for one that takes
     longer than a time in proportion to the text.
    */
    std::optional<boost::compat::function_ref<std::uint64_t(std::string_view) noexcept>> work =
        std::nullopt;
};

/**
 The formats a compile knows, which the user extends or replaces.

 When `format` asserts, a string is checked by the first entry of its name, other types pass, and
 a failure is an error of kind `error_kind::format`; a name the set does not hold is an annotation
 only. A set replaces @ref default_formats; to extend that one, copy its entries after one's own.

 The entries must outlive the compile, and their functions every schema compiled with them.

 @see "Formats", in the guide.
*/
using format_set = std::span<const format_entry>;

}  // namespace webcpp::json_schema

#endif  // WEBCPP_JSON_SCHEMA_FORMATS_FORMAT_SET_HPP
