// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_CSV_ADAPTERS_PARSE_INTO_HPP
#define WEBCPP_CSV_ADAPTERS_PARSE_INTO_HPP

#include <webcpp/csv/config.hpp>

#include <webcpp/csv/adapters/binding.hpp>
#include <webcpp/csv/adapters/options.hpp>
#include <webcpp/csv/basic_parser.hpp>
#include <webcpp/csv/error.hpp>
#include <webcpp/csv/events.hpp>
#include <webcpp/csv/source.hpp>

#include <webcpp/wire/destination.hpp>
#include <webcpp/wire/event.hpp>
#include <webcpp/wire/input.hpp>
#include <webcpp/wire/project.hpp>
#include <webcpp/wire/schema.hpp>

#include <boost/assert/source_location.hpp>
#include <boost/mp11.hpp>
#include <boost/system/error_code.hpp>
#include <boost/system/system_error.hpp>

#include <algorithm>
#include <array>
#include <bitset>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace webcpp::csv::adapters::detail {

/** The resolved column names of a flat record, in declaration order.
    @tparam R Flat record.
*/
template <flat_record R>
struct columns_of {
    /** The shared layout. */
    using schema = wire::record_schema<R, wire_binding>;
    /** Number of columns. */
    static constexpr std::size_t count = schema::count;
    /** Longest resolved name, the bound of a header name worth matching. */
    static constexpr std::size_t longest = [] {
        std::size_t n = 0;
        for (auto const name : schema::declared) {
            n = (std::max)(n, name.size());
        }
        return n;
    }();
};

/** Drive a table of records, or one record, from native events through wire::typed_reader.

    The handler turns the native events of one table into the generic events
    of the destination's shape, and the shared typed input assigns and
    appends. A table of records is a sequence; a data record is a record
    whose keys are its columns: header names with a header, the members in
    declaration order without one. The header is resolved while it streams,
    in bounded storage, and checked once it ends: a column without a member
    is unknown_field unless ignored, two columns of one member are
    duplicate_key, a member without a column is missing_field. Text fields
    stream as fragments; any other leaf collects its pieces, bounded by the
    field budget, and converts the complete text. A record is delivered only
    at its line break or at the end of input. A one-record destination is
    assigned at the end of the table, only when it holds exactly one data
    record.
    @tparam T Table destination of records.
    @tparam Rows False for record shapes; row tables have their own handler.
*/
template <table_destination T, bool Rows = shape_of<T> == shape::rows>
class into_handler {
    using binding = wire_binding;
    static constexpr shape kind = shape_of<T>;
    using record = record_type<T>::type;
    using columns = columns_of<record>;
    static constexpr std::size_t npos = static_cast<std::size_t>(-1);
    using staged_type = std::conditional_t<kind == shape::record, T, std::monostate>;

    T* out_;
    read_options options_;
    staged_type staged_{};
    std::optional<wire::typed_reader<T, binding>> reader_;
    std::vector<std::size_t> columns_;
    std::array<char, columns::longest + 1> name_{};
    std::size_t name_size_{};
    std::string scratch_;
    std::uint64_t records_{};
    std::size_t column_{};
    std::size_t member_{};
    bool by_name_{};
    bool header_row_{};
    bool header_seen_{};
    bool field_open_{};

    static bool fail(boost::system::error_code& ec, errc why) {
        ec = make_error_code(why);
        return false;
    }

    bool offer(wire::event const& e, boost::system::error_code& ec) {
        if (!reader_) {
            return fail(ec, errc::invalid_state);
        }
        static_cast<void>((*reader_)(e, ec));
        return !ec;
    }

    bool offer_kind(wire::event_kind k, boost::system::error_code& ec) {
        wire::event e{};
        e.kind = k;
        return offer(e, ec);
    }

    // Offer one leaf of type M: text streams, every other type converts the
    // complete text of the field.
    template <class M>
    bool leaf(event const& e, boost::system::error_code& ec) {
        if constexpr (std::same_as<M, std::string>) {
            auto t = wire::make_text(e.data);
            t.partial = e.kind == event_kind::field_part;
            if (t.partial) {
                t.count.reset();
            }
            return offer(t, ec);
        } else {
            scratch_.append(e.data);
            if (e.kind == event_kind::field_part) {
                return true;
            }
            wire::event v{};
            auto const r = text_event<M>(scratch_, options_.booleans, v);
            scratch_.clear();
            return r == errc::success ? offer(v, ec) : fail(ec, r);
        }
    }

    // Keep the bounded prefix of a header name; longer names match no member.
    // name_size_ saturates at the buffer size, one past the longest member
    // name, so it never indexes past the buffer and never wraps.
    void name_piece(std::string_view piece) noexcept {
        auto const n = (std::min)(name_.size() - name_size_, piece.size());
        if (n != 0) {
            std::ranges::copy_n(piece.begin(), static_cast<std::ptrdiff_t>(n),
                                name_.begin() + static_cast<std::ptrdiff_t>(name_size_));
        }
        name_size_ = piece.size() > n ? name_.size() : name_size_ + n;
    }

    [[nodiscard]] std::size_t resolve_name() const noexcept {
        if (name_size_ > columns::longest) {
            return npos;
        }
        auto const found = columns::schema::find(std::string_view(name_.data(), name_size_));
        return found == columns::schema::npos ? npos : found;
    }

    bool header_field(event const& e) {
        name_piece(e.data);
        if (e.kind == event_kind::field_end) {
            columns_.push_back(resolve_name());
            name_size_ = 0;
        }
        return true;
    }

    bool check_header(boost::system::error_code& ec) {
        std::bitset<columns::count> seen;
        for (auto const m : columns_) {
            if (m == npos) {
                if (options_.unknown_columns == wire::unknown_keys::reject) {
                    return fail(ec, errc::unknown_field);
                }
                continue;
            }
            if (seen.test(m)) {
                return fail(ec, errc::duplicate_key);
            }
            seen.set(m);
        }
        return seen.count() == columns::count || fail(ec, errc::missing_field);
    }

    // Select the member of the current column and offer its key.
    bool open_field(boost::system::error_code& ec) {
        field_open_ = true;
        if (by_name_) {
            member_ = column_ < columns_.size() ? columns_[column_] : npos;
        } else {
            member_ = column_ < columns::count ? column_ : npos;
        }
        if (member_ == npos) {
            return options_.unknown_columns != wire::unknown_keys::reject ||
                   fail(ec, errc::unknown_field);
        }
        return offer(wire::make_text(columns::schema::declared[member_]), ec);
    }

    bool record_field(event const& e, boost::system::error_code& ec) {
        if (!field_open_ && !open_field(ec)) {
            return false;
        }
        if (member_ == npos) {
            return true;
        }
        return boost::mp11::mp_with_index<columns::count>(member_, [&](auto i) {
            using descriptor = boost::mp11::mp_at<wire::public_members<record>, decltype(i)>;
            using member_type =
                std::remove_cvref_t<decltype(std::declval<record&>().*descriptor::pointer)>;
            return leaf<member_type>(e, ec);
        });
    }

    bool begin_table(boost::system::error_code& ec) {
        if (auto const v = csv::detail::validate(options_.booleans); v != errc::success) {
            return fail(ec, v);
        }
        if constexpr (kind == shape::record) {
            staged_ = T{};
            reader_.emplace(staged_, wire::project_options{.unknown = options_.unknown_columns});
        } else {
            reader_.emplace(*out_, wire::project_options{.unknown = options_.unknown_columns});
        }
        records_ = 0;
        columns_.clear();
        scratch_.clear();
        name_size_ = 0;
        header_row_ = false;
        header_seen_ = false;
        field_open_ = false;
        // An else, not a return after the branch, which MSVC's C4702 calls unreachable.
        if constexpr (kind != shape::record) {
            return offer_kind(wire::event_kind::begin_array, ec);
        } else {
            return true;
        }
    }

    bool begin_row(event const& e, boost::system::error_code& ec) {
        column_ = 0;
        field_open_ = false;
        // The parser's dialect marks the header; the mapping options must expect it.
        if (e.header != (by_name_ && !header_seen_)) {
            return fail(ec, errc::invalid_argument);
        }
        if (e.header) {
            header_seen_ = true;
            header_row_ = true;
            columns_.clear();
            return true;
        }
        // A one-record destination takes a single data record. The shape is a constant, which
        // a plain if would test at run time (MSVC's C4127).
        if constexpr (kind == shape::record) {
            if (records_ != 0) {
                return fail(ec, errc::record_count_mismatch);
            }
        }
        return offer_kind(wire::event_kind::begin_map, ec);
    }

    bool field(event const& e, boost::system::error_code& ec) {
        bool const ok = header_row_ ? header_field(e) : record_field(e, ec);
        if (ok && e.kind == event_kind::field_end) {
            ++column_;
            field_open_ = false;
        }
        return ok;
    }

    bool end_row(boost::system::error_code& ec) {
        if (header_row_) {
            header_row_ = false;
            return check_header(ec);
        }
        ++records_;
        return offer_kind(wire::event_kind::end_map, ec);
    }

    bool end_table(boost::system::error_code& ec) {
        // Mapping by name needs a header, which only a parser without one omits.
        if (by_name_ && !header_seen_) {
            return fail(ec, errc::invalid_argument);
        }
        if constexpr (kind == shape::record) {
            if (records_ != 1 || !reader_->done()) {
                return fail(ec, errc::record_count_mismatch);
            }
            *out_ = std::move(staged_);
            return true;
        } else {
            return offer_kind(wire::event_kind::end_array, ec);
        }
    }

public:
    /** Borrow the destination across parser resets.
        @param out Destination kept alive and disjoint from the input.
        @param options Mapping options; the dialect must equal the parser's. A
        parser that disagrees about the header fails with invalid_argument.
    */
    into_handler(T* out, read_options const& options)
        : out_(out),
          options_(options),
          by_name_(options.parsing.dialect.header == header_row::present) {}

    /** Map one native event.
        @param e Native event.
        @param ec Set on failure.
        @return False on failure.
    */
    bool on_event(event const& e, boost::system::error_code& ec) {
        switch (e.kind) {
            case event_kind::table_begin: return begin_table(ec);
            case event_kind::row_begin: return begin_row(e, ec);
            case event_kind::field_part:
            case event_kind::field_end: return field(e, ec);
            case event_kind::row_end: return end_row(ec);
            case event_kind::table_end: return end_table(ec);
        }
        return true;
    }

    /** Whether the destination received a complete table.
        @return True after a successful end of table.
    */
    [[nodiscard]] bool done() const noexcept { return reader_ && reader_->done(); }
};

/** Fill a row table from native events, with the shared Wire destination rules.

    Every record, the header included, is one row: a sequence of fields
    converted with the leaf grammars. The destination is cleared when the
    table starts and receives each row once its line break or the end of
    input arrives, through wire::commit, so a refused insertion is
    sink_rejected. Text fields stream into their element; other leaves
    collect their pieces, bounded by the field budget.

    Row tables do not go through wire::typed_reader: the typed reader of a
    sequence of sequences crashes Clang 18.1 at -O0 on aarch64 (its nested
    leaf state holds a [[no_unique_address]] std::monostate); the behaviour
    is the same.
    @tparam T Row table destination.
*/
template <table_destination T>
class into_handler<T, true> {
    using binding = wire_binding;
    using row_type = std::ranges::range_value_t<T const>;
    using element = std::ranges::range_value_t<row_type const>;

    T* out_;
    read_options options_;
    std::optional<row_type> row_;
    std::optional<element> cell_;
    std::string scratch_;
    bool done_{};

    static bool fail(boost::system::error_code& ec, errc why) {
        ec = make_error_code(why);
        return false;
    }

    bool field(event const& e, boost::system::error_code& ec) {
        if constexpr (std::same_as<element, std::string>) {
            if (!cell_) {
                cell_.emplace();
            }
            cell_->append(e.data);
        } else {
            scratch_.append(e.data);
        }
        if (e.kind == event_kind::field_part) {
            return true;
        }
        if constexpr (!std::same_as<element, std::string>) {
            cell_.emplace();
            auto const r = read_text(scratch_, options_.booleans, *cell_);
            scratch_.clear();
            if (r != errc::success) {
                return fail(ec, r);
            }
        }
        bool const stored = wire::commit<binding>(*row_, std::move(*cell_), ec);
        cell_.reset();
        return stored;
    }

public:
    /** Borrow the destination across parser resets.
        @param out Destination kept alive and disjoint from the input.
        @param options Mapping options; the dialect must equal the parser's.
    */
    into_handler(T* out, read_options const& options) : out_(out), options_(options) {}

    /** Fill the destination from one native event.
        @param e Native event.
        @param ec Set on failure.
        @return False on failure.
    */
    bool on_event(event const& e, boost::system::error_code& ec) {
        switch (e.kind) {
            case event_kind::table_begin:
                if (auto const v = csv::detail::validate(options_.booleans); v != errc::success) {
                    return fail(ec, v);
                }
                done_ = false;
                scratch_.clear();
                cell_.reset();
                wire::start<binding>(*out_);
                return true;
            case event_kind::row_begin: row_.emplace(); return true;
            case event_kind::field_part:
            case event_kind::field_end: return field(e, ec);
            case event_kind::row_end: {
                bool const stored = wire::commit<binding>(*out_, std::move(*row_), ec);
                row_.reset();
                return stored;
            }
            case event_kind::table_end: done_ = true; return true;
        }
        return true;
    }

    /** Whether the destination received a complete table.
        @return True after a successful end of table.
    */
    [[nodiscard]] bool done() const noexcept { return done_; }
};

/** The text of a contiguous input of bytes: a string literal loses its final zero.
    @tparam R Contiguous sized range of one-byte elements.
    @param input Input.
    @return The same storage as characters.
*/
template <class R>
    requires std::ranges::contiguous_range<R const> && std::ranges::sized_range<R const> &&
             byte_like<std::remove_cv_t<std::ranges::range_value_t<R const>>>
[[nodiscard]] std::string_view input_text(R const& input) noexcept {
    auto const size = static_cast<std::size_t>(std::ranges::size(input));
    auto const* data = reinterpret_cast<char const*>(std::ranges::data(input));
    constexpr bool literal =
        std::is_array_v<R> && std::same_as<std::remove_cv_t<std::ranges::range_value_t<R>>, char>;
    bool const terminated = literal && size != 0 && data[size - 1] == '\0';
    return {data, terminated ? size - 1 : size};
}

/** A contiguous input of bytes: a string, a string literal, a span of bytes.
    @tparam R Candidate.
*/
template <class R>
concept byte_input = std::ranges::contiguous_range<R const> && std::ranges::sized_range<R const> &&
                     byte_like<std::remove_cv_t<std::ranges::range_value_t<R const>>>;

}  // namespace webcpp::csv::adapters::detail

namespace webcpp::csv {

/** An incremental parser that fills a typed destination, one table per reset.

    Construct it with the read options, a pointer to the destination and the
    same read options again: `parser_for<T> p(o.parsing, &out, o)`. A
    parser whose dialect disagrees with the mapping options about the header
    fails with invalid_argument at the first record, or at the end of a
    table without records. Each write may be any chunk; the table ends with
    the last write. A sequence destination is cleared when the table starts
    and receives each record once it is complete, so a failure can leave a
    prefix of complete records. location() tells where a failure was
    detected: a field that does not convert is located at its raw slice.
    @tparam T Table destination.
*/
template <table_destination T>
using parser_for = basic_parser<adapters::detail::into_handler<T>>;

/** Parse one complete table directly into a typed destination, without an index.

    The input is the whole table. With a header (the default dialect of
    read_options) every data record maps to a described record by column
    name; without one, by position. A row table receives every record. No
    index is built: the parser drives wire::typed_reader. The destination
    must not alias the input. A sequence destination is cleared and can hold
    a prefix of complete records after a failure; a one-record destination
    is assigned only on success. Allocation and destination exceptions
    propagate.
    @tparam T Table destination.
    @tparam R Contiguous input of one-byte elements; a string literal loses its final zero.
    @param out Destination.
    @param input The complete table.
    @param ec Cleared on success, otherwise the first failure.
    @param options Dialect, budgets and mapping policy.
*/
template <table_destination T, adapters::detail::byte_input R>
void parse_into(T& out, R const& input, boost::system::error_code& ec,
                read_options const& options = {}) {
    parser_for<T> p(options.parsing, std::addressof(out), options);
    auto const text = adapters::detail::input_text(input);
    static_cast<void>(p.write_some(false, text.data(), text.size(), ec));
    if (!ec && !p.done()) {
        ec = make_error_code(errc::invalid_state);
    }
}

/** Report the same outcome through a standard error code.
    @tparam T Table destination.
    @tparam R Contiguous input of one-byte elements.
    @tparam Error std::error_code, deduced to exclude implicit conversions.
    @param out Destination.
    @param input The complete table.
    @param ec Cleared on success, otherwise the first failure.
    @param options Dialect, budgets and mapping policy.
*/
template <table_destination T, adapters::detail::byte_input R, std::same_as<std::error_code> Error>
void parse_into(T& out, R const& input, Error& ec, read_options const& options = {}) {
    boost::system::error_code tmp;
    csv::parse_into(out, input, tmp, options);
    ec = tmp;
}

#ifndef WEBCPP_CSV_NO_EXCEPTIONS
/** Parse one complete table into a typed destination, throwing on failure.
    @tparam T Table destination.
    @tparam R Contiguous input of one-byte elements.
    @param out Destination.
    @param input The complete table.
    @param options Dialect, budgets and mapping policy.
    @par Exceptions
    Throws boost::system::system_error with the first failure.
*/
template <table_destination T, adapters::detail::byte_input R>
void parse_into(T& out, R const& input, read_options const& options = {}) {
    boost::system::error_code ec;
    csv::parse_into(out, input, ec, options);
    if (ec) {
        boost::system::throw_exception_from_error(ec, BOOST_CURRENT_LOCATION);
    }
}
#endif

}  // namespace webcpp::csv

#endif  // WEBCPP_CSV_ADAPTERS_PARSE_INTO_HPP
