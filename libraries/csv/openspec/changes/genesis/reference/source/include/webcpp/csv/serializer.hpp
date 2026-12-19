// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_CSV_SERIALIZER_HPP
#define WEBCPP_CSV_SERIALIZER_HPP

#include <webcpp/csv/config.hpp>

#include <webcpp/csv/adapters/binding.hpp>
#include <webcpp/csv/adapters/options.hpp>
#include <webcpp/csv/adapters/writer.hpp>
#include <webcpp/csv/encoder.hpp>
#include <webcpp/csv/error.hpp>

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
#include <string>
#include <string_view>
#include <system_error>

namespace webcpp::csv {

namespace adapters::detail {

/** The CSV description of the shared Wire pull serializer.

    The pull encoder is a CSV encoder over the serializer's packet with the
    layout of the bound source, which plan() binds before the first byte:
    the header row needs the column names before the first value.
*/
struct serializer_format {
    /** The CSV Wire binding. */
    using binding = wire_binding;
    /** Dialect, budgets, style and bool spellings. */
    using options_type = write_options;
    /** The table encoder over the serializer's packet. */
    using pull_encoder = table_encoder<encoder<wire::packet_sink>>;

    /** Build the encoder of one table.
        @param packet The serializer's packet.
        @param options Write options.
        @return The encoder.
    */
    static pull_encoder make_encoder(wire::packet& packet, options_type options) {
        return {encoder<wire::packet_sink>(wire::packet_sink{&packet}, options.encoding),
                options.booleans};
    }

    /** The structural writer of the shared traversal.
        @tparam E The pull encoder.
    */
    template <class E>
    using writer = wire_writer<E>;

    /** The code of a failed writer result.
        @param r Failed result.
        @return Its code.
    */
    static boost::system::error_code error_of(boost::system::result<void> const& r) {
        return r.error();
    }

    /** Bind the layout of the source type and check the bool spellings.
        @tparam T Table source.
        @param source Unused; its type selects the layout.
        @param e The pull encoder.
        @param ec Set to invalid_argument for invalid bool spellings.
    */
    template <table_source T>
    static void plan(T const& source, pull_encoder& e, boost::system::error_code& ec) {
        static_cast<void>(source);
        if (auto const b = csv::detail::validate(e.booleans); b != errc::success) {
            ec = make_error_code(b);
            return;
        }
        e.template prepare<T>();
    }
};

}  // namespace adapters::detail

/** Incrementally write one typed value as a CSV table into caller buffers.

    This is webcpp::wire::basic_serializer over the CSV encoder, restricted
    to table sources: reset(&source, options) binds a stable source,
    read(buffer, ec) fills a caller buffer and may split any token, even a
    line break, across reads, done() reports completion. It holds one
    encoder operation at a time (the header row is one) and borrows field
    text from the source. The output equals serialize() with the same
    options for every buffer size. A failure persists until reset and
    invalidates every byte produced so far. A zero capacity read is
    insufficient_buffer; a read before any reset is invalid_state.
*/
class serializer {
    wire::basic_serializer<adapters::detail::serializer_format> inner_;

public:
    /** An unbound serializer. */
    serializer() = default;

    /** Bind a stable source and abandon any previous output; nothing is written.
        @tparam T Table source.
        @param source Value kept alive and unchanged until done() or the next reset.
        @param options Dialect, budgets, style and bool spellings.
    */
    template <table_source T>
    void reset(T const* source, write_options const& options = {}) {
        inner_.reset(source, options);
    }

    /** Whether the bound table has been delivered completely.
        @return True after the final byte, until the next reset.
    */
    [[nodiscard]] bool done() const noexcept { return inner_.done(); }

    /** Produce bytes into a buffer.
        @param buffer Writable storage disjoint from the source.
        @param ec Cleared on success, else the sticky failure.
        @return The filled prefix of the buffer.
    */
    std::span<std::byte> read(std::span<std::byte> buffer, boost::system::error_code& ec) {
        return inner_.read(buffer, ec);
    }

    /** Produce characters into a buffer.
        @param data Writable storage.
        @param n Capacity.
        @param ec Cleared on success, else the sticky failure.
        @return The filled prefix.
    */
    std::string_view read(char* data, std::size_t n, boost::system::error_code& ec) {
        return inner_.read(data, n, ec);
    }

    /** Produce characters into an array.
        @tparam N Capacity.
        @param buf Writable array.
        @param ec Cleared on success, else the sticky failure.
        @return The filled prefix.
    */
    template <std::size_t N>
    // NOLINTNEXTLINE(modernize-avoid-c-arrays): the array overload of wire::basic_serializer
    std::string_view read(char (&buf)[N], boost::system::error_code& ec) {
        return inner_.read(buf, N, ec);
    }

#ifndef WEBCPP_CSV_NO_EXCEPTIONS
    /** Produce characters, throwing boost::system::system_error on failure.
        @param data Writable storage.
        @param n Capacity.
        @return The filled prefix, empty after completion.
    */
    std::string_view read(char* data, std::size_t n) {
        boost::system::error_code ec;
        auto const chunk = inner_.read(data, n, ec);
        if (ec) {
            boost::system::throw_exception_from_error(ec, BOOST_CURRENT_LOCATION);
        }
        return chunk;
    }

    /** Produce characters into an array, throwing on failure.
        @tparam N Capacity.
        @param buf Writable array.
        @return The filled prefix, empty after completion.
    */
    template <std::size_t N>
    // NOLINTNEXTLINE(modernize-avoid-c-arrays): the array overload of wire::basic_serializer
    std::string_view read(char (&buf)[N]) {
        return read(buf, N);
    }
#endif
};

/** Write one typed value as a complete CSV table.

    A flat described record is a table of one data record, a sequence of
    records is a table of records and a sequence of sequences of leaves is
    a table of positional rows. With the default options the first record
    holds the resolved member names in declaration order, every record ends
    with CRLF and a field is quoted only when it must be. The output comes
    from the serializer.
    @tparam T Table source.
    @param value Value kept alive and unchanged during the call.
    @param ec Cleared on success, otherwise the first failure.
    @param options Dialect, budgets, style and bool spellings.
    @return The complete table, or an empty string on failure.
*/
template <table_source T>
[[nodiscard]] std::string serialize(T const& value, boost::system::error_code& ec,
                                    write_options const& options = {}) {
    serializer sr;
    sr.reset(std::addressof(value), options);
    std::string output;
    std::array<char, 4096> buffer{};
    while (!sr.done()) {
        auto const chunk = sr.read(buffer.data(), buffer.size(), ec);
        if (ec) {
            return {};
        }
        output.append(chunk);
    }
    ec.clear();
    return output;
}

/** Report serialization through a standard error code.
    @tparam T Table source.
    @param value Value kept alive and unchanged during the call.
    @param ec Cleared on success, otherwise the first failure.
    @param options Dialect, budgets, style and bool spellings.
    @return The complete table, or an empty string on failure.
*/
template <table_source T>
[[nodiscard]] std::string serialize(T const& value, std::error_code& ec,
                                    write_options const& options = {}) {
    boost::system::error_code tmp;
    auto out = csv::serialize(value, tmp, options);
    ec = tmp;
    return out;
}

#ifndef WEBCPP_CSV_NO_EXCEPTIONS
/** Write one typed value as a complete CSV table, throwing on failure.
    @tparam T Table source.
    @param value Value kept alive and unchanged during the call.
    @param options Dialect, budgets, style and bool spellings.
    @return The complete table.
    @par Exceptions
    Throws boost::system::system_error with the first failure.
*/
template <table_source T>
[[nodiscard]] std::string serialize(T const& value, write_options const& options = {}) {
    boost::system::error_code ec;
    auto out = csv::serialize(value, ec, options);
    if (ec) {
        boost::system::throw_exception_from_error(ec, BOOST_CURRENT_LOCATION);
    }
    return out;
}
#endif

}  // namespace webcpp::csv

#endif  // WEBCPP_CSV_SERIALIZER_HPP
