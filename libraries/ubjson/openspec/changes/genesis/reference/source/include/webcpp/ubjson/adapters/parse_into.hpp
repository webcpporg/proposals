// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_UBJSON_ADAPTERS_PARSE_INTO_HPP
#define WEBCPP_UBJSON_ADAPTERS_PARSE_INTO_HPP

#include <webcpp/ubjson/config.hpp>

#include <webcpp/ubjson/adapters/binding.hpp>
#include <webcpp/ubjson/adapters/handler.hpp>
#include <webcpp/ubjson/detail/machine.hpp>
#include <webcpp/ubjson/error.hpp>
#include <webcpp/ubjson/options.hpp>
#include <webcpp/ubjson/types.hpp>

#include <webcpp/wire/project.hpp>

#include <boost/assert/source_location.hpp>
#include <boost/system/error_code.hpp>
#include <boost/system/system_error.hpp>

#include <cstddef>
#include <string_view>

namespace webcpp::ubjson {

// readability-trailing-comma takes the comma after an empty {} argument for a
// trailing comma of that list.
// NOLINTBEGIN(readability-trailing-comma)
/** Decode exactly one root directly into an application destination.

    The parser drives wire::typed_reader through adapters::wire_handler; no
    index and no intermediate value is built. The input is one root,
    optionally preceded and followed by no-op bytes; any other trailing byte
    is trailing_data. Records are closed: a missing, unknown or repeated key
    is missing_field, unknown_field or duplicate_key, unless `projection`
    selects wire::unknown_keys::ignore for unknown keys. Integers convert
    exactly (integer_overflow), a high-precision number converts only when
    its value is an integer (unsupported_value otherwise), floats keep their
    bits, std::string accepts S and C, and std::vector<std::byte> accepts an
    array of integers from 0 to 255 (`[$U#n` is its compact form). A root
    sequence or map can hold a prefix of complete entries after a failure;
    a record or scalar root is assigned only on success. The input must not
    alias the destination.
    @tparam T Destination type.
    @param out Destination.
    @param input One complete UBJSON root.
    @param ec Cleared on success, otherwise the first failure.
    @param options Budgets of the root.
    @param projection Policy for unknown record keys.
*/
template <adapters::destination T>
void parse_into(T& out, byte_view input, boost::system::error_code& ec,
                parse_options const& options = {}, wire::project_options projection = {}) {
    parser_for<T> p(options, &out, projection);
    auto const n = p.write_some(false, input, ec);
    if (ec) {
        return;
    }
    auto const rest = input.subspan(n);
    if (detail::leading_noops(rest) != rest.size()) {
        ec = make_error_code(errc::trailing_data);
        return;
    }
    auto const& reader = p.handler().visitor();
    if (!p.done() || !reader.done()) {
        ec = make_error_code(errc::incomplete);
    }
}

/** Decode one root held in characters, with the same contract.
    @tparam T Destination type.
    @param out Destination.
    @param input One complete UBJSON root, for example the result of serialize.
    @param ec Cleared on success, otherwise the first failure.
    @param options Budgets of the root.
    @param projection Policy for unknown record keys.
*/
template <adapters::destination T>
void parse_into(T& out, std::string_view input, boost::system::error_code& ec,
                parse_options const& options = {}, wire::project_options projection = {}) {
    ubjson::parse_into(out, as_bytes(input), ec, options, projection);
}

/** Decode one root held in a character array, keeping interior zero bytes
    and omitting only the final terminator.
    @tparam T Destination type.
    @tparam N Array extent including the terminator.
    @param out Destination.
    @param input One complete UBJSON root.
    @param ec Cleared on success, otherwise the first failure.
    @param options Budgets of the root.
    @param projection Policy for unknown record keys.
*/
template <adapters::destination T, std::size_t N>
// A string literal's array keeps its length in its type.
// NOLINTNEXTLINE(modernize-avoid-c-arrays)
void parse_into(T& out, char const (&input)[N], boost::system::error_code& ec,
                parse_options const& options = {}, wire::project_options projection = {}) {
    ubjson::parse_into(out, as_bytes(std::string_view(input, N - 1)), ec, options, projection);
}

#ifndef WEBCPP_UBJSON_NO_EXCEPTIONS
/** Decode one root, throwing boost::system::system_error on failure.
    @tparam T Destination type.
    @param out Destination.
    @param input One complete UBJSON root.
    @param options Budgets of the root.
    @param projection Policy for unknown record keys.
*/
template <adapters::destination T>
void parse_into(T& out, byte_view input, parse_options const& options = {},
                wire::project_options projection = {}) {
    boost::system::error_code ec;
    ubjson::parse_into(out, input, ec, options, projection);
    if (ec) {
        boost::system::throw_exception_from_error(ec, BOOST_CURRENT_LOCATION);
    }
}

/** Decode one root held in characters, throwing on failure.
    @tparam T Destination type.
    @param out Destination.
    @param input One complete UBJSON root.
    @param options Budgets of the root.
    @param projection Policy for unknown record keys.
*/
template <adapters::destination T>
void parse_into(T& out, std::string_view input, parse_options const& options = {},
                wire::project_options projection = {}) {
    ubjson::parse_into(out, as_bytes(input), options, projection);
}

/** Decode one root held in a character array, throwing on failure.
    @tparam T Destination type.
    @tparam N Array extent including the terminator.
    @param out Destination.
    @param input One complete UBJSON root; interior zero bytes are kept.
    @param options Budgets of the root.
    @param projection Policy for unknown record keys.
*/
template <adapters::destination T, std::size_t N>
// A string literal's array keeps its length in its type.
// NOLINTNEXTLINE(modernize-avoid-c-arrays)
void parse_into(T& out, char const (&input)[N], parse_options const& options = {},
                wire::project_options projection = {}) {
    ubjson::parse_into(out, as_bytes(std::string_view(input, N - 1)), options, projection);
}
#endif
// NOLINTEND(readability-trailing-comma)

}  // namespace webcpp::ubjson

#endif  // WEBCPP_UBJSON_ADAPTERS_PARSE_INTO_HPP
