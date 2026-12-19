// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_UBJSON_SERIALIZER_HPP
#define WEBCPP_UBJSON_SERIALIZER_HPP

#include <webcpp/ubjson/config.hpp>

#include <webcpp/ubjson/adapters/binding.hpp>
#include <webcpp/ubjson/encoder.hpp>
#include <webcpp/ubjson/options.hpp>
#include <webcpp/ubjson/sink.hpp>

#include <webcpp/wire/serializer.hpp>
#include <webcpp/wire/sink.hpp>

#include <boost/assert/source_location.hpp>
#include <boost/system/error_code.hpp>
#include <boost/system/system_error.hpp>

#include <array>
#include <memory>
#include <string>

namespace webcpp::ubjson {

namespace adapters::detail {

/** The UBJSON description of the shared Wire pull serializer. */
struct serializer_format {
    /** The UBJSON output binding. */
    using binding = wire_binding;
    /** Output budgets and the non-finite policy. */
    using options_type = encode_options;
    /** The UBJSON encoder over the serializer's packet, lending payload. */
    using pull_encoder = encoder<wire::packet_sink>;

    /** Build the encoder of one root.
        @param packet The serializer's packet.
        @param options Output options.
        @return An encoder writing into the packet.
    */
    static pull_encoder make_encoder(wire::packet& packet, options_type options) {
        return pull_encoder(wire::packet_sink{&packet}, options);
    }

    /** The structural writer of the shared traversal. */
    template <class Encoder>
    using writer = wire_writer<Encoder>;

    /** The UBJSON code of a failed encoder operation.
        @param result A failed result.
        @return Its code.
    */
    static boost::system::error_code error_of(pull_encoder::result_type const& result) {
        return result.error();
    }
};

}  // namespace adapters::detail

/** Incrementally write one application value as UBJSON into caller buffers.

    This is webcpp::wire::basic_serializer over the UBJSON encoder:
    reset(&source, options) binds a stable source without writing,
    read(buffer, ec) fills a caller buffer and can split any token across
    reads, done() reports completion, and the throwing read overloads exist
    when exceptions are enabled. It holds one encoder operation at a time and
    borrows string, key and binary payload from the source, which must stay
    alive and unchanged until done() or reset. The output equals serialize()
    for every buffer size. A failure persists until reset and invalidates
    every byte already produced. Encoder failures keep their UBJSON codes; a
    read before any reset is errc::invalid_state and a zero-capacity read
    while output is pending is wire::errc::insufficient_buffer.
*/
using serializer = wire::basic_serializer<adapters::detail::serializer_format>;

/** Write a complete root through the serializer into a new string.

    Records are counted objects in declaration order with their resolved
    keys; sized sequences and maps are counted, unsized ranges are closed by
    `]` or `}`; integers take the smallest marker (H beyond the int64 range);
    float and double keep d and D; std::vector<std::byte> is `[$U#n`.
    @tparam T Source type.
    @param value Source kept alive and unchanged during the call.
    @param ec Cleared on success, otherwise the first failure.
    @param options Output budgets and the non-finite policy.
    @return The encoding, or an empty string on failure.
*/
template <adapters::source T>
[[nodiscard]] std::string serialize(T const& value, boost::system::error_code& ec,
                                    encode_options const& options = {}) {
    serializer sr;
    sr.reset(std::addressof(value), options);
    std::array<char, 4096> buffer{};
    std::string out;
    ec.clear();
    while (!sr.done()) {
        auto const chunk = sr.read(buffer.data(), buffer.size(), ec);
        if (ec) {
            return {};
        }
        out.append(chunk);
    }
    return out;
}

#ifndef WEBCPP_UBJSON_NO_EXCEPTIONS
/** Write a complete root, throwing boost::system::system_error on failure.
    @tparam T Source type.
    @param value Source kept alive and unchanged during the call.
    @param options Output budgets and the non-finite policy.
    @return The encoding.
*/
template <adapters::source T>
[[nodiscard]] std::string serialize(T const& value, encode_options const& options = {}) {
    boost::system::error_code ec;
    auto out = ubjson::serialize(value, ec, options);
    if (ec) {
        boost::system::throw_exception_from_error(ec, BOOST_CURRENT_LOCATION);
    }
    return out;
}
#endif

}  // namespace webcpp::ubjson

#endif  // WEBCPP_UBJSON_SERIALIZER_HPP
