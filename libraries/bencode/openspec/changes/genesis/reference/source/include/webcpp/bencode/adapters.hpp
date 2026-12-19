// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_ADAPTERS_HPP
#define WEBCPP_BENCODE_ADAPTERS_HPP
#include <webcpp/bencode/config.hpp>

#include <webcpp/bencode/adapters/parse_into.hpp>
#include <webcpp/bencode/adapters/project.hpp>
#include <webcpp/bencode/adapters/wire.hpp>
#include <webcpp/bencode/serializer.hpp>

#include <array>
#include <memory>
#include <string>
#include <system_error>

namespace webcpp::bencode {
/** Return canonical bytes, discarding a partial message on a wire error.

    The serializer borrows a stable described source or an application ADL
    cursor for this synchronous call. Array order follows source iteration.
    The result owns its bytes, including embedded zeroes. It uses memory
    proportional to their count. Allocator and application exceptions
    propagate to the caller.
    @tparam T Type with a repeatable described or application cursor.
    @param input Stable source of one root.
    @param ec Cleared on success or set to the first serialization failure.
    @param options Output budgets.
    @return The complete message on success, an empty string on failure.
*/
template <serializable T>
[[nodiscard]] std::string serialize(T const& input, boost::system::error_code& ec,
                                    serialize_options options = {}) {
    serializer sr;
    sr.reset(std::addressof(input), options);
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init): read() writes what it returns
    std::array<char, 4096> buffer;
    std::string output;
    while (!sr.done()) {
        auto const chunk = sr.read(buffer.data(), buffer.size(), ec);
        if (ec) {
            return {};
        }
        output.append(chunk);
    }
    return output;
}

/** Report serialization errors through a standard error code.
    @tparam T Source with a Bencode cursor.
    @param input Source kept stable throughout the call.
    @param ec Cleared on success, otherwise set to the serialization error.
    @param options Output budgets.
    @return The complete encoded message or an empty string on error.
*/
template <serializable T>
[[nodiscard]] std::string serialize(T const& input, std::error_code& ec,
                                    serialize_options options = {}) {
    boost::system::error_code tmp;
    auto bytes = bencode::serialize(input, tmp, options);
    ec = tmp;
    return bytes;
}

#ifndef WEBCPP_BENCODE_NO_EXCEPTIONS
/** Serialize an entire message and raise any reported error.
    @tparam T Source with a Bencode cursor.
    @param input Source kept stable throughout the call.
    @param options Output budgets.
    @return The complete encoded bytes.
    @par Exceptions
    Throws `boost::system::system_error` on a reported serialization failure.
*/
template <serializable T>
[[nodiscard]] std::string serialize(T const& input, serialize_options options = {}) {
    boost::system::error_code ec;
    auto output = bencode::serialize(input, ec, options);
    if (ec) {
        boost::system::throw_exception_from_error(ec, BOOST_CURRENT_LOCATION);
    }
    return output;
}
#endif
}  // namespace webcpp::bencode
#endif
