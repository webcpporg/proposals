// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// tag::compact-config[]
#include <intrusive/examples/mssmt/tree.hpp>
#include <webcpp/intrusive/compressed_sparse_tree.hpp>

#include <array>
#include <cstdint>
#include <cstdio>

namespace wi = webcpp::intrusive;
namespace ms = wi::examples::mssmt;

using arena_type = wi::compressed_sparse_aos<ms::sum, 256, std::uint16_t>;
using retained = wi::compressed_commitments<wi::patricia_paths, wi::checkpoint_interval<16>>;
using wallet =
    wi::basic_compressed_sparse_tree<ms::sum, wi::materialization<retained>,
                                     wi::storage<arena_type>, wi::sparse_empty<ms::zero_table>,
                                     wi::sparse_parent<ms::branch>>;
// end::compact-config[]

namespace {
// tag::compact-run[]
int run_example() {
    ms::empty_chain empty_values{};
    if (!ms::fill(empty_values)) {
        return 1;
    }
    std::array<arena_type::slot_type, 3> records{};
    std::array<wi::compressed_checkpoint<ms::sum>, 30> checkpoints{};
    std::array<wallet::frame_type, wallet::workspace_size> scratch{};
    arena_type storage{records, checkpoints};
    ms::zero_table const empty_at{&empty_values};
    ms::branch const combine{.values = &empty_values, .version_one = false};
    wallet assets{storage, empty_at, combine};
    auto left = ms::leaf("left", 3);
    auto right = ms::leaf("right", 5);
    if (!assets.status() || !left || !right ||
        !assets.insert_or_assign(ms::key{}, *left, scratch) ||
        !assets.insert_or_assign(ms::key{1}, *right, scratch)) {
        return 2;
    }
    auto root = assets.root();
    if (!root || root->total != 8) {
        return 3;
    }
    std::printf("%zu assets, %zu positions, %zu checkpoints\n", assets.leaf_count(), assets.size(),
                assets.checkpoint_count());

    ms::key const missing{2};
    ms::proof path{};
    auto found = assets.prove(missing, path);
    if (!found || *found) {
        return 4;
    }
    auto verified = wi::verify_sparse_absence<256>(*root, missing, path, wi::lsb_path<256>{},
                                                   empty_at, combine);
    if (!verified || !*verified) {
        return 5;
    }
    std::printf("Absence verified with %zu siblings\n", path.size());
    return 0;
}

// end::compact-run[]
}  // namespace

int main() {
#ifdef WEBCPP_HAS_EXCEPTIONS
    try {
        return run_example();
    } catch (...) {
        return 6;
    }
#else
    return run_example();
#endif
}
