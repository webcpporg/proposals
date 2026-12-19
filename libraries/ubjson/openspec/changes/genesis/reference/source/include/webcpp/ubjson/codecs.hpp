// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_UBJSON_CODECS_HPP
#define WEBCPP_UBJSON_CODECS_HPP

#include <webcpp/ubjson/config.hpp>

#include <webcpp/ubjson/adapters/binding.hpp>
#include <webcpp/ubjson/adapters/parse_into.hpp>
#include <webcpp/ubjson/encoder.hpp>
#include <webcpp/ubjson/options.hpp>
#include <webcpp/ubjson/serializer.hpp>
#include <webcpp/ubjson/sink.hpp>

#include <webcpp/codecs.hpp>

#include <webcpp/wire/output.hpp>

#include <boost/system/error_code.hpp>
#include <boost/system/result.hpp>

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <span>
#include <string_view>

namespace webcpp::ubjson {

/** Strict, whole-root UBJSON for the optional WebCPP Codecs integration. */
struct format {
    /** Public identifier of the format. */
    static constexpr std::string_view name = "ubjson";
    /** Input budgets of decode. */
    ubjson::limits limits{};
    /** Output budgets and the non-finite policy of encode. */
    encode_options output{};
};

namespace adapters::detail {

/** Count the exact encoding of a value with a counting encoder.

    The same traversal and writer as the serializer run over a count_sink,
    so every check (UTF-8, budgets, non-finite values) happens without
    copying payload.
    @tparam T Source type.
    @param fmt Output options.
    @param value Stable source.
    @return The size, or the encoder's first failure.
*/
template <source T>
boost::system::result<std::size_t> count_encoding(format const& fmt, T const& value) {
    encoder<count_sink> out(count_sink{}, fmt.output);
    wire::output_traversal<T, wire_binding> traversal(value);
    wire_writer<encoder<count_sink>> writer{out};
    do {
        auto const step = traversal(writer);
        if (!step) {
            return step.error();
        }
    } while (!traversal.done());
    return out.bytes_written();
}

}  // namespace adapters::detail

}  // namespace webcpp::ubjson

namespace webcpp::codecs {

/** Convert a scalar, described record, sequence or map through UBJSON.

    encoded_size counts with the serializer's traversal over a counting
    sink; encode writes with the serializer into the preflighted span;
    decode parses exactly one root directly into a fresh value with
    parse_into (no index) and rejects trailing bytes. The source must stay
    unchanged between sizing and writing and be disjoint from the output.
    Allocator and application exceptions propagate.
    @tparam T A UBJSON source; decoding also needs a destination.
*/
template <class T>
    requires ubjson::adapters::source<T>
struct value_codec<ubjson::format, T> {
    /** UBJSON produces octets. */
    static constexpr output_kind output = output_kind::bytes;

    /** Measure the exact output size.
        @param fmt Output options.
        @param x Stable source.
        @return The size, SIZE_MAX when the output budget refuses it, or zero
        on any other failure.
    */
    static std::size_t encoded_size(ubjson::format const& fmt, T const& x) {
        auto const n = ubjson::adapters::detail::count_encoding(fmt, x);
        if (n) {
            return *n;
        }
        if (n.error() == ubjson::errc::output_limit_exceeded) {
            // The parentheses keep windows.h's max macro out.
            // NOLINTNEXTLINE(readability-redundant-parentheses)
            return (std::numeric_limits<std::size_t>::max)();
        }
        return 0;
    }

    /** Write directly into the span preflighted by Codecs.
        @param fmt Output options.
        @param x Stable source.
        @param out Output storage disjoint from the source.
        @return The written count, or a UBJSON or Codecs error.
    */
    [[nodiscard]] static result<std::size_t> encode(ubjson::format const& fmt, T const& x,
                                                    std::span<std::uint8_t> out) {
        if (out.empty()) {
            // No UBJSON root is empty: report a sizing failure, else the short output.
            auto const n = ubjson::adapters::detail::count_encoding(fmt, x);
            if (!n) {
                return n.error();
            }
            return error::output_too_small;
        }
        ubjson::serializer writer;
        writer.reset(std::addressof(x), fmt.output);
        boost::system::error_code ec;
        auto const bytes = writer.read(std::as_writable_bytes(out), ec);
        if (ec) {
            return ec;
        }
        if (!writer.done()) {
            // Closing a counted container writes nothing, so the root can
            // still have steps after its last byte: run them with a scratch
            // byte, which must stay unused.
            std::array<std::byte, 1> scratch{};
            auto const extra = writer.read(std::span<std::byte>(scratch), ec);
            if (ec) {
                return ec;
            }
            if (!extra.empty() || !writer.done()) {
                return error::output_too_small;
            }
        }
        return bytes.size();
    }

    /** Parse into a fresh value, exposing nothing on failure.
        @param fmt Input budgets.
        @param input One complete UBJSON root.
        @return The value or a UBJSON error.
    */
    [[nodiscard]] static result<T> decode(ubjson::format const& fmt,
                                          std::span<std::uint8_t const> input)
        requires ubjson::adapters::destination<T> && std::move_constructible<T>
    {
        T value{};
        boost::system::error_code ec;
        ubjson::parse_into(value, std::as_bytes(input), ec,
                           ubjson::parse_options{.limits = fmt.limits});
        if (ec) {
            return ec;
        }
        return value;
    }
};

}  // namespace webcpp::codecs

#endif  // WEBCPP_UBJSON_CODECS_HPP
