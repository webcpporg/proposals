// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <boost/core/lightweight_test.hpp>
#include <boost/system/error_code.hpp>
#include <cstddef>
// Include after common customer names. Exercise a repeated include separately
// in the independent translation unit check.
[[maybe_unused]] constexpr int size = 1, capacity = 2, root = 3, distance = 4, graph = 5,
                               source = 6, tree = 7, position = 8, index_id = 9, other = 10,
                               offset = 11, commitment = 12;

#include <webcpp/intrusive.hpp>
#include <webcpp/intrusive/algorithm.hpp>
#include <webcpp/intrusive/geometry.hpp>

#ifdef WEBCPP_HASH_CONFIG_HPP
#error "The structural headers must compile without a digest provider."
#endif

boost::system::error_category const* other_category();

int main() {
    static_assert(webcpp::intrusive::perfect_tree(4).size() == 7);
    BOOST_TEST(&webcpp::intrusive::category() == other_category());
    return boost::report_errors();
}
