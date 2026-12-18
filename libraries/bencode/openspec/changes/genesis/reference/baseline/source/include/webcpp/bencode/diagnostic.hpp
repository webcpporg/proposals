// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_DIAGNOSTIC_HPP
#define WEBCPP_BENCODE_DIAGNOSTIC_HPP

#include <webcpp/bencode/config.hpp>

#include <array>
#include <boost/system/result.hpp>
#include <exception>
#include <webcpp/bencode/error.hpp>

namespace webcpp::bencode {

/** Operation that detected the problem. */
enum class stage {
    /** Read or validate an encoded value. */
    parse,
    /** Build or query a borrowed index. */
    index,
    /** Measure or emit a canonical encoding. */
    serialize,
    /** Map a value to or from an application type. */
    convert,
    /** Construct, inspect or edit an owning value. */
    dom,
    /** Deliver an event to a receiver. */
    handler
};

/** A self-contained failure that retains neither the source nor its keys. */
struct diagnostic {
    /** Stable Bencode error identifier. */
    errc code{};
    /** Absolute position of the error or expected next byte. */
    byte_offset offset{};
    /** Operation that detected the error. */
    stage where{};
    /** The byte count is `consumed` for this call and `total` across calls. */
    std::size_t consumed{}, total{};
    /** Byte position at which the current item began, if known. */
    byte_offset item{};
    /** Numeric parser state for a reader failure. */
    std::uint8_t state{};
    /** Original downstream error, when available. */
    boost::system::error_code cause{};
    /** Outermost item or member positions at the time of failure. */
    std::array<std::size_t, 8> path{};
    /** Number of valid entries in the stored path. */
    std::size_t path_size{};
    /** Whether the full path exceeded the stored positions. */
    bool path_truncated{};
};

/** Make a diagnostic at an absolute position.
 @param code Reason for the failure.
 @param offset Byte position from the start of the operation.
 @param where Stage reporting the error.
 @return A diagnostic with the supplied reason, position and stage.
*/
inline diagnostic fail(errc code, std::size_t offset = 0, stage where = stage::parse) noexcept {
    return {code, byte_offset{offset}, where};
}

/** Handle misuse of a checked accessor on an unsuccessful result.
 @param d Stored diagnostic.
 @param loc Location of the invalid access.
 @note Access terminates the program in an exception-disabled build.
*/
[[noreturn]] inline void throw_exception_from_error(diagnostic const& d,
                                                    boost::source_location const& loc) {
#ifdef WEBCPP_BENCODE_NO_EXCEPTIONS
    static_cast<void>(d);
    static_cast<void>(loc);
    std::terminate();
#else
    boost::system::throw_exception_from_error(make_error_code(d.code), loc);
#endif
}

/** A value or a self-contained diagnostic.
 @tparam T Success type, including void for a status-only operation.
 @note Inspect the result before dereferencing it.
*/
template <class T>
using result = boost::system::result<T, diagnostic>;

}  // namespace webcpp::bencode

#endif  // WEBCPP_BENCODE_DIAGNOSTIC_HPP
