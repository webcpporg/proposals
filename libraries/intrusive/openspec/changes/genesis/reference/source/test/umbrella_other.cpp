// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <boost/system/error_code.hpp>
#include <webcpp/intrusive.hpp>
#include <webcpp/intrusive/algorithm.hpp>
#include <webcpp/intrusive/geometry.hpp>

// The second translation unit compares the addresses of the same category.
extern boost::system::error_category const* other_category() {
    return &webcpp::intrusive::category();
}
