// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_ADAPTERS_PARSE_INTO_HPP
#define WEBCPP_BENCODE_ADAPTERS_PARSE_INTO_HPP

#include <webcpp/bencode/config.hpp>

#include <webcpp/bencode/adapters/record.hpp>
#include <webcpp/bencode/basic_parser.hpp>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <string_view>
#include <system_error>
#include <utility>

namespace webcpp::bencode::adapters::detail {

/** Decode a strict flat record or an array of records.

    Keys are compared against the next required field as fragments
    arrive, without buffering a key.
    The application lends the destination for the lifetime of the parser.
*/
template <destination T>
class into_handler {
    using R = row<T>;
    using S = schema<R>;
    enum class phase { start, rows, key, value, done };
    T* out_;
    R row_{};
    phase state_{};
    std::size_t index_{};

    static bool reject(code& ec, errc why = errc::conversion_failed) {
        ec = why;
        return false;
    }

    bool field() const { return state_ == phase::value && index_ < S::count; }

    bool next() {
        ++index_;
        state_ = phase::key;
        return true;
    }

    template <class I>
    bool integer(I input, code& ec) {
        if (!field())
            return reject(ec);
        return S::visit(row_, index_, [&](auto& x) {
            using M = std::remove_reference_t<decltype(x)>;
            if constexpr (number<M>) {
                if (!std::in_range<M>(input))
                    return reject(ec, errc::integer_overflow);
                x = static_cast<M>(input);
                return next();
            } else
                return reject(ec, errc::type_mismatch);
        });
    }

public:
    /** Require canonical lengths even in inspection mode. */
    static constexpr bool require_canonical_lengths = true;
    /** Leave the record count to the runtime budget. */
    static constexpr auto max_array_size = (std::numeric_limits<std::size_t>::max)();
    /** Reject dictionaries larger than the schema. */
    static constexpr auto max_dictionary_size = S::count;
    /** Length of the longest required key in bytes. */
    static constexpr auto max_key_size = [] {
        std::size_t n{};
        for (auto name : S::names)
            n = (std::max)(n, name.size());
        return n;
    }();
    /** Leave payload lengths to the runtime budget. */
    static constexpr auto max_bytes_size = max_array_size;
    /** Leave integer digit limits to the runtime budget. */
    static constexpr auto max_integer_digits = max_array_size;

    /** Borrow the typed destination across parser resets. */
    explicit into_handler(T* out) : out_(out) {}

    /** Reset the mapping state and prepare the destination. */
    bool on_document_begin(code& ec) {
        if (!out_)
            return reject(ec, errc::invalid_argument);
        start(*out_);
        index_ = 0;
        state_ = phase::start;
        return true;
    }

    /** Check that the requested root has been received. */
    bool on_document_end(code& ec) { return state_ == phase::done || reject(ec); }

    /** Accept an array only at the root of a sequence. */
    bool on_array_begin(code& ec) {
        if (field())
            return reject(ec, errc::type_mismatch);
        if (!sequence<T> || state_ != phase::start)
            return reject(ec);
        state_ = phase::rows;
        return true;
    }

    /** Complete a sequence of records. */
    bool on_array_end(std::size_t, code& ec) {
        if (state_ != phase::rows)
            return reject(ec);
        state_ = phase::done;
        return true;
    }

    /** Prepare a fresh record for its first field. */
    bool on_dictionary_begin(code& ec) {
        if (field())
            return reject(ec, errc::type_mismatch);
        if (state_ != (sequence<T> ? phase::rows : phase::start))
            return reject(ec);
        row_ = R{};
        index_ = 0;
        state_ = phase::key;
        return true;
    }

    /** Commit a record only after every field has arrived. */
    bool on_dictionary_end(std::size_t count, code& ec) {
        if (state_ != phase::key || count != S::count || index_ != S::count)
            return reject(ec);
        if (!commit(*out_, std::move(row_), ec))
            return false;
        state_ = sequence<T> ? phase::rows : phase::done;
        return true;
    }

    /** Check the announced length against the next required name. */
    bool on_key_size(std::size_t n, code& ec) {
        return (state_ == phase::key && index_ < S::count && n == S::names[index_].size()) ||
               reject(ec);
    }

    /** Match a key fragment using its cumulative byte count. */
    bool on_key_part(byte_view bytes, std::size_t n, code& ec) {
        if (state_ != phase::key || index_ >= S::count)
            return reject(ec);
        auto name = S::names[index_];
        return (bytes.size() <= n && n <= name.size() &&
                name.substr(n - bytes.size(), bytes.size()) == as_text(bytes)) ||
               reject(ec);
    }

    /** Finish matching a name and expect its value. */
    bool on_key(byte_view bytes, std::size_t n, code& ec) {
        if (!on_key_part(bytes, n, ec))
            return false;
        if (n != S::names[index_].size())
            return reject(ec);
        state_ = phase::value;
        return true;
    }

    /** Check that an integer fragment occurs in a value position. */
    bool on_integer_part(std::string_view, std::size_t, code& ec) { return field() || reject(ec); }

    /** Assign a signed integer after checking the field range. */
    bool on_int64(std::int64_t n, std::string_view, std::size_t, code& ec) {
        return integer(n, ec);
    }

    /** Assign an unsigned integer after checking the field range. */
    bool on_uint64(std::uint64_t n, std::string_view, std::size_t, code& ec) {
        return integer(n, ec);
    }

    /** Reject integers beyond the supported field widths. */
    bool on_big_integer(std::string_view, std::size_t, code& ec) {
        if (!field())
            return reject(ec);
        return S::visit(row_, index_, [&](auto& x) {
            using M = std::remove_reference_t<decltype(x)>;
            return reject(ec, number<M> ? errc::integer_overflow : errc::type_mismatch);
        });
    }

    /** Prepare a string field without reserving an untrusted size. */
    bool on_bytes_size(std::size_t, code& ec) {
        if (!field())
            return reject(ec);
        return S::visit(row_, index_, [&](auto& x) {
            if constexpr (std::same_as<decltype(x), std::string&>) {
                x.clear();
                return true;
            } else
                return reject(ec, errc::type_mismatch);
        });
    }

    /** Copy one fragment into the current string field. */
    bool on_bytes_part(byte_view b, std::size_t, code& ec) {
        if (!field())
            return reject(ec);
        return S::visit(row_, index_, [&](auto& x) {
            if constexpr (std::same_as<decltype(x), std::string&>) {
                if (!b.empty())
                    x.append(as_text(b));
                return true;
            } else
                return reject(ec, errc::type_mismatch);
        });
    }

    /** Copy the last payload fragment and advance to the next field. */
    bool on_bytes(byte_view b, std::size_t n, code& ec) {
        return on_bytes_part(b, n, ec) && next();
    }
};
}  // namespace webcpp::bencode::adapters::detail

namespace webcpp::bencode {
/** Incrementally read a flat record or a sequence of records.

    Pass a non-null pointer to the destination after the parser options.
    The parser borrows it through reset and clears sequences at each document
    start. A write ends at the first root and reports the consumed prefix.
    Keys must match the next required field and lengths must be canonical.
    A failed insertion returns sink_error. No callback retains input bytes.
    @tparam T Destination record or sequence with clear and push_back.
*/
template <adapters::detail::destination T>
using parser_for = basic_parser<adapters::detail::into_handler<T>>;

/** Decode one strict document into a described record or a sequence.

    Required public members are unique integral fields up to 64 bits and
    std::string payloads. Input must not alias the destination. A record is
    committed when its final marker arrives, before checking for a suffix.
    The target can contain an accepted prefix on error. Destination operations
    can allocate or throw. A successful call clears the error code.

    A destination sequence must clear all previous elements and append
    exactly one row per successful push_back. A bool return or the second
    member of an insertion pair reports rejection. A sized destination must
    grow. Unsized destinations with a void insertion must guarantee success.

    @tparam T Output record or sequence.
    @param out Destination kept disjoint from the input.
    @param input One complete Bencode document.
    @param ec Cleared on success, otherwise set to the first error.
    @param opts Input budgets with strict document framing.
*/
template <adapters::detail::destination T>
void parse_into(T& out, std::string_view input, boost::system::error_code& ec,
                parse_options const& opts = {}) {
    if (opts.policy != parsing_mode::strict || opts.mode != framing::document) {
        ec = errc::invalid_argument;
        return;
    }
    parser_for<T> p(opts, &out);
    auto n = p.write_some(false, input.data(), input.size(), ec);
    if (!ec && n != input.size())
        ec = errc::trailing_data;
    if (!ec && !p.done())
        ec = errc::incomplete_document;
}

/** Decode a counted byte span with the same ownership and failure contract.
    @tparam T Output record or sequence.
    @param out Destination kept disjoint from the input.
    @param input One complete Bencode document.
    @param ec Cleared on success, otherwise set to the first error.
    @param opts Input budgets with strict document framing.
*/
template <adapters::detail::destination T>
void parse_into(T& out, byte_view input, boost::system::error_code& ec,
                parse_options const& opts = {}) {
    parse_into(out, as_text(input), ec, opts);
}

/** Keep interior zeros in an array, omitting only a final terminator.
    @tparam T Output record or sequence.
    @tparam N Character array extent.
    @param out Destination kept disjoint from the input.
    @param input One complete Bencode document.
    @param ec Cleared on success, otherwise set to the first error.
    @param opts Input budgets with strict document framing.
*/
template <adapters::detail::destination T, std::size_t N>
void parse_into(T& out, char const (&input)[N], boost::system::error_code& ec,
                parse_options const& opts = {}) {
    bencode::parse_into(out, bencode::as_bytes(input), ec, opts);
}

/** Translate the same parse outcome to a standard error code.
    @tparam T Output record or sequence.
    @tparam Input Counted string, byte span or character array.
    @param out Destination kept disjoint from the input.
    @param input One complete Bencode document.
    @param ec Cleared on success, otherwise set to the first error.
    @param opts Input budgets with strict document framing.
*/
template <adapters::detail::destination T, class Input>
    requires requires(T& out, Input const& input, boost::system::error_code& ec) {
        bencode::parse_into(out, input, ec);
    }
void parse_into(T& out, Input const& input, std::error_code& ec, parse_options const& opts = {}) {
    boost::system::error_code tmp;
    bencode::parse_into(out, input, tmp, opts);
    ec = tmp;
}

#ifndef WEBCPP_BENCODE_NO_EXCEPTIONS
/** Throw boost::system::system_error on a reported conversion failure.
    @tparam T Output record or sequence.
    @tparam Input Counted string, byte span or character array.
    @param out Destination kept disjoint from the input.
    @param input One complete Bencode document.
    @param opts Input budgets with strict document framing.
*/
template <adapters::detail::destination T, class Input>
    requires requires(T& out, Input const& input, boost::system::error_code& ec) {
        bencode::parse_into(out, input, ec);
    }
void parse_into(T& out, Input const& input, parse_options const& opts = {}) {
    boost::system::error_code ec;
    bencode::parse_into(out, input, ec, opts);
    if (ec)
        boost::system::throw_exception_from_error(ec, BOOST_CURRENT_LOCATION);
}
#endif
}  // namespace webcpp::bencode
#endif
