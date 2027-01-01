// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include "shared_contracts.hpp"
#include "shared_models.hpp"

#include <array>
#include <boost/core/lightweight_test.hpp>
#include <cstddef>
#include <cstdio>
#include <utility>

namespace {
namespace shared = webcpp::test::shared;

template <class Model>
void exercise() {
    std::array<unsigned, 9> invocations{};
    auto watch = [&](std::size_t id, auto check) {
        return [&, id, check](auto&&... args) {
            if (!BOOST_TEST(id > 0 && id <= invocations.size()))
                return;
            ++invocations[id - 1];
            check(std::forward<decltype(args)>(args)...);
        };
    };
    Model::with_dense(watch(1, shared::dense_contract{}));
    Model::with_sparse(watch(2, shared::sparse_contract{}));
    Model::with_frontier(watch(3, shared::partition_contract{}));
    Model::with_cache(watch(4, shared::cache_contract{}));
    Model::with_proof(watch(5, shared::proof_contract{}));
    Model::with_forest(watch(6, shared::snapshot_contract{}));
    Model::with_positions(watch(7, shared::fold_contract{}));
    Model::with_frontier(watch(8, shared::trace_contract{}));
    Model::with_frontier(watch(9, shared::failure_contract{}));
    for (auto count : invocations)
        BOOST_TEST_EQ(count, 1u);
}
}  // namespace

int main() {
    exercise<shared::rows>();
    exercise<shared::columns>();
    auto const status = boost::report_errors();
    if (!status) {
        for (unsigned id = 1; id <= 9; ++id)
            std::printf("PASS SHR-%03u\n", id);
    }
    return status;
}
