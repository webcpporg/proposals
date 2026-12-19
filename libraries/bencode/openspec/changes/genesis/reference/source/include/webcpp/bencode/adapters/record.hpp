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
#include <boost/variant2/variant.hpp>

#include <array>
#include <concepts>
#include <cstddef>
#include <ranges>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace webcpp::bencode::adapters {

/** Override the wire key for one described data member.

    Specialize this variable template in a header before the first use of
    the enclosing type. The default null view selects the Boost.Describe
    name. A non-null view selects its exact bytes, including an empty name.
    Effective keys must be unique within each record. The same key is used
    by incremental input, view projection, serialization and Codecs.
    @tparam Member Pointer to a described public data member.
*/
template <auto Member>
inline constexpr std::string_view field_name{};

namespace detail {
namespace bd = boost::describe;
namespace mp = boost::mp11;
/** Error code shared by typed handlers and projection. */
using code = boost::system::error_code;

/** Public data members explicitly listed by the application. */
template <class R>
using fields = bd::describe_members<R, bd::mod_public>;

/** Resolve a wire name before sorting or checking for collisions. */
template <class D>
inline constexpr std::string_view wire_name =
    field_name<D::pointer>.data() ? field_name<D::pointer> : std::string_view(D::name);

/** std::char_traits<char> compares characters as unsigned bytes. */
template <class A, class B>
using before = mp::mp_bool<(wire_name<A> < wire_name<B>)>;

/** Field descriptors in canonical dictionary order. */
template <class R>
using ordered = mp::mp_sort<fields<R>, before>;

/** Integer field with at most 64 bits. */
template <class T>
concept number = bencode::integer_target<T> && sizeof(T) <= 8;

/** Insertion response whose success convention the adapter understands. */
template <class R>
concept insertion_result = std::same_as<R, void> || std::same_as<R, bool> || requires(R&& r) {
    { r.second } -> std::same_as<bool&>;
};

/** Read-only traversal must expose stable elements, including map entries. */
template <class T>
concept stable_range =
    std::ranges::forward_range<T const> && std::same_as<std::ranges::range_reference_t<T const>,
                                                        std::ranges::range_value_t<T const> const&>;

/** A map must expose both parts by reference and report key collisions. */
template <class T>
concept unique_map =
    stable_range<T> && std::same_as<typename T::key_type, std::string> &&
    requires(T& out, std::ranges::range_reference_t<T const> entry, typename T::mapped_type value) {
        { entry.first } -> std::same_as<std::string const&>;
        { entry.second } -> std::same_as<typename T::mapped_type const&>;
        { out.clear() } -> std::same_as<void>;
        { out.emplace(std::string{}, std::move(value)).second } -> std::convertible_to<bool>;
    };

/** Check a finite schema. A described type never falls back to its range interface. */
template <class T, bool Read, class Path = mp::mp_list<>>
consteval bool supported() {
    using path = mp::mp_push_back<Path, T>;
    if constexpr (!std::same_as<T, std::remove_cvref_t<T>> || mp::mp_contains<Path, T>::value) {
        return false;
    } else if constexpr (number<T> || std::same_as<T, std::string>) {
        return true;
    } else if constexpr (bd::has_describe_members<T>::value) {
        if constexpr (!bd::has_describe_bases<T>::value || std::is_union_v<T> ||
                      !std::default_initializable<T> || !std::is_move_assignable_v<T> ||
                      !std::is_move_constructible_v<T>) {
            return false;
        } else {
            using all = bd::describe_members<T, bd::mod_any_access | bd::mod_any_member>;
            using bases = bd::describe_bases<T, bd::mod_any_access>;
            if constexpr (!mp::mp_empty<bases>::value || mp::mp_empty<fields<T>>::value ||
                          mp::mp_size<all>::value != mp::mp_size<fields<T>>::value)
                return false;
            bool ok = true;
            std::string_view previous;
            mp::mp_for_each<ordered<T>>([&](auto d) {
                using M = std::remove_reference_t<decltype(std::declval<T&>().*d.pointer)>;
                constexpr auto name = wire_name<decltype(d)>;
                ok = ok && (!previous.data() || previous < name) && supported<M, Read, path>();
                previous = name;
            });
            return ok;
        }
    } else if constexpr (requires { typename T::mapped_type; }) {
        if constexpr (unique_map<T>) {
            using M = typename T::mapped_type;
            return (!Read || (std::default_initializable<M> && std::move_constructible<M>)) &&
                   supported<M, Read, path>();
        }
        return false;
    } else if constexpr (stable_range<T>) {
        using V = std::ranges::range_value_t<T const>;
        if constexpr (Read && !(std::default_initializable<V> && std::move_constructible<V> &&
                                requires(T& out, V value) {
                                    { out.clear() } -> std::same_as<void>;
                                    { out.push_back(std::move(value)) } -> insertion_result;
                                }))
            return false;
        return supported<V, Read, path>();
    }
    return false;
}

/** Value with a finite, unambiguous mapping to Bencode. */
template <class T>
concept source = supported<T, false>();

/** Value whose entire schema supports checked assignment and insertion. */
template <class T>
concept destination = supported<T, true>();

/** Statically described dictionary. */
template <class T>
concept record = bd::has_describe_members<T>::value && source<T>;

/** Dictionary whose keys come from the input or application. */
template <class T>
concept mapping = !bd::has_describe_members<T>::value && unique_map<T> && source<T>;

/** A sequence is distinct from byte strings and both dictionary forms. */
template <class T>
concept sequence = !std::same_as<T, std::string> && !bd::has_describe_members<T>::value &&
                   !requires { typename T::mapped_type; } && stable_range<T> && source<T>;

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
        mp::mp_for_each<members>([&](auto d) { result[i++] = wire_name<decltype(d)>; });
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

/** Hold state only for the active member of an input or output record. */
template <record T, template <class> class State>
class field_state {
    template <class D>
    using state = State<std::remove_cvref_t<decltype(std::declval<T&>().*D::pointer)>>;
    using types = mp::mp_unique<mp::mp_transform<state, fields<T>>>;
    using alternatives = mp::mp_push_front<types, boost::variant2::monostate>;
    mp::mp_rename<alternatives, boost::variant2::variant> active_;

public:
    /** Start or resume work on the current field. */
    template <class M>
    State<M>& get() {
        if (auto* current = boost::variant2::get_if<State<M>>(&active_))
            return *current;
        return active_.template emplace<State<M>>();
    }

    /** Release transient state before moving to the next field. */
    void finish() { active_.template emplace<0>(); }
};

/** Prepare a root collection. Records and scalars are staged until complete. */
template <destination T>
void start(T& out) {
    if constexpr (sequence<T> || mapping<T>)
        out.clear();
}

/** Insert one complete map entry without silently replacing an equivalent key. */
template <mapping T>
bool insert_entry(T& out, std::string key, typename T::mapped_type&& value, code& ec) {
    if (out.emplace(std::move(key), std::move(value)).second)
        return true;
    ec = errc::sink_error;
    return false;
}

// A unique index can reject a row. Some bounded sequences silently
// overwrite a prior element instead. Never report either case as success.
/** Store a complete row and report any rejected insertion. */
template <destination T, class V>
bool commit(T& out, V&& v, code& ec) {
    if constexpr (!sequence<T>) {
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
}  // namespace detail
}  // namespace webcpp::bencode::adapters
#endif
