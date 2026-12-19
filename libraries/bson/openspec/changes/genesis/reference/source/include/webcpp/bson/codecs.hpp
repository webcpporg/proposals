// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BSON_CODECS_HPP
#define WEBCPP_BSON_CODECS_HPP

#include <webcpp/bson/config.hpp>

#include <webcpp/bson/adapters.hpp>
#include <webcpp/bson/encoder.hpp>
#include <webcpp/bson/sink.hpp>
#include <webcpp/codecs.hpp>

#include <webcpp/wire/project.hpp>

#include <boost/system/error_code.hpp>

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <span>
#include <string_view>

namespace webcpp::bson {

/** BSON as a WebCPP Codecs format: whole documents, strict reading.

    The same budgets apply in both directions; the reading policies and the
    unknown-key policy select how decode reads.
*/
struct format {
    /** Public identifier of the format. */
    static constexpr std::string_view name = "bson";
    /** Budgets of one document. */
    bson::limits limits{};
    /** Order of dynamic map entries on output. */
    bson::map_order maps = map_order::iteration;
    /** Array key policy on input. */
    array_key_policy array_keys = array_key_policy::strict;
    /** Regex option order policy on input. */
    regex_option_policy regex_options = regex_option_policy::preserve;
    /** Policy for unknown record keys on input. */
    wire::project_options mapping{};
};

namespace adapters::detail {

/** Count and check one document with the push encoder over a counting sink.
    @param fmt Budgets and map order.
    @param value Stable source.
    @return The exact size, or the first failure.
*/
template <document_source T>
boost::system::result<std::size_t> measure(bson::format const& fmt, T const& value) {
    count_sink count;
    encoder<count_sink> e(count, encode_options{fmt.limits});
    if (auto const r = adapters::write(e, value, fmt.maps); !r) {
        return r.error();
    }
    return count.position();
}

}  // namespace adapters::detail

}  // namespace webcpp::bson

namespace webcpp::codecs {

/** Convert a described record or a dynamic map to and from one BSON document.

    encoded_size counts with the push encoder over a counting sink, which
    checks everything the writer checks; encode writes into the preflighted
    span with the pull serializer; decode parses the single document
    directly into a fresh value, without an index, and fails on trailing
    bytes. The source must stay unchanged between sizing and writing and
    disjoint from the output. Allocation and application exceptions
    propagate. A failed decode exposes no partial value.
    @tparam T A described record or a dynamic map with a BSON mapping.
*/
template <class T>
    requires bson::adapters::document_source<T>
struct value_codec<bson::format, T> {
    /** BSON is a binary representation. */
    static constexpr output_kind output = output_kind::bytes;

    /** Measure the exact output size.
        @param fmt Budgets and map order.
        @param value Stable source.
        @return The size, SIZE_MAX for a size refusal, or zero for another failure.
    */
    static std::size_t encoded_size(bson::format const& fmt, T const& value) {
        auto const n = bson::adapters::detail::measure(fmt, value);
        if (n) {
            return *n;
        }
        if (n.error() == bson::errc::document_too_large) {
            // The parentheses keep a windows.h max macro from expanding.
            // NOLINTNEXTLINE(readability-redundant-parentheses)
            return (std::numeric_limits<std::size_t>::max)();
        }
        return 0;
    }

    /** Write the document into the preflighted span.
        @param fmt Budgets and map order.
        @param value Stable source.
        @param out Output storage disjoint from the source.
        @return Bytes written, a BSON error, or output_too_small.
    */
    [[nodiscard]] static result<std::size_t> encode(bson::format const& fmt, T const& value,
                                                    std::span<std::uint8_t> out) {
        if (out.empty()) {
            // No BSON document is empty: report a sizing failure first.
            auto const n = bson::adapters::detail::measure(fmt, value);
            if (!n) {
                return n.error();
            }
            return error::output_too_small;
        }
        bson::serializer writer;
        writer.reset(std::addressof(value),
                     bson::serialize_options{.limits = fmt.limits, .maps = fmt.maps});
        boost::system::error_code ec;
        auto const bytes = writer.read(std::as_writable_bytes(out), ec);
        if (ec) {
            return ec;
        }
        if (!writer.done()) {
            return error::output_too_small;
        }
        return bytes.size();
    }

    /** Parse one document into a fresh value.
        @param fmt Budgets, reading policies and the unknown-key policy.
        @param input One complete document.
        @return The value or the first failure.
    */
    [[nodiscard]] static result<T> decode(bson::format const& fmt,
                                          std::span<std::uint8_t const> input)
        requires bson::adapters::document_destination<T> && std::default_initializable<T> &&
                 std::move_constructible<T>
    {
        T value{};
        boost::system::error_code ec;
        bson::parse_options const options{
            .limits = fmt.limits,
            .array_keys = fmt.array_keys,
            .regex_options = fmt.regex_options,
        };
        bson::parse_into(value, std::as_bytes(input), ec, options, fmt.mapping);
        if (ec) {
            return ec;
        }
        return value;
    }
};

}  // namespace webcpp::codecs

#endif  // WEBCPP_BSON_CODECS_HPP
