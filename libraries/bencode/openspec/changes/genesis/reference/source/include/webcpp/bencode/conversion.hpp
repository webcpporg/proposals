// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_CONVERSION_HPP
#define WEBCPP_BENCODE_CONVERSION_HPP
#include <webcpp/bencode/config.hpp>

#include <webcpp/bencode/adapters/stl.hpp>
#include <webcpp/bencode/value.hpp>
#include <webcpp/bencode/value_traits.hpp>

#include <boost/interprocess/exceptions.hpp>  // lint-world: catches allocation errors only.

#include <new>
#include <stdexcept>

namespace webcpp::bencode {
namespace detail {
/** Translate recognized allocation and capacity failures at the public boundary. */
template <class Operation>
auto convert_checked(Operation&& operation) -> decltype(operation()) {
#ifndef WEBCPP_BENCODE_NO_EXCEPTIONS
    try {
#endif
        return operation();
#ifndef WEBCPP_BENCODE_NO_EXCEPTIONS
    } catch (std::bad_alloc const&) {
        return fail(errc::allocation_failure, 0, stage::convert);
    } catch (boost::interprocess::bad_alloc const&) {
        return fail(errc::allocation_failure, 0, stage::convert);
    } catch (std::length_error const&) {
        return fail(errc::size_limit_exceeded, 0, stage::convert);
    }
#endif
}
}  // namespace detail

/** Creates an owning DOM with the same context for nested adaptations.
 @tparam T Application type to convert.
 @tparam Context Policy supplying storage and mapping rules.
 @param input A supported scalar, container or explicitly adapted application value.
 @param context Storage and application policy used for this call.
 @return One independent value or the first conversion diagnostic.
*/
template <class T, class Context = conversion_context>
    requires value_convertible<T, Context>
[[nodiscard]] result<detail::context_value<Context>> value_from(T const& input,
                                                                Context const& context = {}) {
    return detail::convert_checked([&] { return value_traits<T>::from(input, context); });
}

/** Extracts one application object, checking signedness, range and shape.
 @tparam T The exact target type.
 @tparam A Source tree allocator.
 @tparam Context Policy shared with nested readers.
 @param input The source. Keep its storage alive and unchanged for borrowed outputs.
 @param context User-supplied mapping policy passed to all nested adapters.
 @return A converted value or the first conversion diagnostic.
*/
template <class T, class A, class Context = conversion_context>
    requires value_readable<T, basic_value<A>, Context>
[[nodiscard]] result<T> value_to(basic_value<A> const& input, Context const& context = {}) {
    return detail::convert_checked([&] { return value_traits<T>::read(input, context); });
}

/** Prevent a borrowed result from outliving a temporary DOM.
 @tparam T Target retaining storage from the input.
 @tparam A Temporary tree allocator.
 @tparam Context Mapping policy of the refused operation.
*/
template <class T, class A, class Context = conversion_context>
    requires borrows_value<T>
result<T> value_to(basic_value<A> const&&, Context const& = {}) = delete;

}  // namespace webcpp::bencode
#endif  // WEBCPP_BENCODE_CONVERSION_HPP
