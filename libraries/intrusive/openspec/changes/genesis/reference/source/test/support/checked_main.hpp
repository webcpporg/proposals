// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_TEST_CHECKED_MAIN_HPP
#define WEBCPP_TEST_CHECKED_MAIN_HPP

#include <webcpp/intrusive/config.hpp>

#include <boost/core/lightweight_test.hpp>
#include <exception>

namespace webcpp::test {
// Keep the same assertions in both builds. An exception escaping an individual
// case is an additional failure even if all preceding checks succeeded.
template <class Tests>
int checked_main(Tests run_tests) {
#ifdef WEBCPP_HAS_EXCEPTIONS
    try {
        run_tests();
    } catch (std::exception const& failure) {
        BOOST_ERROR(failure.what());
    } catch (...) {
        BOOST_ERROR("unexpected non-standard exception in test");
    }
#else
    run_tests();
#endif
    return boost::report_errors();
}
}  // namespace webcpp::test

#endif
