// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_MESSAGE_PACK_SERIALIZER_HPP
#define WEBCPP_MESSAGE_PACK_SERIALIZER_HPP

#include <webcpp/message_pack/config.hpp>

#include <webcpp/message_pack/adapters/binding.hpp>
#include <webcpp/message_pack/encoder.hpp>
#include <webcpp/message_pack/error.hpp>
#include <webcpp/message_pack/options.hpp>

#include <webcpp/wire/serializer.hpp>
#include <webcpp/wire/sink.hpp>

#include <boost/assert/source_location.hpp>
#include <boost/system/error_code.hpp>
#include <boost/system/result.hpp>
#include <boost/system/system_error.hpp>

#include <array>
#include <cstddef>
#include <memory>
#include <span>
#include <vector>

namespace webcpp::message_pack {

namespace adapters::detail {

/** The MessagePack description of the shared Wire pull serializer.

    The encoder writes into the serializer's packet: heads are copied and
    str, bin and ext payloads are borrowed from the source, which must stay
    unchanged until the serializer is done or reset.
    @tparam Text How std::string treats the bytes of a str.
*/
template <text_policy Text>
struct serializer_format {
    /** The binding of the traversal. */
    using binding = basic_binding<Text>;
    /** Profile, policies and budgets of the encoder. */
    using options_type = encode_options;
    /** The encoder over the serializer's packet. */
    using pull_encoder = encoder<wire::packet_sink>;

    /** Build the encoder of one root.
        @param packet The serializer's packet.
        @param options Encoder options.
        @return The encoder.
    */
    static pull_encoder make_encoder(wire::packet& packet, options_type options) {
        return pull_encoder(wire::packet_sink{&packet}, options);
    }

    /** The structural writer of the shared traversal.
        @tparam E Encoder type.
    */
    template <class E>
    using writer = wire_writer<E, Text>;

    /** Check a source type before its first byte, entirely at compile time.

        A MessagePack head declares its count before the members, so every
        sequence and map reachable from T must be a sized range, and under
        the utf8 policy every record name must be well-formed UTF-8. Wire's
        serializer instantiates this for each bound type, so reset() with
        a source that breaks either rule does not compile; nothing is left
        to check when the first byte is read.
        @tparam T Source type.
    */
    template <class T>
    static void plan(T const& /*unused*/, pull_encoder& /*unused*/,
                     boost::system::error_code& /*unused*/) noexcept {
        static_assert(facts_of<T>().counted,
                      "MessagePack declares counts up front: every sequence and map must be sized");
        static_assert(names_fit<T, Text>,
                      "a record name is not UTF-8: use text_policy::opaque to write it as a str");
    }

    /** The code of a failed encoder operation.
        @param r A failed result.
        @return Its code.
    */
    static boost::system::error_code error_of(boost::system::result<void> const& r) {
        return r.error();
    }
};

}  // namespace adapters::detail

/** Incrementally write one application value as MessagePack into caller buffers.

    This is webcpp::wire::basic_serializer over the MessagePack encoder:
    reset(&source, options) binds a stable source without writing it,
    read(buffer, ec) fills a caller buffer and can split any token across
    reads, done() reports completion, and throwing read overloads exist when
    exceptions are enabled. It holds one encoder operation at a time and
    borrows payload from the source, never rendering the whole document. The
    output equals adapters::write into any sink with the same options, for
    every buffer size. A failure persists until reset and invalidates every
    byte produced so far. A zero capacity read reports insufficient_buffer
    and a read before any reset invalid_state. Binding a source with a
    sequence or map of unknown size, or under the utf8 policy a record name
    that is not UTF-8, does not compile.
    @tparam Text How std::string treats the bytes of a str.
*/
template <text_policy Text = text_policy::utf8>
using basic_serializer = wire::basic_serializer<adapters::detail::serializer_format<Text>>;

/** The pull serializer whose std::string values must be UTF-8. */
using serializer = basic_serializer<>;

/** Write one application value as a complete MessagePack root.

    The bytes come from the pull serializer, read in 4096-byte steps, so
    they equal those of any other buffer size. Records keep declaration
    order and maps follow iteration, unless the options select the
    deterministic profile. A std::string must hold well-formed UTF-8
    (invalid_utf8) unless Text is text_policy::opaque.
    @tparam Text How std::string treats the bytes of a str.
    @tparam T Source type.
    @param value Source kept alive and unchanged during the call.
    @param ec Cleared on success, else the first failure.
    @param options Profile, policies and budgets of the encoder.
    @return The encoded root, or empty on failure.
*/
template <text_policy Text = text_policy::utf8, adapters::wire_source T>
[[nodiscard]] std::vector<std::byte> serialize(T const& value, boost::system::error_code& ec,
                                               encode_options const& options = {}) {
    basic_serializer<Text> writer;
    writer.reset(std::addressof(value), options);
    // Each read writes the chunk it returns before it is copied; zeroing 4 KiB first would cost
    // every call.
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init)
    std::array<std::byte, 4096> buffer;
    std::vector<std::byte> out;
    ec.clear();
    while (!writer.done()) {
        auto const chunk = writer.read(std::span<std::byte>(buffer), ec);
        if (ec) {
            return {};
        }
        out.insert(out.end(), chunk.begin(), chunk.end());
    }
    return out;
}

#ifndef WEBCPP_MESSAGE_PACK_NO_EXCEPTIONS
/** Write one application value and throw boost::system::system_error on failure.
    @tparam Text How std::string treats the bytes of a str.
    @tparam T Source type.
    @param value Source kept alive and unchanged during the call.
    @param options Profile, policies and budgets of the encoder.
    @return The encoded root.
*/
template <text_policy Text = text_policy::utf8, adapters::wire_source T>
[[nodiscard]] std::vector<std::byte> serialize(T const& value, encode_options const& options = {}) {
    boost::system::error_code ec;
    auto out = message_pack::serialize<Text>(value, ec, options);
    if (ec) {
        boost::system::throw_exception_from_error(ec, BOOST_CURRENT_LOCATION);
    }
    return out;
}
#endif

}  // namespace webcpp::message_pack

#endif  // WEBCPP_MESSAGE_PACK_SERIALIZER_HPP
