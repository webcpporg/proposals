// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <array>
#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>
#include <cstddef>
#include <cstdint>
#include <webcpp/intrusive/compressed_sparse_tree.hpp>

namespace {
namespace wi = webcpp::intrusive;
using boost::system::result;

struct observe_height {
    result<unsigned> operator()(std::size_t&& height) const {
        return static_cast<unsigned>(height);
    }

    result<unsigned> operator()(std::size_t& /*height*/) const { return wi::error::stale; }
};

struct add_values {
    result<unsigned> operator()(std::size_t, unsigned left, unsigned right) const {
        return left + right;
    }
};
}  // namespace

int main() {
    using store = wi::compressed_sparse_aos<unsigned, 8, std::uint16_t>;
    using tree = wi::basic_compressed_sparse_tree<unsigned, wi::storage<store>, wi::sparse_depth<8>,
                                                  wi::sparse_empty<observe_height>,
                                                  wi::sparse_parent<add_values>>;
    std::array<store::slot_type, 2> slots{};
    store arena{slots, {}};
    tree bound_tree{arena, {}, {}};
    BOOST_TEST(bound_tree.root() == 8u);
    return boost::report_errors();
}
