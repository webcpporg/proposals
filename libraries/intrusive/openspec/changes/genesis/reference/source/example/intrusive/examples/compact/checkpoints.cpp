// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// tag::checkpoints-count[]
#include <webcpp/intrusive/compressed_sparse_tree.hpp>

#include <array>
#include <boost/system/result.hpp>
#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace wi = webcpp::intrusive;

namespace {
template <class Cache, std::size_t Count>
bool measure(std::size_t expected) {
    std::size_t calls = 0;
    auto const empty_at = [](std::size_t /*height*/) -> boost::system::result<std::uint32_t> {
        return 0u;
    };
    auto const parent = [&calls](std::size_t /*height*/, std::uint32_t left,
                                 std::uint32_t right) -> boost::system::result<std::uint32_t> {
        ++calls;
        return left | right;
    };
    using policy = wi::compressed_commitments<wi::patricia_paths, Cache>;
    using model = wi::basic_compressed_sparse_tree<
        std::uint32_t, wi::sparse_depth<8>, wi::materialization<policy>,
        wi::sparse_empty<decltype(empty_at)>, wi::sparse_parent<decltype(parent)>>;
    using arena = model::storage_type;
    std::array<typename arena::slot_type, 1> slots{};
    std::array<wi::compressed_checkpoint<std::uint32_t>, Count> saved{};
    std::array<typename model::frame_type, model::workspace_size> work{};
    arena storage{slots, saved};
    model tree{storage, empty_at, parent};
    if (!tree.status() || !tree.insert_or_assign({0}, 1u, work)) {
        return false;
    }

    calls = 0;
    std::array<std::uint32_t, 8> siblings{};
    auto const found = tree.prove({1}, siblings);
    if (!found || *found || siblings.back() != 1u || calls != expected) {
        return false;
    }
    std::printf("checkpoints=%zu, calls=%zu\n", tree.checkpoint_count(), calls);
    return true;
}

int run_example() {
    return measure<wi::no_checkpoints, 0>(7) && measure<wi::checkpoint_interval<2>, 3>(1) ? 0 : 1;
}

// end::checkpoints-count[]
}  // namespace

int main() {
#ifdef WEBCPP_HAS_EXCEPTIONS
    try {
        return run_example();
    } catch (...) {
        return 2;
    }
#else
    return run_example();
#endif
}
