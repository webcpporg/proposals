// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_CSV_CODECS_HPP
#define WEBCPP_CSV_CODECS_HPP

#include <webcpp/csv/config.hpp>

#include <webcpp/csv/adapters/options.hpp>
#include <webcpp/csv/adapters/parse_into.hpp>
#include <webcpp/csv/adapters/writer.hpp>
#include <webcpp/csv/encoder.hpp>
#include <webcpp/csv/error.hpp>

#include <webcpp/wire/sink.hpp>

#include <webcpp/codecs.hpp>

#include <cstddef>
#include <limits>
#include <span>
#include <string_view>

namespace webcpp::csv {

/** CSV as a WebCPP Codecs format: a typed table to text and back.

    A value converts when it has a table shape (csv::table_source); it
    decodes when it is also a table_destination. The options are those of
    serialize and parse_into: by default a header row, CRLF and minimal
    quoting.
*/
struct format {
    /** Public identifier of the format. */
    static constexpr std::string_view name = "csv";
    /** Options of decoding. */
    read_options read{};
    /** Options of encoding. */
    write_options write{};
};

namespace adapters::detail {

/** Whether a failure is a size refusal that Codecs reports as a saturated size.
    @param code Failure.
    @return True for the output, record and field budgets.
*/
inline bool size_refusal(boost::system::error_code const& code) noexcept {
    return code == errc::output_limit_exceeded || code == errc::record_limit_exceeded ||
           code == errc::field_limit_exceeded;
}

/** Count the exact text of a table without storing it.
    @tparam T Table source.
    @param f Format options.
    @param value Stable source.
    @return The size or the first failure.
*/
template <table_source T>
boost::system::result<std::size_t> count_table(csv::format const& f, T const& value) {
    wire::count_sink counter;
    encoder out(counter, f.write.encoding);
    if (auto const r = adapters::write(out, value, f.write.booleans); !r) {
        return r.error();
    }
    return static_cast<std::size_t>(out.bytes_written());
}

}  // namespace adapters::detail

}  // namespace webcpp::csv

namespace webcpp::codecs {

/** Convert a value with a table shape to CSV text and back.

    encode counts the exact size with a counting sink, then writes into the
    span Codecs preflighted, through the same structural writer as
    serialize. decode parses the complete text directly into a fresh value
    with parse_into, without an index. The source must stay unchanged
    through sizing and writing. Errors keep their webcpp.csv codes, except
    an output span that is too short, which is codecs' output_too_small.
    @tparam T A csv::table_source.
*/
template <csv::table_source T>
struct value_codec<csv::format, T> {
    /** CSV is text. */
    static constexpr output_kind output = output_kind::text;

    /** Measure the exact size of the text.
        @param f Format options.
        @param value Stable source.
        @return The size, SIZE_MAX for a budget refusal, or zero for another failure.
    */
    static std::size_t encoded_size(csv::format const& f, T const& value) {
        auto const n = csv::adapters::detail::count_table(f, value);
        if (n) {
            return *n;
        }
        if (csv::adapters::detail::size_refusal(n.error())) {
            return std::numeric_limits<std::size_t>::max();
        }
        return 0;
    }

    /** Write the text into caller storage.
        @param f Format options.
        @param value Stable source.
        @param out Output storage disjoint from the source.
        @return The written count or the first failure.
    */
    [[nodiscard]] static result<std::size_t> encode(csv::format const& f, T const& value,
                                                    std::span<char> out) {
        wire::span_sink sink(std::as_writable_bytes(out));
        csv::encoder writer(sink, f.write.encoding);
        if (auto const r = csv::adapters::write(writer, value, f.write.booleans); !r) {
            if (r.error() != wire::errc::insufficient_buffer) {
                return r.error();
            }
            // A short span hides any later failure: Codecs sizes a failed value as
            // zero, so report the failure the complete value has, if any.
            auto const n = csv::adapters::detail::count_table(f, value);
            if (!n) {
                return n.error();
            }
            return error::output_too_small;
        }
        return sink.position();
    }

    /** Parse the complete text into a fresh value.
        @param f Format options.
        @param text One complete table.
        @return The value or the first failure; no partial value escapes.
    */
    [[nodiscard]] static result<T> decode(csv::format const& f, std::string_view text)
        requires csv::table_destination<T>
    {
        T value{};
        boost::system::error_code ec;
        csv::parse_into(value, text, ec, f.read);
        if (ec) {
            return ec;
        }
        return value;
    }
};

}  // namespace webcpp::codecs

#endif  // WEBCPP_CSV_CODECS_HPP
