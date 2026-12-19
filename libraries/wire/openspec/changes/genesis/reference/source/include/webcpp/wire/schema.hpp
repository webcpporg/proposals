// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_WIRE_SCHEMA_HPP
#define WEBCPP_WIRE_SCHEMA_HPP

#include <webcpp/wire/config.hpp>

#include <webcpp/wire/names.hpp>
#include <webcpp/wire/shape.hpp>

#include <boost/describe.hpp>
#include <boost/mp11.hpp>

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <string_view>
#include <type_traits>

namespace webcpp::wire {

/** Public data members of a described record in declaration order. */
template <class T>
using public_members = boost::describe::describe_members<T, boost::describe::mod_public>;

/** The compile-time key layout of one described record under one binding.

    Field discovery, name resolution, collision detection and every
    supported key order are computed once. A run-time profile selects one
    of the precomputed permutations, so no traversal sorts record keys.
    @tparam T Described record.
    @tparam Binding Format binding supplying optional `override_name<Member>`.
*/
template <described T, class Binding>
struct record_schema {
    /** Member descriptors in declaration order. */
    using members = public_members<T>;

    /** Number of described public members. */
    static constexpr std::size_t count = boost::mp11::mp_size<members>::value;

    /** Index returned by find for an unknown key. */
    static constexpr std::size_t npos = count;

    /** Resolved keys in declaration order. */
    static constexpr std::array<std::string_view, count> declared = [] {
        std::array<std::string_view, count> result{};
        std::size_t i{};
        boost::mp11::mp_for_each<members>(
            [&](auto d) { result[i++] = resolved_name<Binding, decltype(d)>; });
        return result;
    }();

private:
    static constexpr std::array<std::size_t, count> sorted(key_order order) {
        std::array<std::size_t, count> p{};
        for (std::size_t i = 0; i < count; ++i)
            p[i] = i;
        // A stable insertion sort: std::stable_sort is not constexpr before C++26.
        for (std::size_t i = 1; i < count; ++i) {
            auto const item = p[i];
            auto j = i;
            for (; j > 0 && key_less(order, declared[item], declared[p[j - 1]]); --j)
                p[j] = p[j - 1];
            p[j] = item;
        }
        return p;
    }

    static constexpr std::array<std::array<std::size_t, count>, key_order_count> orders_ = [] {
        std::array<std::array<std::size_t, count>, key_order_count> all{};
        for (std::size_t o = 0; o < key_order_count; ++o)
            all[o] = sorted(static_cast<key_order>(o));
        return all;
    }();

public:
    /** True when no two members resolve to the same key. */
    static constexpr bool unique = [] {
        auto const& p = orders_[static_cast<std::size_t>(key_order::bytewise)];
        for (std::size_t i = 1; i < count; ++i)
            if (declared[p[i - 1]] == declared[p[i]])
                return false;
        return true;
    }();

    /** Declaration indices in wire order for a policy.
        @param order Selected key order.
        @return A permutation of 0..count-1 with static storage duration.
    */
    [[nodiscard]] static constexpr std::array<std::size_t, count> const& permutation(
        key_order order) noexcept {
        return orders_[static_cast<std::size_t>(order)];
    }

    /** Find the declaration index of a key in O(log n) comparisons.
        @param key Exact key bytes.
        @return The member index, or npos.
    */
    [[nodiscard]] static constexpr std::size_t find(std::string_view key) noexcept {
        auto const& p = orders_[static_cast<std::size_t>(key_order::bytewise)];
        std::size_t lo = 0, hi = count;
        while (lo < hi) {
            auto const mid = lo + (hi - lo) / 2;
            auto const c = compare_bytes(declared[p[mid]], key);
            if (c == 0)
                return p[mid];
            if (c < 0)
                lo = mid + 1;
            else
                hi = mid;
        }
        return npos;
    }

    /** Apply a callable to the member at a declaration index.

        Only records with at least one member can be visited; algorithms reach
        no member of an empty record.
        @param record Object holding the member.
        @param index Declaration index below count.
        @param f Callable receiving the member by reference.
    */
    template <class U, class F>
        requires std::same_as<std::remove_cvref_t<U>, T> && (count > 0)
    static decltype(auto) visit(U& record, std::size_t index, F&& f) {
        return boost::mp11::mp_with_index<count>(index, [&](auto i) -> decltype(auto) {
            using D = boost::mp11::mp_at<members, decltype(i)>;
            return f(record.*D::pointer);
        });
    }
};

namespace detail {

template <class B>
consteval bool allows_empty_records() {
    if constexpr (requires { B::allow_empty_records; })
        return B::allow_empty_records;
    else
        return true;
}

template <class B, class T>
consteval bool is_leaf() {
    return B::template leaf<T>;
}

template <class B, class K>
consteval bool is_map_key() {
    if constexpr (requires { B::template map_key<K>; })
        return B::template map_key<K>;
    else
        return false;
}

}  // namespace detail

/** Check that a finite application schema maps to a format.

    Leaves are whatever the binding admits. A described record never falls
    back to its range interface. Records need public members only, no
    described bases, no unions and unique resolved keys. Maps need keys the
    binding admits. Type cycles are rejected. Input additionally requires
    default construction and the insertion operations it uses.
    @tparam T Candidate type.
    @tparam B Format binding.
    @tparam Read True for input, false for output.
*/
template <class T, class B, bool Read, class Path = boost::mp11::mp_list<>>
consteval bool supported() {
    namespace bd = boost::describe;
    namespace mp = boost::mp11;
    using path = mp::mp_push_back<Path, T>;
    if constexpr (!std::same_as<T, std::remove_cvref_t<T>> || mp::mp_contains<Path, T>::value) {
        return false;
    } else if constexpr (detail::is_leaf<B, T>()) {
        return !Read || (std::default_initializable<T> && std::is_move_assignable_v<T>);
    } else if constexpr (described<T>) {
        // The same rules for output and input, as the Bencode reference had them,
        // so adding Wire never changes which overloads a type selects.
        if constexpr (!bd::has_describe_bases<T>::value || std::is_union_v<T> ||
                      !std::default_initializable<T> || !std::is_move_assignable_v<T> ||
                      !std::is_move_constructible_v<T>) {
            return false;
        } else {
            using all = bd::describe_members<T, bd::mod_any_access | bd::mod_any_member>;
            using bases = bd::describe_bases<T, bd::mod_any_access>;
            using schema = record_schema<T, B>;
            if constexpr (!mp::mp_empty<bases>::value || mp::mp_size<all>::value != schema::count ||
                          !schema::unique ||
                          (schema::count == 0 && !detail::allows_empty_records<B>())) {
                return false;
            } else {
                bool ok = true;
                // Keep cv-qualification: const and volatile members are rejected.
                mp::mp_for_each<public_members<T>>([&](auto d) {
                    using M = std::remove_reference_t<decltype(std::declval<T&>().*d.pointer)>;
                    ok = ok && supported<M, B, Read, path>();
                });
                return ok;
            }
        }
    } else if constexpr (dynamic_map<T>) {
        using K = typename T::key_type;
        using M = typename T::mapped_type;
        if constexpr (!unique_map<T> || !detail::is_map_key<B, K>()) {
            return false;
        } else if constexpr (Read) {
            return std::default_initializable<K> && std::move_constructible<K> &&
                   std::default_initializable<M> && std::move_constructible<M> &&
                   supported<M, B, Read, path>();
        } else {
            return supported<M, B, Read, path>();
        }
    } else if constexpr (sequence_range<T>) {
        using V = std::ranges::range_value_t<T const>;
        if constexpr (Read && !fillable_sequence<T>)
            return false;
        else
            return supported<V, B, Read, path>();
    } else {
        return false;
    }
}

/** A value with a finite, unambiguous output mapping to the binding's format. */
template <class T, class B>
concept source_for = supported<T, B, false>();

/** A value whose entire schema supports checked assignment and insertion. */
template <class T, class B>
concept destination_for = supported<T, B, true>();

/** A described record eligible for a binding. */
template <class T, class B>
concept record_for = described<T> && !detail::is_leaf<B, T>() && source_for<T, B>;

/** A dynamic map eligible for a binding. */
template <class T, class B>
concept map_for = !detail::is_leaf<B, T>() && dynamic_map<T> && source_for<T, B>;

/** A sequence eligible for a binding, distinct from leaves, records and maps. */
template <class T, class B>
concept sequence_for =
    !detail::is_leaf<B, T>() && !dynamic_map<T> && sequence_range<T> && source_for<T, B>;

/** A scalar the binding converts directly. */
template <class T, class B>
concept leaf_for = detail::is_leaf<B, T>();

}  // namespace webcpp::wire

#endif  // WEBCPP_WIRE_SCHEMA_HPP
