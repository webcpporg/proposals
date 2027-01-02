// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/config.hpp>

#include <intrusive/examples/utreexo/forest.hpp>
#include <webcpp/intrusive/algorithm/forest.hpp>
#include <webcpp/intrusive/error.hpp>

#include <boost/system/result.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {
using namespace webcpp::intrusive::examples::utreexo;

// tag::fixture-node[]
// Reconstruct just the nodes requested by these two fixture proofs.
boost::system::result<digest> fixture_node(std::array<digest, 8> const& leaves,
                                           wi::forest_position at) {
    if (at.height == 0 && at.offset < leaves.size()) {
        return leaves[at.offset];
    }
    if (at == wi::forest_position{.height = 1, .offset = 1}) {
        return parent{}(leaves[2], leaves[3]);
    }
    if (at == wi::forest_position{.height = 2, .offset = 1}) {
        auto left = parent{}(leaves[4], leaves[5]);
        auto right = parent{}(leaves[6], leaves[7]);
        if (!left) {
            return left.error();
        }
        if (!right) {
            return right.error();
        }
        return parent{}(*left, *right);
    }
    return wi::error::missing_node;
}

// end::fixture-node[]

bool run() {
    // tag::append[]
    std::array<digest, 8> leaves{};
    stump original{};
    for (std::size_t i = 0; i < leaves.size(); ++i) {
        auto next_leaf = leaf(static_cast<std::uint8_t>(i));
        if (!next_leaf || !wi::append_forest(original, *next_leaf, parent{})) {
            return false;
        }
        leaves[i] = *next_leaf;
    }
    auto const peaks = original.roots();
    if (peaks.size() != 1) {
        return false;
    }
    auto const& peak = peaks.front();
    if (!peak) {
        return false;
    }
    auto const anchor = hex(*peak);
    if (anchor != "b151a956139bb821d4effa34ea95c17560e0135d1e4661fc23cedc3af49dac42") {
        return false;
    }
    // end::append[]
    // tag::prove[]
    std::array<claim, 2> removed{{
        {.at = {.height = 0, .offset = 1}, .value = leaves[1]},
        {.at = {.height = 0, .offset = 2}, .value = leaves[2]},
    }};
    std::array<claim, 1> retained{{{.at = {.height = 0, .offset = 0}, .value = leaves[0]}}};
    std::array<digest, 3> deletion_path{};
    std::array<digest, 3> retained_path{};
    auto lookup = [&](wi::forest_position at) -> boost::system::result<digest> {
        return fixture_node(leaves, at);
    };
    auto bound = wi::forest_workspace(removed.size(), deletion_path.size(), retained.size(),
                                      retained_path.size(), 1);
    if (!bound) {
        return false;
    }
    std::vector<cell> work(*bound);
    if (!(wi::make_forest_proof(original, removed, work, deletion_path, lookup, parent{}) == 3u) ||
        !(wi::make_forest_proof(original, retained, work, retained_path, lookup, parent{}) == 3u)) {
        return false;
    }
    // end::prove[]
    // tag::update[]
    auto extra = leaf(8);
    if (!extra) {
        return false;
    }
    std::array<digest, 1> additions{*extra};
    auto update =
        wi::update_forest(original, {.targets = removed, .siblings = deletion_path}, additions,
                          {.targets = retained, .siblings = retained_path}, {}, work, parent{});
    if (!update) {
        return false;
    }
    std::vector<claim> targets;
    std::vector<claim> siblings;
    for (auto const& node : update->cells) {
        if (!node.target && !node.sibling) {
            continue;
        }
        if (!node.value) {
            return false;
        }
        if (node.target) {
            targets.push_back({.at = node.where, .value = *node.value});
        }
        if (node.sibling) {
            siblings.push_back({.at = node.where, .value = *node.value});
        }
    }
    std::ranges::sort(siblings, {}, &claim::at);
    std::vector<digest> path;
    path.reserve(siblings.size());
    for (auto const& node : siblings) {
        path.push_back(node.value);
    }
    auto const verified = wi::verify_forest_proof(
        update->after, {.targets = targets, .siblings = path}, work, parent{});
    if (!(verified == true) || targets.size() != 1 ||
        targets.front().at != wi::forest_position{.height = 1, .offset = 0}) {
        return false;
    }
    // end::update[]
    std::printf("Eight leaves, one peak\n%s\n", anchor.c_str());
    std::printf("Allocated %llu, peaks %zu, retained row %u, siblings %zu\n",
                static_cast<unsigned long long>(update->after.allocated),
                update->after.roots().size(), targets.front().at.height, path.size());
    return true;
}
}  // namespace

int main() {
#ifdef WEBCPP_HAS_EXCEPTIONS
    try {
        return run() ? 0 : 1;
    } catch (...) {
        return 2;
    }
#else
    return run() ? 0 : 1;
#endif
}
