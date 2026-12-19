// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_CODECS_HPP
#define WEBCPP_BENCODE_CODECS_HPP

#include <webcpp/bencode/config.hpp>

#include <webcpp/bencode/adapters/parse_into.hpp>
#include <webcpp/bencode/serializer.hpp>
#include <webcpp/codecs.hpp>

#include <concepts>
#include <cstdint>
#include <limits>
#include <memory>
#include <span>
#include <string_view>

namespace webcpp::bencode {

/** Strict, whole-document binary format for the optional WebCPP Codecs integration. */
struct format {
    /** Public identifier for this format. */
    static constexpr std::string_view name = "bencode";
    /** Apply the same logical budgets to both directions. */
    bencode::limits limits{};
};

namespace adapters::detail {
// Use the same unqualified call as serializer::reset. An ADL overload for
// an otherwise described record must also control the exact size calculation.
/** Serializable type whose cursor also accepts a counting writer. */
template <class T>
concept countable = serializable<T> && requires(T const& x, decltype(bencode_cursor(x))& cursor,
                                                encoder<count_sink>& writer) {
    { cursor(writer) } -> std::same_as<result<void>>;
};

/** Select the same application cursor used by the serializer. */
template <countable T>
auto counting_cursor(T const& x) {
    return bencode_cursor(x);
}
}  // namespace adapters::detail

}  // namespace webcpp::bencode

namespace webcpp::codecs {

/** Convert a scalar, described record, sequence or map.

    The source must remain unchanged through sizing and writing. Its storage
    must be disjoint from the output. Allocator and application exceptions
    propagate. A custom encoder cursor must be repeatable for both the counting
    and pull writers. Decoding additionally requires an owning, constructible
    target supported by parse_into. A failed decode exposes no partial target.
    @tparam T A supported application type or a source with a repeatable cursor.
*/
template <class T>
    requires bencode::adapters::detail::countable<T>
struct value_codec<bencode::format, T> {
    /** Bencode always produces octets. */
    static constexpr output_kind output = output_kind::bytes;

private:
    // Drive the same descriptor cursor into a counting sink. The encoder
    // checks limits and key order without copying or reading payload bytes.
    [[nodiscard]] static result<std::size_t> measure(bencode::format const& fmt, T const& x) {
        bencode::count_sink count;
        bencode::encoder writer(count, bencode::serialize_options{fmt.limits});
        // countable admits a cursor whose call operator is not const: a custom cursor may
        // keep its position in its own members.
        // NOLINTNEXTLINE(misc-const-correctness)
        auto cursor = bencode::adapters::detail::counting_cursor(x);
        while (!writer.done()) {
            auto const before = count.bytes_written();
            auto const r = cursor(writer);
            if (!r && r.error().code != bencode::errc::success) {
                return bencode::make_error_code(r.error().code);
            }
            // All operations, including an empty byte string, emit a marker.
            if (!r || count.bytes_written() == before) {
                return bencode::make_error_code(bencode::errc::invalid_state);
            }
        }
        return count.bytes_written();
    }

public:
    /** Measure the exact output size with a counting sink.
        @param fmt Bencode wire budgets.
        @param x Stable application source.
        @return The exact size, SIZE_MAX on a size refusal or zero on any other failure.
    */
    static std::size_t encoded_size(bencode::format const& fmt, T const& x) {
        auto n = measure(fmt, x);
        if (n) {
            return *n;
        }
        if (n.error() == bencode::errc::size_limit_exceeded ||
            n.error() == bencode::errc::output_limit_exceeded) {
            // The parentheses keep windows.h's max macro out.
            // NOLINTNEXTLINE(readability-redundant-parentheses)
            return (std::numeric_limits<std::size_t>::max)();
        }
        return 0;
    }

    /** Write directly into the span preflighted by Codecs.
        @param fmt Bencode wire budgets.
        @param x Stable application source.
        @param out Output storage disjoint from the source.
        @return The written count or a Bencode or Codecs error.
    */
    [[nodiscard]] static result<std::size_t> encode(bencode::format const& fmt, T const& x,
                                                    std::span<std::uint8_t> out) {
        if (out.empty()) {
            // No valid Bencode document is empty. Recover a sizing failure.
            auto const n = measure(fmt, x);
            if (!n) {
                return n.error();
            }
            return error::output_too_small;
        }
        bencode::serializer writer;
        writer.reset(std::addressof(x), bencode::serialize_options{fmt.limits});
        boost::system::error_code ec;
        auto const bytes = writer.read(reinterpret_cast<char*>(out.data()), out.size(), ec);
        if (ec) {
            return ec;
        }
        if (!writer.done()) {
            return error::output_too_small;
        }
        return bytes.size();
    }

    /** Parse into a fresh target and discard all partial rows on failure.
        @param fmt Bencode wire budgets.
        @param input One complete binary document.
        @return An independent application value or a Bencode error.
    */
    [[nodiscard]] static result<T> decode(bencode::format const& fmt,
                                          std::span<std::uint8_t const> input)
        requires std::default_initializable<T> && std::move_constructible<T> &&
                 requires(T& dest, bencode::byte_view bytes, boost::system::error_code& ec) {
                     bencode::parse_into(dest, bytes, ec);
                 }
    {
        T dest{};
        boost::system::error_code ec;
        bencode::parse_into(dest, std::as_bytes(input), ec,
                            bencode::parse_options{.limits = fmt.limits});
        if (ec) {
            return ec;
        }
        return dest;
    }
};

}  // namespace webcpp::codecs
#endif
