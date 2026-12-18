// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_ADAPTERS_STL_HPP
#define WEBCPP_BENCODE_ADAPTERS_STL_HPP
#include <webcpp/bencode/config.hpp>

#include <webcpp/bencode/detail/dom_decimal.hpp>
#include <webcpp/bencode/value.hpp>
#include <webcpp/bencode/value_traits.hpp>

#include <boost/container/vector.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

namespace webcpp::bencode {
namespace detail {
/** Select the context allocator or the default byte allocator. */
template <class C>
auto conversion_allocator(C const& c) {
    if constexpr (requires { c.allocator; }) {
        return c.allocator;
    } else {
        return default_allocator{};
    }
}

/** Allocator type selected by a conversion policy. */
template <class C>
using context_allocator = decltype(conversion_allocator(std::declval<C const&>()));

/** DOM type constructed by a conversion policy. */
template <class C>
using context_value = basic_value<context_allocator<C>>;

/** Report a mapping failure without attaching any input bytes. */
inline diagnostic conversion_error(errc code = errc::type_mismatch) {
    return fail(code, 0, stage::convert);
}

/** Construct a target with the context allocator when supported. */
template <class T, class C>
T make_target(C const& c) {
    if constexpr (requires { typename T::allocator_type; } &&
                  std::constructible_from<T, context_allocator<C>>) {
        return T(conversion_allocator(c));
    } else {
        return T{};
    }
}
}  // namespace detail

/** Conversion to an owning value with a context-selected byte allocator.
 @tparam T Source type with an owning adaptation.
 @tparam Context Policy selecting storage and field mappings.
*/
template <class T, class Context = conversion_context>
concept value_convertible = requires(T const& v, Context const& c) {
    { value_traits<T>::from(v, c) } -> std::same_as<result<detail::context_value<Context>>>;
};

/** A DOM is copied into the selected resource.
 @tparam A Byte allocator of the owning tree.
*/
template <class A>
struct value_traits<basic_value<A>> {
    /** Preserve the complete tree when copying between resources of the same type.
     @tparam C Conversion policy shared with nested adaptations.
     @param v Source tree to copy.
     @param c Context selecting the allocator for the copy.
     @return A tree owned by the selected resource.
    */
    template <class C>
        requires std::same_as<detail::context_allocator<C>, A>
    static result<basic_value<A>> from(basic_value<A> const& v, C const& c) {
        return basic_value<A>(v, detail::conversion_allocator(c));
    }

    /** Return an independent value.
     @tparam C Conversion policy shared with nested adaptations.
     @param v Source tree to copy.
     @param c Context supplying a compatible allocator when available.
     @return An owning copy independent of the source tree.
    */
    template <class C>
    static result<basic_value<A>> read(basic_value<A> const& v, C const& c) {
        if constexpr (std::same_as<detail::context_allocator<C>, A>) {
            return basic_value<A>(v, detail::conversion_allocator(c));
        }
        return basic_value<A>(v);
    }
};

/** Unambiguous integral types use the exact decimal representation.

 `T` is the source or destination integer type.
*/
template <detail::dom_integer_type T>
struct value_traits<T> {
    /** Format a decimal without passing through floating point.
     @tparam C Conversion policy shared with nested adaptations.
     @param n Signed or unsigned value to represent.
     @param c Context selecting storage for the decimal.
     @return An owning integer with the exact value of n.
    */
    template <class C>
    static result<detail::context_value<C>> from(T n, C const& c) {
        return detail::context_value<C>(n, detail::conversion_allocator(c));
    }

    /** Check the destination range before conversion.
     @tparam A Byte allocator of the owning tree.
     @tparam C Conversion policy shared with nested adaptations.
     @param v Tree to read as an integer.
     @return The exact integer or a type or range error.
    */
    template <class A, class C>
    static result<T> read(basic_value<A> const& v, C const&) {
        auto number = v.if_integer();
        if (!number)
            return detail::conversion_error();
        return number->template to<T>();
    }

    /** Emit an integer directly through the checked encoder.
     @tparam Encoder Destination accepting the integral value.
     @tparam C Conversion policy shared with nested adaptations.
     @param out Encoder receiving the integer.
     @param n Value to emit.
     @return The result of writing the integer to the encoder.
    */
    template <class Encoder, class C>
        requires requires(Encoder& out, T n) {
            { out.integer(n) } -> std::same_as<result<void>>;
        }
    static result<void> write(Encoder& out, T n, C const&) {
        return out.integer(n);
    }
};

namespace detail {
/** An element interpreted as a raw byte in a contiguous sequence. */
template <class T>
concept octet = std::same_as<T, std::byte> || std::same_as<T, unsigned char>;

/** Recognize destinations that require borrowed span storage. */
template <class T>
struct span_output : std::false_type {};

/** Recognize spans of both static and dynamic extent. */
template <class E, std::size_t N>
struct span_output<std::span<E, N>> : std::true_type {};

/** Map a counted contiguous sequence to one binary string. */
template <class T>
struct binary_mapping {
    /** Whether the decoded sequence retains a pointer into its source. */
    static constexpr bool borrows = std::same_as<T, std::string_view> || span_output<T>::value;

    /** Borrow every octet of the input, including embedded zeros. */
    static bytes_view data(T const& x) { return std::as_bytes(std::span(x.data(), x.size())); }

    /** Copy the payload into an allocator-aware byte string. */
    template <class C>
    static result<context_value<C>> from(T const& x, C const& c) {
        return context_value<C>(
            basic_byte_string<context_allocator<C>>(data(x), conversion_allocator(c)));
    }

    /** Pass a single counted byte sequence to the encoder. */
    template <class Encoder, class C>
        requires requires(Encoder& out, bytes_view bytes) {
            { out.bytes(bytes) } -> std::same_as<result<void>>;
        }
    static result<void> write(Encoder& out, T const& x, C const&) {
        return out.bytes(data(x));
    }

    /** Check any fixed extent before copying or borrowing a payload. */
    template <class C>
    static result<T> extract(bytes_view b, C const& c)
        requires(!span_output<T>::value || std::is_const_v<typename T::element_type>)
    {
        if constexpr (std::same_as<T, std::string_view>) {
            return as_text(b);
        } else if constexpr (span_output<T>::value) {
            if constexpr (T::extent != std::dynamic_extent) {
                if (T::extent != b.size())
                    return conversion_error(errc::invalid_length);
            }
            using element = typename T::element_type;
            return T(reinterpret_cast<element*>(b.data()), b.size());
        } else {
            auto dest = make_target<T>(c);
            if constexpr (requires { dest.resize(b.size()); }) {
                dest.resize(b.size());
            } else {
                if (dest.size() != b.size())
                    return conversion_error(errc::invalid_length);
            }
            if (!b.empty()) {
                std::ranges::copy(
                    b, std::as_writable_bytes(std::span(dest.data(), dest.size())).begin());
            }
            return dest;
        }
    }

    /** Extract the payload after checking its wire kind. */
    template <class A, class C>
        requires requires(bytes_view bytes, C const& c) { extract(bytes, c); }
    static result<T> read(basic_value<A> const& v, C const& c) {
        auto payload = v.if_byte_string();
        if (!payload)
            return conversion_error();
        return extract(payload->view(), c);
    }
};
}  // namespace detail

/** Counted narrow strings preserve embedded NULs and arbitrary octets.

 `Traits` supplies the character operations and `A` allocates the string storage.
*/
template <class Traits, class A>
struct value_traits<std::basic_string<char, Traits, A>>
    : detail::binary_mapping<std::basic_string<char, Traits, A>> {};

/** String views borrow the payload of an existing lvalue DOM. */
template <>
struct value_traits<std::string_view> : detail::binary_mapping<std::string_view> {};

/** Only a final terminator is omitted from a narrow character array.

 `N` counts the input elements including any final terminator.
*/
template <std::size_t N>
struct value_traits<char[N]> {
    /** Copy a counted character array, including interior zero bytes.
     @tparam C Conversion policy shared with nested adaptations.
     @param s Array whose last byte is omitted only if it is zero.
     @param c Context selecting storage for the copy.
     @return An owned byte string or a conversion diagnostic.
    */
    template <class C>
    static result<detail::context_value<C>> from(char const (&s)[N], C const& c) {
        return value_traits<std::string_view>::from({s, N - (s[N - 1] == '\0')}, c);
    }
};

/** An octet span accepts binary input and permits read-only extraction.

 `T` is the possibly const octet type. `N` gives the count or dynamic extent sentinel.
*/
template <class T, std::size_t N>
    requires detail::octet<std::remove_const_t<T>>
struct value_traits<std::span<T, N>> : detail::binary_mapping<std::span<T, N>> {};

namespace detail {
/** Map a homogeneous sequence to an ordered Bencode array. */
template <class T, class E>
struct array_mapping {
    /** Whether each element can retain input storage. */
    static constexpr bool borrows = borrows_value<E>;

    /** Convert elements in order and stop at the first failure. */
    template <class C>
        requires value_convertible<E, C>
    static result<context_value<C>> from(T const& x, C const& c) {
        basic_array<context_allocator<C>> array(conversion_allocator(c));
        auto space = array.reserve(x.size());
        if (!space)
            return space.error();
        for (auto const& elem : x) {
            auto item = value_traits<E>::from(elem, c);
            if (!item)
                return item.error();
            auto inserted = array.push_back(std::move(*item));
            if (!inserted)
                return inserted.error();
        }
        return context_value<C>(std::move(array));
    }

    /** Verify the array size for fixed targets and decode each element. */
    template <class A, class C>
        requires value_readable<E, basic_value<A>, C> && (requires(T& t) {
                     t.reserve(0);
                 } || (std::default_initializable<E> && std::assignable_from<E&, E>))
    static result<T> read(basic_value<A> const& v, C const& c) {
        auto array = v.if_array();
        if (!array)
            return conversion_error();
        auto dest = make_target<T>(c);
        if constexpr (requires { dest.reserve(0); }) {
            dest.reserve(array->size());
        } else {
            if (dest.size() != array->size())
                return conversion_error(errc::invalid_length);
        }
        std::size_t i = 0;
        for (auto const& elem : *array) {
            auto item = value_traits<E>::read(elem, c);
            if (!item)
                return item.error();
            if constexpr (requires { dest.emplace_back(std::move(*item)); }) {
                dest.emplace_back(std::move(*item));
            } else {
                dest[i++] = std::move(*item);
            }
        }
        return dest;
    }
};

/** Give binary storage precedence over generic array conversion. */
template <class T, class E>
using sequence_mapping = std::conditional_t<octet<E>, binary_mapping<T>, array_mapping<T, E>>;
}  // namespace detail

/** A vector maps to bytes for octets and to an array for other supported elements.

 `E` is the element type and `A` is the vector allocator.
*/
template <class E, class A>
struct value_traits<std::vector<E, A>> : detail::sequence_mapping<std::vector<E, A>, E> {};

/** A fixed array also requires the exact input length.

 `E` is the element type and `N` is the required count.
*/
template <class E, std::size_t N>
struct value_traits<std::array<E, N>> : detail::sequence_mapping<std::array<E, N>, E> {};

namespace detail {
/** Map a heterogeneous tuple or pair to a fixed-length array. */
template <class T, class... Elements>
struct tuple_mapping {
    /** Whether any tuple position borrows from the tree. */
    static constexpr bool borrows = (borrows_value<Elements> || ...);

    /** Append each field in tuple order using its own mapping. */
    template <class C>
        requires(value_convertible<Elements, C> && ...)
    static result<context_value<C>> from(T const& x, C const& c) {
        basic_array<context_allocator<C>> array(conversion_allocator(c));
        auto append = [&]<class E>(E const& elem) -> result<void> {
            auto item = value_traits<E>::from(elem, c);
            if (!item)
                return item.error();
            return array.push_back(std::move(*item));
        };
        result<void> status;
        std::apply([&](auto const&... el) { static_cast<void>(((status = append(el)) && ...)); },
                   x);
        if (!status)
            return status.error();
        return context_value<C>(std::move(array));
    }

    /** Check arity and convert every field before constructing the tuple. */
    template <class A, class C>
        requires(value_readable<Elements, basic_value<A>, C> && ...)
    static result<T> read(basic_value<A> const& v, C const& c) {
        auto array = v.if_array();
        if (!array)
            return conversion_error();
        if (array->size() != sizeof...(Elements))
            return conversion_error(errc::invalid_length);
        std::tuple<std::optional<Elements>...> items;
        auto extract = [&]<std::size_t I>() -> result<void> {
            using element = std::tuple_element_t<I, T>;
            auto item = value_traits<element>::read((*array)[I], c);
            if (!item)
                return item.error();
            std::get<I>(items).emplace(std::move(*item));
            return {};
        };
        return [&]<std::size_t... I>(std::index_sequence<I...>) -> result<T> {
            result<void> status;
            static_cast<void>(((status = extract.template operator()<I>()) && ...));
            if (!status)
                return status.error();
            return T(std::move(*std::get<I>(items))...);
        }(std::index_sequence_for<Elements...>{});
    }
};

/** Adapt ordered and unordered maps using binary object keys. */
template <class T, class Key, class Mapped>
struct map_mapping {
    /** Whether any key or mapped value can borrow source storage. */
    static constexpr bool borrows = borrows_value<Key> || borrows_value<Mapped>;

    /** Append entries in wire order, sorting iterators only when needed. */
    template <class C>
        requires value_convertible<Mapped, C> && requires(Key const& k) {
            { value_traits<Key>::data(k) } -> std::same_as<bytes_view>;
        }
    static result<context_value<C>> from(T const& x, C const& c) {
        auto a = conversion_allocator(c);
        basic_object<context_allocator<C>> dict(a);
        auto space = dict.reserve(x.size());
        if (!space)
            return space.error();
        auto less = [](auto const& left, auto const& right) {
            return byte_less{}(value_traits<Key>::data(left.first),
                               value_traits<Key>::data(right.first));
        };
        auto add = [&](auto const& entry) -> result<void> {
            auto item = value_traits<Mapped>::from(entry.second, c);
            if (!item)
                return item.error();
            return dict.insert(
                basic_byte_string<context_allocator<C>>(value_traits<Key>::data(entry.first), a),
                std::move(*item));
        };
        // Appending to the flat object avoids repeated moves of nested values.
        if (std::is_sorted(x.begin(), x.end(), less)) {
            for (auto const& entry : x) {
                auto stored = add(entry);
                if (!stored)
                    return stored.error();
            }
        } else {
            using iterator = typename T::const_iterator;
            using alloc = typename std::allocator_traits<
                context_allocator<C>>::template rebind_alloc<iterator>;
            boost::container::vector<iterator, alloc> order{alloc(a)};
            order.reserve(x.size());
            for (auto it = x.begin(); it != x.end(); ++it)
                order.push_back(it);
            std::sort(order.begin(), order.end(),
                      [&](iterator i, iterator j) { return less(*i, *j); });
            for (auto it : order) {
                auto stored = add(*it);
                if (!stored)
                    return stored.error();
            }
        }
        return context_value<C>(std::move(dict));
    }

    /** Reject any key collision introduced by the destination comparator. */
    template <class A, class C>
        requires value_readable<Mapped, basic_value<A>, C> && requires(bytes_view key, C const& c) {
            { value_traits<Key>::extract(key, c) } -> std::same_as<result<Key>>;
        }
    static result<T> read(basic_value<A> const& v, C const& c) {
        auto dict = v.if_object();
        if (!dict)
            return conversion_error();
        auto dest = make_target<T>(c);
        for (auto const& [key, mapped] : *dict) {
            auto k = value_traits<Key>::extract(key.view(), c);
            if (!k)
                return k.error();
            auto item = value_traits<Mapped>::read(mapped, c);
            if (!item)
                return item.error();
            auto pair = dest.emplace(std::move(*k), std::move(*item));
            if (!pair.second)
                return conversion_error(errc::duplicate_dictionary_key);
        }
        return dest;
    }
};
}  // namespace detail

/** Tuple positions determine array order and arity.

 `Elements` arrays the application field types in order.
*/
template <class... Elements>
struct value_traits<std::tuple<Elements...>>
    : detail::tuple_mapping<std::tuple<Elements...>, Elements...> {};

/** A pair is a two-element array even when its first member can be an object key.

 `First` and `Second` identify the two element types in order.
*/
template <class First, class Second>
struct value_traits<std::pair<First, Second>>
    : detail::tuple_mapping<std::pair<First, Second>, First, Second> {};

/** Binary keys must stay distinct under the target comparator.

 `K` and `V` name the key and mapped types. `Compare` orders the keys and `A` allocates nodes.
*/
template <class K, class V, class Compare, class A>
struct value_traits<std::map<K, V, Compare, A>>
    : detail::map_mapping<std::map<K, V, Compare, A>, K, V> {};

/** Object construction enforces canonical order for unordered sources too.

 `K` and `V` name the key and mapped types. `Hash` and `Equal` identify keys. `A` allocates nodes.
*/
template <class K, class V, class Hash, class Equal, class A>
struct value_traits<std::unordered_map<K, V, Hash, Equal, A>>
    : detail::map_mapping<std::unordered_map<K, V, Hash, Equal, A>, K, V> {};

}  // namespace webcpp::bencode
#endif  // WEBCPP_BENCODE_ADAPTERS_STL_HPP
