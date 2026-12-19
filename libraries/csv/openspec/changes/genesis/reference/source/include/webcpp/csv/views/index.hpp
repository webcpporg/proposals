// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_CSV_VIEWS_INDEX_HPP
#define WEBCPP_CSV_VIEWS_INDEX_HPP

#include <webcpp/csv/config.hpp>

#include <webcpp/csv/detail/machine.hpp>
#include <webcpp/csv/diagnostic.hpp>
#include <webcpp/csv/error.hpp>
#include <webcpp/csv/events.hpp>
#include <webcpp/csv/options.hpp>
#include <webcpp/csv/source.hpp>
#include <webcpp/csv/views/field.hpp>
#include <webcpp/csv/views/row.hpp>

#include <concepts>
#include <cstddef>
#include <memory_resource>
#include <new>
#include <optional>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace webcpp::csv::views {

namespace detail {
struct index_builder;
}  // namespace detail

/** A move-only index of one complete table over a stable buffer.

    The index holds one slot per record and one per field, in caller storage
    or in vectors of a caller-selected memory resource. The input bytes, the
    resource and any caller storage outlive the document and every row or
    field taken from it. Rows and fields refer to the storage, not to the
    document object: moving the document keeps them valid, destroying it
    does not. A temporary document cannot lend its rows.
*/
class document_view {
    friend struct detail::index_builder;

    detail::table_ref table_{};
    std::size_t records_{};
    std::size_t fields_{};
    bool bom_{};
    std::pmr::vector<row_record> owned_rows_;
    std::pmr::vector<field_record> owned_fields_;

    document_view(std::pmr::memory_resource* resource)
        : owned_rows_(resource), owned_fields_(resource) {}

    std::size_t first_data() const noexcept { return table_.header && records_ != 0 ? 1 : 0; }

public:
    /** Transfer the index; rows and fields taken earlier stay valid.
        @param other Document to transfer.
    */
    document_view(document_view&& other) noexcept = default;

    /** Transfer the index into this document.
        @param other Document to transfer.
        @return This document.
    */
    document_view& operator=(document_view&& other) noexcept = default;

    /** A document is never copied implicitly. */
    document_view(document_view const&) = delete;
    /** A document is never copy-assigned. */
    document_view& operator=(document_view const&) = delete;

    /** The data records, the header excluded.
        @return A random access range of rows.
    */
    [[nodiscard]] row_range rows() const& noexcept {
        auto const first = first_data();
        return {table_, first, records_ - first};
    }

    /** A temporary document cannot lend its rows. */
    row_range rows() const&& = delete;

    /** Every record, the header included.
        @return A random access range of rows.
    */
    [[nodiscard]] row_range records() const& noexcept { return {table_, 0, records_}; }

    /** A temporary document cannot lend its records. */
    row_range records() const&& = delete;

    /** The header record, when the dialect declares one.
        @return Record 0, or nothing without a header.
    */
    [[nodiscard]] std::optional<row_view> header() const& noexcept {
        if (!table_.header || records_ == 0)
            return std::nullopt;
        return records()[0];
    }

    /** A temporary document cannot lend its header. */
    std::optional<row_view> header() const&& = delete;

    /** Find a column by its exact header name.
        @param name Unescaped name, compared as bytes.
        @return The first matching field index, or nothing without a header or match.
    */
    [[nodiscard]] std::optional<std::size_t> column(std::string_view name) const noexcept {
        if (!table_.header || records_ == 0)
            return std::nullopt;
        auto const h = records()[0];
        for (std::size_t i = 0; i < h.size(); ++i)
            if (h[i].equals(name))
                return i;
        return std::nullopt;
    }

    /** Number of records, the header included.
        @return The count.
    */
    [[nodiscard]] std::size_t record_count() const noexcept { return records_; }

    /** Number of field slots of the index.
        @return The total over every record.
    */
    [[nodiscard]] std::size_t field_count() const noexcept { return fields_; }

    /** Whether the dialect declares a header.
        @return True for header_row::present.
    */
    [[nodiscard]] bool has_header() const noexcept { return table_.header; }

    /** Whether a byte order mark was stripped.
        @return True when the input started with one and the dialect strips it.
    */
    [[nodiscard]] bool has_bom() const noexcept { return bom_; }

    /** The whole input, byte order mark included.
        @return Borrowed input bytes.
    */
    [[nodiscard]] std::string_view encoded_bytes() const noexcept { return table_.source; }
};

namespace detail {

/** Shared builder for growable and caller-owned index storage. It is a
    consumer of the recognizer's events. */
struct index_builder {
    std::span<row_record> fixed_rows;
    std::span<field_record> fixed_fields;
    bool fixed{};

    template <class F>
    static errc guarded(F&& f) noexcept {
#ifndef WEBCPP_CSV_NO_EXCEPTIONS
        try {
#endif
            f();
            return errc::success;
#ifndef WEBCPP_CSV_NO_EXCEPTIONS
        } catch (std::bad_alloc const&) {
            return errc::allocation_failure;
        } catch (std::length_error const&) {
            return errc::allocation_failure;
        }
#endif
    }

    result<document_view> build(std::string_view input, parse_options const& options,
                                std::pmr::memory_resource* resource) {
        document_view doc(resource);
        doc.table_.source = input;
        doc.table_.quote = options.dialect.quote;
        doc.table_.header = options.dialect.header == header_row::present;
        csv::detail::machine m(options, resource);
        std::size_t consumed = 0;
        std::size_t rows = 0;
        std::size_t fields = 0;
        auto refuse = [&](errc code, event const& e) -> result<document_view> {
            return diagnostic{make_error_code(code), {e.offset, e.row, e.field}};
        };
        for (;;) {
            auto const s = m.next(input.substr(consumed), true);
            consumed += s.consumed;
            if (s.what != csv::detail::signal::event) {
                if (s.what == csv::detail::signal::error)
                    return m.failure();
                return diagnostic{make_error_code(errc::invalid_state), m.location()};
            }
            auto const& e = m.current();
            switch (e.kind) {
                case event_kind::table_begin: doc.bom_ = e.bom; break;
                case event_kind::row_begin: {
                    row_record* slot{};
                    if (fixed) {
                        if (rows == fixed_rows.size())
                            return refuse(errc::workspace_exhausted, e);
                        slot = &fixed_rows[rows];
                    } else {
                        auto const code = guarded([&] { doc.owned_rows_.emplace_back(); });
                        if (code != errc::success)
                            return refuse(code, e);
                        slot = &doc.owned_rows_.back();
                    }
                    index_access::open(*slot, static_cast<std::size_t>(e.offset), fields);
                    ++rows;
                    break;
                }
                case event_kind::field_part: break;
                case event_kind::field_end: {
                    field_record* slot{};
                    if (fixed) {
                        if (fields == fixed_fields.size())
                            return refuse(errc::workspace_exhausted, e);
                        slot = &fixed_fields[fields];
                    } else {
                        auto const code = guarded([&] { doc.owned_fields_.emplace_back(); });
                        if (code != errc::success)
                            return refuse(code, e);
                        slot = &doc.owned_fields_.back();
                    }
                    index_access::field(*slot, static_cast<std::size_t>(e.offset),
                                        static_cast<std::size_t>(e.end),
                                        static_cast<std::size_t>(e.escapes));
                    ++fields;
                    break;
                }
                case event_kind::row_end: {
                    auto& slot = fixed ? fixed_rows[rows - 1] : doc.owned_rows_.back();
                    index_access::close(slot,
                                        static_cast<std::size_t>(e.end - length(e.terminator)),
                                        static_cast<std::size_t>(e.field), e.terminator);
                    break;
                }
                case event_kind::table_end:
                    doc.records_ = rows;
                    doc.fields_ = fields;
                    doc.table_.rows = fixed ? fixed_rows.data() : doc.owned_rows_.data();
                    doc.table_.fields = fixed ? fixed_fields.data() : doc.owned_fields_.data();
                    return doc;
            }
        }
    }
};

/** Deduction leaves an untyped {} to the parse_options overload. */
template <class P>
concept index_resource = (std::is_pointer_v<P> || std::is_null_pointer_v<P>) &&
                         std::convertible_to<P, std::pmr::memory_resource*>;

}  // namespace detail

/** Index one complete table, borrowing its immutable bytes.

    The index and the header names use the resource. Growth is geometric;
    for an exact storage budget use the overload with caller storage.
    @tparam R Stable input.
    @param input Whole table, kept alive and unchanged while the document and
    its rows are used.
    @param options Dialect and budgets.
    @param resource Resource kept alive through destruction of the document.
    @return The complete index, or a located diagnostic. A null resource is invalid_argument.
*/
template <stable_input R>
[[nodiscard]] result<document_view> parse_view(
    R&& input, parse_options const& options = {},
    std::pmr::memory_resource* resource = std::pmr::get_default_resource()) {
    if (!resource)
        return diagnostic{make_error_code(errc::invalid_argument), {}};
    return detail::index_builder{}.build(as_text(input), options, resource);
}

/** Index a table with default options and a borrowed resource.
    @tparam R Stable input.
    @tparam P Pointer convertible to a memory resource, or nullptr.
    @param input Whole table, kept alive and unchanged.
    @param resource Resource kept alive through destruction of the document.
    @return The index or a diagnostic; a null resource is invalid_argument.
*/
template <stable_input R, detail::index_resource P>
[[nodiscard]] result<document_view> parse_view(R&& input, P resource) {
    return parse_view(std::forward<R>(input), parse_options{}, resource);
}

/** Index a table into caller storage, allocating no slot.

    A failed build may have written scratch slots but exposes no partial
    table. Header names, kept to check duplicates, use the resource.
    @tparam R Stable input.
    @param input Whole table, kept alive and unchanged.
    @param rows One slot per record, kept alive with the document.
    @param fields One slot per field, kept alive with the document.
    @param options Dialect and budgets.
    @param names Resource for the header names; it outlives the call.
    @return The index, workspace_exhausted when a span is too small, or another diagnostic.
*/
template <stable_input R>
[[nodiscard]] result<document_view> parse_view(
    R&& input, std::span<row_record> rows, std::span<field_record> fields,
    parse_options const& options = {},
    std::pmr::memory_resource* names = std::pmr::get_default_resource()) {
    if (!names)
        return diagnostic{make_error_code(errc::invalid_argument), {}};
    return detail::index_builder{rows, fields, true}.build(as_text(input), options, names);
}

}  // namespace webcpp::csv::views

namespace webcpp::csv {
/** Expose the borrowing overloads of views::parse_view. */
using views::parse_view;
}  // namespace webcpp::csv

#endif  // WEBCPP_CSV_VIEWS_INDEX_HPP
