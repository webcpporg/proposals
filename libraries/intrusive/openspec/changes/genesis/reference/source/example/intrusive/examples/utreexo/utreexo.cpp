// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <intrusive/examples/utreexo/forest.hpp>
#include <webcpp/intrusive/algorithm/forest.hpp>
#include <webcpp/intrusive/error.hpp>

#include <boost/system/result.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {
using namespace webcpp::intrusive::examples::utreexo;

bool run() {
    // tag::append[]
    std::array<digest, 8> leaves{};
    stump original{};
    for (std::uint8_t i = 0; i < leaves.size(); ++i) {
        auto next_leaf = leaf(i);
        if (!next_leaf || !wi::append_forest(original, *next_leaf, parent{}))
            return false;
        leaves[i] = *next_leaf;
    }
    if (original.roots().size() != 1 || !original.roots().front())
        return false;
    auto anchor = hex(*original.roots().front());
    if (anchor != "b151a956139bb821d4effa34ea95c17560e0135d1e4661fc23cedc3af49dac42")
        return false;
    // end::append[]
    // tag::prove[]
    std::array<claim, 2> removed{{{{0, 1}, leaves[1]}, {{0, 2}, leaves[2]}}};
    std::array<claim, 1> retained{{{{0, 0}, leaves[0]}}};
    std::array<digest, 3> deletion_path{}, retained_path{};
    auto lookup = [&](wi::forest_position at) -> boost::system::result<digest> {
        if (at.height == 0 && at.offset < leaves.size())
            return leaves[at.offset];
        if (at == wi::forest_position{1, 1})
            return parent{}(leaves[2], leaves[3]);
        if (at == wi::forest_position{2, 1}) {
            auto left = parent{}(leaves[4], leaves[5]);
            auto right = parent{}(leaves[6], leaves[7]);
            if (!left)
                return left.error();
            if (!right)
                return right.error();
            return parent{}(*left, *right);
        }
        return wi::error::missing_node;
    };
    auto bound = wi::forest_workspace(removed.size(), deletion_path.size(), retained.size(),
                                      retained_path.size(), 1);
    if (!bound)
        return false;
    std::vector<cell> work(*bound);
    if (!(wi::make_forest_proof(original, removed, work, deletion_path, lookup, parent{}) == 3u) ||
        !(wi::make_forest_proof(original, retained, work, retained_path, lookup, parent{}) == 3u))
        return false;
    // end::prove[]
    // tag::update[]
    auto extra = leaf(8);
    if (!extra)
        return false;
    std::array<digest, 1> additions{*extra};
    auto update = wi::update_forest(original, {removed, deletion_path}, additions,
                                    {retained, retained_path}, {}, work, parent{});
    if (!update)
        return false;
    std::vector<claim> targets;
    std::vector<claim> siblings;
    for (auto const& node : update->cells) {
        if (node.target)
            targets.push_back({node.where, *node.value});
        if (node.sibling)
            siblings.push_back({node.where, *node.value});
    }
    std::ranges::sort(siblings, {}, &claim::at);
    std::vector<digest> path;
    for (auto const& node : siblings)
        path.push_back(node.value);
    auto verified = wi::verify_forest_proof(update->after, {targets, path}, work, parent{});
    if (!(verified == true) || targets.size() != 1 ||
        targets.front().at != wi::forest_position{1, 0})
        return false;
    // end::update[]
    std::printf("Eight leaves, one peak\n%s\n", anchor.c_str());
    std::printf("Allocated %llu, peaks %zu, retained row %u, siblings %zu\n",
                static_cast<unsigned long long>(update->after.allocated),
                update->after.roots().size(), targets.front().at.height, path.size());
    return true;
}
}  // namespace

int main() {
    return run() ? 0 : 1;
}
