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

#include <system_error>

namespace webcpp::bencode::adapters {
namespace detail {
/** Validate the indexed dictionary and store one complete record. */
template <destination T>
bool project_record(views::value_view v, T& out, code& ec) {
    using R = row<T>;
    using S = schema<R>;
    auto obj = v.try_as_object();
    if (!obj || obj->size() != S::count) {
        ec = errc::conversion_failed;
        return false;
    }
    R r{};
    std::size_t i{};
    for (auto [key, field] : *obj) {
        if (as_text(key) != S::names[i]) {
            ec = errc::conversion_failed;
            return false;
        }
        S::visit(r, i++, [&](auto& member) {
            using M = std::remove_reference_t<decltype(member)>;
            if constexpr (number<M>) {
                auto n = field.template try_to_number<M>();
                if (!n)
                    ec = n.error();
                else
                    member = *n;
            } else {
                if (!field.is_byte_string())
                    ec = errc::type_mismatch;
                else
                    member = as_text(field.payload_bytes());
            }
        });
        if (ec)
            return false;
    }
    return commit(out, std::move(r), ec);
}
}  // namespace detail

/** Project an indexed subtree without reparsing it.

    The document and its input remain stable and disjoint from out. Each
    mapped string is copied and each integer is checked before narrowing.
    Noncanonical input is rejected before clearing a sequence. A failed
    conversion can leave a prefix of complete records in out. Allocator and
    application exceptions propagate. The result borrows no input bytes.
    @tparam T Described record or writable sequence.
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
    detail::start(out);
    if constexpr (detail::sequence<T>) {
        auto items = v.try_as_array();
        if (!items) {
            ec = errc::conversion_failed;
            return;
        }
        if constexpr (requires { out.reserve(items->size()); })
            out.reserve(items->size());
        for (auto item : *items)
            if (!detail::project_record(item, out, ec))
                return;
    } else {
        detail::project_record(v, out, ec);
    }
}

/** Translate a projection failure to a standard error code.
    @tparam T Described record or writable sequence.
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
    @tparam T Described record or writable sequence.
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
