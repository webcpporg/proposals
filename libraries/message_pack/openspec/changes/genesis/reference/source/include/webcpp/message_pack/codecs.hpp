// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_MESSAGE_PACK_CODECS_HPP
#define WEBCPP_MESSAGE_PACK_CODECS_HPP

// The optional WebCPP Codecs integration (target /webcpp/message_pack//codecs).

#include <webcpp/message_pack/config.hpp>

#include <webcpp/message_pack/adapters/binding.hpp>
#include <webcpp/message_pack/adapters/parse_into.hpp>
#include <webcpp/message_pack/encoder.hpp>
#include <webcpp/message_pack/error.hpp>
#include <webcpp/message_pack/options.hpp>
#include <webcpp/message_pack/serializer.hpp>
#include <webcpp/message_pack/sink.hpp>

#include <webcpp/codecs.hpp>

#include <webcpp/wire/project.hpp>

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <span>
#include <string_view>

namespace webcpp::message_pack::formats {

/** MessagePack as a Codecs format: one complete root per conversion.

    The same reader budgets, encoder options and mapping policy apply to
    every value converted with it.
    @tparam Text How std::string treats the bytes of a str.
*/
template <text_policy Text = text_policy::utf8>
struct basic_message_pack_t {
    /** The format's name. */
    static constexpr std::string_view name = "message_pack";
    /** Budgets and policies of decoding. */
    parse_options reading{};
    /** Profile, policies and budgets of encoding. */
    encode_options writing{};
    /** Policy for record keys a destination does not describe. */
    wire::project_options mapping{};
};

/** MessagePack whose std::string values must be UTF-8. */
using message_pack_t = basic_message_pack_t<>;

/** The format with default options: `codecs::encode(formats::message_pack, value)`. */
inline constexpr message_pack_t message_pack{};

}  // namespace webcpp::message_pack::formats

namespace webcpp::message_pack::adapters::detail {

/** Count the bytes of one root and check it, without storing anything.
    @tparam Text How std::string treats the bytes of a str.
    @tparam T Source type.
    @param options Encoder options.
    @param value Stable source.
    @return The exact size, or the first failure.
*/
template <text_policy Text, wire_source T>
boost::system::result<std::size_t> count_value(encode_options const& options, T const& value) {
    count_sink counter;
    encoder writer(counter, options);
    if (auto const written = adapters::write<Text>(writer, value); !written) {
        return written.error();
    }
    if (auto const complete = writer.finish(); !complete) {
        return complete.error();
    }
    return writer.bytes_written();
}

}  // namespace webcpp::message_pack::adapters::detail

namespace webcpp::codecs {

/** Convert a Wire source or destination through its MessagePack mapping.

    encoded_size counts with an encoder over a counting sink; encode writes
    through the pull serializer into the span Codecs preflighted; decode
    parses the single root directly into a fresh value without an index,
    with the format's budgets and mapping policy, so trailing bytes fail.
    Every failure keeps its MessagePack code.
    @tparam Text How std::string treats the bytes of a str.
    @tparam T The application type.
*/
template <message_pack::text_policy Text, class T>
    requires message_pack::adapters::wire_source<T>
struct value_codec<message_pack::formats::basic_message_pack_t<Text>, T> {
    /** The format type. */
    using format_type = message_pack::formats::basic_message_pack_t<Text>;

    /** MessagePack is a binary representation. */
    static constexpr output_kind output = output_kind::bytes;

    /** The exact size of the encoding.
        @param fmt Encoder options.
        @param value Stable source.
        @return The size, SIZE_MAX for a refusal of the size, or zero for another failure.
    */
    static std::size_t encoded_size(format_type const& fmt, T const& value) {
        auto const n = message_pack::adapters::detail::count_value<Text>(fmt.writing, value);
        if (n) {
            return *n;
        }
        if (n.error() == message_pack::errc::output_limit_exceeded ||
            n.error() == message_pack::errc::length_overflow) {
            // The parentheses keep <windows.h>'s max macro from expanding.
            // NOLINTNEXTLINE(readability-redundant-parentheses)
            return (std::numeric_limits<std::size_t>::max)();
        }
        return 0;
    }

    /** Write one complete root into the preflighted span.
        @param fmt Encoder options.
        @param value Stable source.
        @param out Output disjoint from the source.
        @return Bytes written, or the MessagePack or Codecs error.
    */
    [[nodiscard]] static result<std::size_t> encode(format_type const& fmt, T const& value,
                                                    std::span<std::uint8_t> out) {
        if (out.empty()) {
            // Every MessagePack root takes at least one byte: report a sizing failure first.
            auto const n = message_pack::adapters::detail::count_value<Text>(fmt.writing, value);
            if (!n) {
                return n.error();
            }
            return error::output_too_small;
        }
        message_pack::basic_serializer<Text> writer;
        writer.reset(std::addressof(value), fmt.writing);
        boost::system::error_code ec;
        auto const bytes = writer.read(std::as_writable_bytes(out), ec);
        if (ec) {
            return ec;
        }
        if (!writer.done()) {
            // A full buffer can leave steps that write nothing, such as the
            // end of a map: one more read finishes them or proves the output short.
            std::array<std::byte, 1> probe{};
            auto const more = writer.read(std::span<std::byte>(probe), ec);
            if (ec) {
                return ec;
            }
            if (!more.empty() || !writer.done()) {
                return error::output_too_small;
            }
        }
        return bytes.size();
    }

    /** Parse one complete root into a fresh value.
        @param fmt Reader budgets and mapping policy.
        @param input One complete root.
        @return The value, or the MessagePack error.
    */
    [[nodiscard]] static result<T> decode(format_type const& fmt,
                                          std::span<std::uint8_t const> input)
        requires message_pack::adapters::wire_destination<T>
    {
        T value{};
        boost::system::error_code ec;
        message_pack::parse_into<Text>(value, std::as_bytes(input), ec, fmt.reading, fmt.mapping);
        if (ec) {
            return ec;
        }
        return value;
    }
};

}  // namespace webcpp::codecs

#endif  // WEBCPP_MESSAGE_PACK_CODECS_HPP
