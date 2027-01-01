// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Preserve the reverse include order relative to borrowed.cpp.
// clang-format off
#include <webcpp/intrusive.hpp>
#include <webcpp/hash.hpp>
// clang-format on

#include <boost/system/error_code.hpp>

bool same_categories(boost::system::error_category const* structural,
                     boost::system::error_category const* digest) {
    return structural == &webcpp::intrusive::category() && digest == &webcpp::hash::category() &&
           structural != digest;
}
