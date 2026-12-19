// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_WIRE_DESTINATION_HPP
#define WEBCPP_WIRE_DESTINATION_HPP

#include <webcpp/wire/config.hpp>

#include <webcpp/wire/error.hpp>
#include <webcpp/wire/schema.hpp>

#include <boost/system/error_code.hpp>

#include <concepts>
#include <ranges>
#include <type_traits>
#include <utility>

namespace webcpp::wire {

/** Translate a shared condition into the error domain of a binding.

    A binding that declares `static error_code error(errc)` keeps the codes
    its format already documents. Otherwise the webcpp.wire code is used.
    @tparam B Format binding.
    @param code Shared condition.
    @return The code to report.
*/
template <class B>
[[nodiscard]] boost::system::error_code failure(errc code) {
    if constexpr (requires {
                      { B::error(code) } -> std::convertible_to<boost::system::error_code>;
                  }) {
        return B::error(code);
    } else {
        return make_error_code(code);
    }
}

/** Prepare a root collection for input.

    A sequence or map is cleared when the document starts; records and
    scalars are left alone, since they are staged. Entries are committed one
    at a time, so a failure can leave a prefix of complete entries. Use
    staging and swap, or a transaction, when atomicity matters.
    @tparam B Format binding that classifies leaves, sequences and maps.
    @tparam T Destination type.
    @param out Destination owned by the application.
*/
template <class B, class T>
void start(T& out) {
    if constexpr (sequence_for<T, B> || map_for<T, B>) {
        out.clear();
    }
}

/** Insert a complete map entry and report a refused insertion.

    A unique index that already holds an equivalent key refuses the entry.
    The refusal is an error even when the encoded keys differ, because the
    container's equivalence can be coarser than the wire's.
    @tparam B Format binding that selects the error domain.
    @tparam T Destination map type.
    @param out Destination map.
    @param key Decoded key.
    @param value Complete mapped value.
    @param ec Set to the sink_rejected condition on refusal.
    @return True if the entry was inserted.
*/
template <class B, fillable_map T>
bool insert_entry(T& out, typename T::key_type&& key, typename T::mapped_type&& value,
                  boost::system::error_code& ec) {
    if (out.emplace(std::move(key), std::move(value)).second) {
        return true;
    }
    ec = failure<B>(errc::sink_rejected);
    return false;
}

/** Store a complete value: assign a scalar or record, or append to a sequence.

    Some bounded sequences overwrite an element instead of growing. A full
    container, a false or failed insertion response, or an unchanged size is
    reported as sink_rejected, never as success.
    @tparam B Format binding that selects the error domain.
    @tparam T Destination type.
    @tparam V Type of the complete value, assignable to T or appendable to it.
    @param out Destination.
    @param v Complete value.
    @param ec Set on refusal.
    @return True on success.
*/
template <class B, class T, class V>
bool commit(T& out, V&& v, boost::system::error_code& ec) {
    if constexpr (!sequence_for<T, B>) {
        out = std::forward<V>(v);
        return true;
    } else {
        if constexpr (requires {
                          { out.full() } -> std::same_as<bool>;
                      }) {
            if (out.full()) {
                ec = failure<B>(errc::sink_rejected);
                return false;
            }
        }
        auto const append = [&] -> bool {
            using response = decltype(out.push_back(std::forward<V>(v)));
            if constexpr (std::is_void_v<response>) {
                out.push_back(std::forward<V>(v));
                return true;
            } else if constexpr (std::same_as<response, bool>) {
                return out.push_back(std::forward<V>(v));
            } else {
                return static_cast<bool>(out.push_back(std::forward<V>(v)).second);
            }
        };
        if constexpr (std::ranges::sized_range<T const>) {
            auto const before = std::ranges::size(std::as_const(out));
            if (append() && std::ranges::size(std::as_const(out)) > before) {
                return true;
            }
        } else if (append()) {
            return true;
        }
        ec = failure<B>(errc::sink_rejected);
        return false;
    }
}

}  // namespace webcpp::wire

#endif  // WEBCPP_WIRE_DESTINATION_HPP
