// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_DETAIL_DOM_ALLOCATE_HPP
#define WEBCPP_BENCODE_DETAIL_DOM_ALLOCATE_HPP

#include <webcpp/bencode/config.hpp>

#include <webcpp/bencode/diagnostic.hpp>

#include <boost/interprocess/exceptions.hpp>  // lint-world: catches allocation errors only.

#include <new>
#include <stdexcept>
#include <utility>

namespace webcpp::bencode::detail {

/** Converts known allocator failures at checked owning operations into diagnostics. */
template <class F>
auto dom_attempt(F&& run) -> decltype(run()) {
#ifndef WEBCPP_BENCODE_NO_EXCEPTIONS
    try {
        return run();
    } catch (std::bad_alloc const&) {
        return fail(errc::allocation_failure, 0, stage::dom);
    } catch (boost::interprocess::bad_alloc const&) {
        return fail(errc::allocation_failure, 0, stage::dom);
    } catch (std::length_error const&) {
        return fail(errc::size_limit_exceeded, 0, stage::dom);
    }
#else
    return run();
#endif
}

}  // namespace webcpp::bencode::detail

#endif  // WEBCPP_BENCODE_DETAIL_DOM_ALLOCATE_HPP
