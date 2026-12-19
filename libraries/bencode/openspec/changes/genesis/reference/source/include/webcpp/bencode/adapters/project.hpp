// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_ADAPTERS_PROJECT_HPP
#define WEBCPP_BENCODE_ADAPTERS_PROJECT_HPP
#include <webcpp/bencode/config.hpp>

#include <webcpp/bencode/adapters/record.hpp>
#include <webcpp/bencode/views.hpp>

#include <concepts>
#include <cstddef>
#include <ranges>
#include <string>
#include <system_error>
#include <utility>

namespace webcpp::bencode::adapters {
namespace detail {
/** Fill a private value or append complete entries to a root collection. */
template <destination T>
void project_node(views::value_view v, T& out, code& ec) {
    detail::start(out);
    if constexpr (number<T>) {
        auto n = v.try_to_number<T>();
        if (!n)
            ec = n.error();
        else
            out = *n;
    } else if constexpr (std::same_as<T, std::string>) {
        auto bytes = v.try_as_byte_string();
        if (!bytes)
            ec = errc::type_mismatch;
        else
            out = as_text(*bytes);
    } else if constexpr (sequence<T>) {
        auto items = v.try_as_array();
        if (!items) {
            ec = errc::type_mismatch;
            return;
        }
        if constexpr (requires {
                          out.reserve(items->size());
                          items->size() <= out.max_size();
                      }) {
            if (items->size() <= out.max_size())
                out.reserve(items->size());
        }
        for (auto item : *items) {
            std::ranges::range_value_t<T const> element{};
            detail::project_node(item, element, ec);
            if (ec || !detail::commit(out, std::move(element), ec))
                return;
        }
    } else {
        auto obj = v.try_as_object();
        if (!obj) {
            ec = errc::type_mismatch;
            return;
        }
        if constexpr (mapping<T>) {
            for (auto [key, field] : *obj) {
                typename T::mapped_type value{};
                detail::project_node(field, value, ec);
                if (ec ||
                    !detail::insert_entry(out, std::string(as_text(key)), std::move(value), ec))
                    return;
            }
        } else {
            using S = schema<T>;
            if (obj->size() != S::count) {
                ec = errc::conversion_failed;
                return;
            }
            std::size_t i{};
            for (auto [key, field] : *obj) {
                if (as_text(key) != S::names[i]) {
                    ec = errc::conversion_failed;
                    return;
                }
                S::visit(out, i++, [&](auto& member) { detail::project_node(field, member, ec); });
                if (ec)
                    return;
            }
        }
    }
}
}  // namespace detail

/** Project an indexed subtree without reparsing it.

    The document and its input remain stable and disjoint from out. Each
    string and map key is copied. Integer conversions check the target range.
    Record fields must match the complete set of configured wire names.
    Noncanonical input is rejected before modifying out. A sequence or map
    is cleared and can retain a prefix of complete entries on failure. A
    record or scalar is assigned only after successful conversion. Allocator
    and application exceptions propagate. The result borrows no input bytes.
    @tparam T Supported scalar, described record, writable sequence or map.
    @param v A subtree of a live indexed document.
    @param out Destination kept disjoint from the document and its bytes.
    @param ec Cleared on success, otherwise set to the conversion error.
*/
template <detail::destination T>
void project(views::value_view v, T& out, boost::system::error_code& ec) {
    ec.clear();
    if (!v.is_canonical()) {
        ec = errc::non_canonical_encoding;
        return;
    }
    if constexpr (detail::sequence<T> || detail::mapping<T>) {
        detail::project_node(v, out, ec);
    } else {
        T value{};
        detail::project_node(v, value, ec);
        if (!ec)
            detail::commit(out, std::move(value), ec);
    }
}

/** Translate a projection failure to a standard error code.
    @tparam T Supported scalar, described record, writable sequence or map.
    @param v A subtree of a live indexed document.
    @param out Destination kept disjoint from the document and its bytes.
    @param ec Cleared on success, otherwise set to the conversion error.
*/
template <detail::destination T>
void project(views::value_view v, T& out, std::error_code& ec) {
    boost::system::error_code tmp;
    adapters::project(v, out, tmp);
    ec = tmp;
}

#ifndef WEBCPP_BENCODE_NO_EXCEPTIONS
/** Project a typed value and raise any reported failure.
    @tparam T Supported scalar, described record, writable sequence or map.
    @param v A subtree of a live indexed document.
    @param out Destination kept disjoint from the document and its bytes.
    @par Exceptions
    Throws `boost::system::system_error` on a reported projection failure.
*/
template <detail::destination T>
void project(views::value_view v, T& out) {
    boost::system::error_code ec;
    adapters::project(v, out, ec);
    if (ec)
        boost::system::throw_exception_from_error(ec, BOOST_CURRENT_LOCATION);
}
#endif
}  // namespace webcpp::bencode::adapters
#endif
