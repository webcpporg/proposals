// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_ADAPTERS_RECORD_HPP
#define WEBCPP_BENCODE_ADAPTERS_RECORD_HPP

#include <webcpp/bencode/config.hpp>

#include <webcpp/bencode/diagnostic.hpp>
#include <webcpp/bencode/types.hpp>

#include <boost/describe.hpp>
#include <boost/mp11.hpp>

#include <array>
#include <concepts>
#include <cstddef>
#include <ranges>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace webcpp::bencode::adapters::detail {
namespace bd = boost::describe;
namespace mp = boost::mp11;
/** Error code shared by typed handlers and projection. */
using code = boost::system::error_code;

/** Public data members explicitly listed by the application. */
template <class R>
using fields = bd::describe_members<R, bd::mod_public>;

/** Compare two field descriptors by the bytes of their names. */
template <class A, class B>
using before = mp::mp_bool<(std::string_view(A::name) < std::string_view(B::name))>;

/** Field descriptors in canonical dictionary order. */
template <class R>
using ordered = mp::mp_sort<fields<R>, before>;

/** Integer field with at most 64 bits. */
template <class T>
concept number = bencode::integer_target<T> && sizeof(T) <= 8;

/** Check that a flat record maps to unique supported fields. */
template <class R>
consteval bool supported() {
    if constexpr (!bd::has_describe_members<R>::value || !bd::has_describe_bases<R>::value ||
                  std::is_union_v<R> || !std::default_initializable<R> ||
                  !std::is_move_assignable_v<R> || !std::is_move_constructible_v<R>) {
        return false;
    } else {
        // Silently omitting described bases or non-public data would lose fields.
        using all = bd::describe_members<R, bd::mod_any_access | bd::mod_any_member>;
        using bases = bd::describe_bases<R, bd::mod_any_access>;
        bool ok =
            mp::mp_empty<bases>::value && mp::mp_size<all>::value == mp::mp_size<fields<R>>::value;
        std::string_view prev;
        mp::mp_for_each<ordered<R>>([&](auto d) {
            using T = std::remove_reference_t<decltype(std::declval<R&>().*d.pointer)>;
            std::string_view name(d.name);
            ok = ok && (number<T> || std::same_as<T, std::string>) && prev < name;
            prev = name;
        });
        return ok && !prev.empty();
    }
}

/** Described record accepted by all typed adapters. */
template <class R>
concept record = supported<R>();

// Unsupported described types cannot fall back to their range interface.
/** Forward range providing stable references to described records. */
template <class T>
concept sequence = !bd::has_describe_members<T>::value && std::ranges::forward_range<T const> &&
                   record<std::ranges::range_value_t<T const>> &&
                   std::same_as<std::ranges::range_reference_t<T const>,
                                std::ranges::range_value_t<T const> const&>;

/** A single record or a sequence of records. */
template <class T>
concept source = record<T> || sequence<T>;

/** Insertion response whose success convention the adapter understands. */
template <class R>
concept insertion_result = std::same_as<R, void> || std::same_as<R, bool> || requires(R&& r) {
    { r.second } -> std::same_as<bool&>;
};

/** Writable record or sequence with a supported append operation. */
template <class T>
concept destination =
    record<T> || (sequence<T> && requires(T& out, std::ranges::range_value_t<T const> r) {
        { out.clear() } -> std::same_as<void>;
        { out.push_back(std::move(r)) } -> insertion_result;
    });

/** Element type of a typed document, including a single record. */
template <source T>
using row = typename decltype([] {
    if constexpr (record<T>)
        return std::type_identity<T>{};
    else
        return std::type_identity<std::ranges::range_value_t<T const>>{};
}())::type;

/** Canonical field order and dispatch shared by the typed adapters. */
template <record R>
struct schema {
    /** Member descriptors in wire order. */
    using members = ordered<R>;
    /** Number of required dictionary entries. */
    static constexpr auto count = mp::mp_size<members>::value;
    /** Required keys in wire order. */
    static constexpr auto names = [] {
        std::array<std::string_view, count> result{};
        std::size_t i{};
        mp::mp_for_each<members>([&](auto d) { result[i++] = d.name; });
        return result;
    }();

    /** Apply a callback to the member at a valid field index. */
    template <class U, class F>
    static decltype(auto) visit(U& r, std::size_t i, F&& f) {
        return mp::mp_with_index<count>(i, [&](auto idx) -> decltype(auto) {
            using D = mp::mp_at<members, decltype(idx)>;
            return f(r.*D::pointer);
        });
    }
};

/** Clear a destination sequence before accepting new records. */
template <destination T>
void start(T& out) {
    if constexpr (sequence<T>)
        out.clear();
}

// A unique index can reject a row. Some bounded sequences silently
// overwrite a prior element instead. Never report either case as success.
/** Store a complete row and report any rejected insertion. */
template <destination T>
bool commit(T& out, row<T>&& v, code& ec) {
    if constexpr (record<T>) {
        out = std::move(v);
    } else {
        if constexpr (requires {
                          { out.full() } -> std::same_as<bool>;
                      }) {
            if (out.full()) {
                ec = errc::sink_error;
                return false;
            }
        }
        auto const append = [&]() -> bool {
            using response = decltype(out.push_back(std::move(v)));
            if constexpr (std::is_void_v<response>) {
                out.push_back(std::move(v));
                return true;
            } else if constexpr (std::same_as<response, bool>) {
                return out.push_back(std::move(v));
            } else {
                return out.push_back(std::move(v)).second;
            }
        };
        if constexpr (std::ranges::sized_range<T const>) {
            auto const before = std::ranges::size(std::as_const(out));
            if (append() && std::ranges::size(std::as_const(out)) > before)
                return true;
        } else if (append()) {
            return true;
        }
        ec = errc::sink_error;
        return false;
    }
    return true;
}
}  // namespace webcpp::bencode::adapters::detail
#endif
