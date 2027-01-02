// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Structural errors from operations over caller-owned records. */
#ifndef WEBCPP_INTRUSIVE_ERROR_HPP
#define WEBCPP_INTRUSIVE_ERROR_HPP

#include <webcpp/intrusive/config.hpp>

#include <array>
#include <boost/system/error_code.hpp>
#include <cstddef>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace webcpp::intrusive {
/// Identify a failed structural operation.
///
/// Check the result before reading its value. In verification, a valid witness shape with a
/// different computed root can yield false without an error. By contrast, a truncated witness
/// or missing node can prevent the check itself.
///
/// An operation supplied by the caller can fail in a different category. Preserve its code
/// when passing the failure to another layer.
enum class error {
    invalid_parameters = 1,  ///< Input is outside the operation's domain.
    insufficient_capacity,   ///< An external table, witness or workspace is too small.
    invalid_state,           ///< The supplied structure violates its invariant.
    overflow,                ///< A count, index or aggregate would exceed its representation.
    cycle,                   ///< A child refers to an active ancestor.
    depth_exceeded,          ///< An explicit depth bound would be exceeded.
    already_linked,          ///< A hook already participates in an index.
    wrong_owner,             ///< A record belongs to a different index.
    missing_node,            ///< A required record or commitment is absent.
    conflict,                ///< Two claims for a position are inconsistent.
    stale,                   ///< A cached position belongs to a different snapshot.
};

namespace detail {
/// The first eight ASCII bytes of intrusive distinguish the category across translation units.
class structural_category final : public boost::system::error_category {
    static constexpr const char* describe(int error_number) noexcept {
        constexpr std::array descriptions{
            "invalid parameters", "insufficient capacity", "invalid state",  "arithmetic overflow",
            "cycle detected",     "depth exceeded",        "already linked", "wrong owner",
            "missing node",       "conflicting records",   "stale snapshot",
        };
        return error_number > 0 && error_number <= std::to_underlying(error::stale)
                   ? descriptions[error_number - 1]
                   : "unknown webcpp.intrusive error";
    }

public:
    /// Category shared by structural failures.
    constexpr structural_category() noexcept
        : boost::system::error_category(0x696e747275736976ULL) {}

    /// Return the stable category name.
    const char* name() const noexcept override { return "webcpp.intrusive"; }

    /// Return the text for a structural error.
    std::string message(int error_number) const override { return describe(error_number); }

    /// Return the text for a structural error.
    const char* message(int error_number, char* user_buffer,
                        std::size_t buffer_size) const noexcept override {
        auto const* error_text = describe(error_number);
        if ((user_buffer != nullptr) && (buffer_size != 0u)) {
            auto const copied_count =
                std::string_view(error_text).copy(user_buffer, buffer_size - 1);
            user_buffer[copied_count] = 0;
        }
        return error_text;
    }
};

/// Immutable instance with fixed identity.
inline constexpr structural_category structural_errors{};
}  // namespace detail

/// Access the category for errors raised by this library.
///
/// The category has a stable identity across translation units and the name
/// `webcpp.intrusive`. Check category as well as value before interpreting a numeric code.
///
/// @return The shared structural error category.
[[nodiscard]] inline const boost::system::error_category& category() noexcept {
    return detail::structural_errors;
}

/// Make a Boost.System error code from a structural error.
///
/// The conversion preserves the enumeration value and requires no allocation. Use it to
/// compare a failed operation with a specific structural condition.
///
/// @param error_value Structural error to convert.
/// @return An error code in the webcpp.intrusive category.
[[nodiscard]] inline boost::system::error_code make_error_code(error error_value) noexcept {
    return {std::to_underlying(error_value), category()};
}
}  // namespace webcpp::intrusive

namespace boost::system {
template <>
struct is_error_code_enum<webcpp::intrusive::error> : std::true_type {};
}  // namespace boost::system
#endif
