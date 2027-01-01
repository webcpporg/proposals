// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <boost/core/lightweight_test.hpp>
#include <webcpp/intrusive/config.hpp>
#if !defined(WEBCPP_HAS_EXCEPTIONS) && !defined(WEBCPP_INTRUSIVE_NO_EXCEPTIONS)
#error Missing project setting
#endif
int main() {
    return boost::report_errors();
}
