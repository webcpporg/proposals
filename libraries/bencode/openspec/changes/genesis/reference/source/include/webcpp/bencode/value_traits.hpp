// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_VALUE_TRAITS_HPP
#define WEBCPP_BENCODE_VALUE_TRAITS_HPP
#include <webcpp/bencode/config.hpp>

#include <webcpp/bencode/diagnostic.hpp>

#include <concepts>
#include <type_traits>

namespace webcpp::bencode {

/** Storage for construction of an independent DOM.

 The resource must outlive the result.
 @tparam Allocator Byte allocator propagated to keys, payloads and nested values.
*/
template <class Allocator>
struct basic_conversion_context {
    /** The allocator for this conversion. */
    Allocator allocator{};
};

/** Default context for value adaptation. */
using conversion_context = basic_conversion_context<default_allocator>;

/** Specialize for an application type to choose its representation.

 Supply one or more independent operations. Use from(object, context) to create a DOM,
 read(value, context) to recover an object, or write(encoder, object, context) to emit one
 complete value directly. Each returns a bencode result. A direct writer leaves finish()
 to its caller and must give identical output on every pass. If the object borrows any
 input storage, declare static constexpr bool borrows = true. The caller must then keep
 the source alive and unchanged. An unspecified lifetime means all decoded fields own
 their data. No blanket representation exists for optional, variant, bool or double.
 @tparam T Application type without cv or reference qualifiers.
*/
template <class T>
struct value_traits;

/** Whether T retains references to a decoded value or any of its children.
 @tparam T Decoded application type.
*/
template <class T>
inline constexpr bool borrows_value = [] {
    if constexpr (requires { value_traits<T>::borrows; })
        return value_traits<T>::borrows;
    return false;
}();

/** A direct writer can submit one value to this encoder with the specified context.
 @tparam T Application value to write.
 @tparam Encoder Checked destination for one root.
 @tparam Context Mapping policy for this writer.
*/
template <class T, class Encoder, class Context = conversion_context>
concept value_writable = requires(Encoder& out, T const& v, Context const& c) {
    { value_traits<T>::write(out, v, c) } -> std::same_as<result<void>>;
};

/** A reader translates a single checked value with no implicit coercion.
 @tparam T Decoded application type.
 @tparam Reader Source accepted by the adaptation.
 @tparam Context Mapping policy for this reader.
*/
template <class T, class Reader, class Context = conversion_context>
concept value_readable = requires(Reader const& in, Context const& c) {
    { value_traits<T>::read(in, c) } -> std::same_as<result<T>>;
};

}  // namespace webcpp::bencode
#endif  // WEBCPP_BENCODE_VALUE_TRAITS_HPP
