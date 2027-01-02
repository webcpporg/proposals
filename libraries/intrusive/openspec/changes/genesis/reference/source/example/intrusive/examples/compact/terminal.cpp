// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// tag::terminal-config[]
#include <webcpp/intrusive/compressed_sparse_tree.hpp>

#include <array>
#include <boost/system/result.hpp>
#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace wi = webcpp::intrusive;

namespace {
// Count the total weight below each prefix. The three-bit keys are read low bit first.
struct empty_weight {
    boost::system::result<std::uint32_t> operator()(std::size_t /*height*/) const { return 0u; }
};

struct weight_sum {
    boost::system::result<std::uint32_t> operator()(std::size_t /*height*/, std::uint32_t left,
                                                    std::uint32_t right) const {
        if (left > UINT32_MAX - right) {
            return wi::error::overflow;
        }
        return left + right;
    }
};

using arena = wi::compressed_sparse_aos<std::uint32_t, 3, std::uint16_t>;
using weights =
    wi::basic_compressed_sparse_tree<std::uint32_t, wi::sparse_depth<3>, wi::storage<arena>,
                                     wi::sparse_empty<empty_weight>, wi::sparse_parent<weight_sum>>;
// end::terminal-config[]

// tag::terminal-run[]
int run_example() {
    auto const bound = wi::compressed_storage_size<3, std::uint16_t, wi::terminal_paths>(2);
    std::array<arena::slot_type, 5> slots{};
    std::array<weights::frame_type, weights::workspace_size> work{};
    if (!bound || *bound != slots.size()) {
        return 1;
    }
    arena storage{slots};
    weights totals{storage, {}, {}};
    if (!totals.status() || !totals.insert_or_assign({0}, 3u, work) ||
        !totals.insert_or_assign({4}, 5u, work)) {
        return 2;
    }
    std::printf("%zu keys, %zu retained positions\n", totals.leaf_count(), totals.size());
    auto const third = totals.insert_or_assign({1}, 1u, work);
    if (third.error() != wi::error::insufficient_capacity || totals.root() != 8u) {
        return 3;
    }
    std::puts("Third insertion rejected, total still 8");
    if (!totals.erase({4}, work) || totals.root() != 3u || totals.size() != 1) {
        return 4;
    }
    std::puts("One key, one retained position");
    return 0;
}

// end::terminal-run[]
}  // namespace

int main() {
#ifdef WEBCPP_HAS_EXCEPTIONS
    try {
        return run_example();
    } catch (...) {
        return 5;
    }
#else
    return run_example();
#endif
}
