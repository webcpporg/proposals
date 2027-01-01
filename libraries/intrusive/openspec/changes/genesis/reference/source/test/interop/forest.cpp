// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <intrusive/examples/utreexo/frontier.hpp>
#include <webcpp/intrusive/forest.hpp>

#include <algorithm>
#include <bit>
#include <boost/core/lightweight_test.hpp>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <span>
#include <string>
#include <system_error>
#include <vector>

#include <intrusive/examples/utreexo/forest.hpp>

namespace forest_api = webcpp::intrusive::examples::utreexo;

namespace {
using namespace webcpp::intrusive::examples::utreexo;
using numbers = std::vector<std::uint64_t>;
using hashes = std::vector<digest>;
using claims = std::vector<claim>;

template <class T>
T read() {
    T data{};
    if (!(std::cin >> data))
        std::abort();
    return data;
}

template <class T>
std::vector<T> list() {
    auto count = read<std::size_t>();
    std::vector<T> data(count);
    for (auto& item : data) {
        if constexpr (std::same_as<T, digest>) {
            auto text = read<std::string>();
            if (text.size() != 64)
                std::abort();
            auto ptr = text.data();
            for (auto& byte : item) {
                auto [last, ec] = std::from_chars(ptr, ptr + 2, byte, 16);
                if (ec != std::errc{} || last != ptr + 2)
                    std::abort();
                ptr += 2;
            }
        } else
            item = read<T>();
    }
    return data;
}

hashes leaves(numbers const& preimages) {
    hashes values;
    for (auto i : preimages) {
        if (i > 255)
            std::abort();
        auto value = leaf(static_cast<std::uint8_t>(i));
        if (!value)
            std::abort();
        values.push_back(*value);
    }
    return values;
}

unsigned ceiling(std::uint64_t count) {
    return count == 0 ? 0u : static_cast<unsigned>(std::bit_width(count - 1));
}

claims pairs(std::uint64_t count, numbers const& coordinates, hashes const& values) {
    if (coordinates.size() != values.size())
        std::abort();
    claims result;
    for (std::size_t i = 0; i < values.size(); ++i) {
        auto pos = wi::forest_decode(ceiling(count), coordinates[i]);
        if (!pos)
            std::abort();
        result.push_back({*pos, values[i]});
    }
    return result;
}

stump snapshot() {
    stump state{};
    state.allocated = read<std::uint64_t>();
    auto values = list<digest>();
    if (values.size() != state.roots().size())
        std::abort();
    for (std::size_t i = 0; i < values.size(); ++i)
        if (values[i] != digest{})
            state.roots()[i] = values[i];
    return state;
}

bool match(stump const& state, hashes const& expected) {
    auto actual = state.roots();
    if (actual.size() != expected.size())
        return false;
    for (std::size_t i = 0; i < actual.size(); ++i)
        if (actual[i].value_or(digest{}) != expected[i])
            return false;
    return true;
}

bool simple(std::string const& action, std::span<cell> scratch) {
    if (action == "verify") {
        auto state = snapshot();
        auto coords = list<std::uint64_t>();
        auto targets = pairs(state.allocated, coords, leaves(list<std::uint64_t>()));
        auto path = list<digest>();
        auto expected = read<bool>();
        auto verified = wi::verify_forest_proof(state, {targets, path}, scratch, parent{});
        if (!(verified == expected))
            return false;
        if (coords == numbers{5, 3, 1}) {
            std::swap(targets[0].value, targets[2].value);
            if (!(wi::verify_forest_proof(state, {targets, path}, scratch, parent{}) == false))
                return false;
        }
        return true;
    }
    auto ready = leaves(list<std::uint64_t>());
    stump state{};
    for (auto const& entry : ready)
        if (!wi::append_forest(state, entry, parent{}))
            return false;
    // Compare only insertion peaks. Deletion requires the stump and its witness.
    forest_api::utreexo_frontier::storage_for<64> storage{};
    forest_api::utreexo_frontier peaks(storage);
    if (!peaks.assign_range(ready) || peaks.leaf_count() != state.allocated ||
        peaks.size() != state.roots().size())
        return false;
    std::size_t index = 0;
    for (auto const& peak : peaks)
        if (state.roots()[index++] != peak)
            return false;
    if (action == "insert")
        return match(state, list<digest>());
    if (action != "delete")
        return false;
    auto coords = list<std::uint64_t>();
    auto targets = pairs(state.allocated, coords, leaves(coords));
    auto path = list<digest>();
    auto updated = wi::update_forest(state, {targets, path}, {}, {}, {}, scratch, parent{});
    return updated && updated->after.allocated == state.allocated &&
           match(updated->after, list<digest>());
}

void sort_claims(claims& data) {
    std::ranges::sort(data, {}, &claim::at);
}

bool update_data(wi::forest_change<digest> const& delta, std::uint64_t before) {
    auto removed_pos = list<std::uint64_t>();
    auto removed = pairs(before, removed_pos, list<digest>());
    auto added_pos = list<std::uint64_t>();
    auto added = pairs(delta.after.allocated, added_pos, list<digest>());
    auto expected = list<std::uint64_t>();
    claims actual_removed, actual_added;
    numbers destroyed;
    for (auto const& item : delta.cells) {
        if (item.deleted)
            actual_removed.push_back({item.origin, item.value.value_or(digest{})});
        if (item.added)
            actual_added.push_back({item.where, *item.value});
        if (item.destroyed)
            destroyed.push_back(*wi::forest_encode(ceiling(delta.after.allocated), item.origin));
    }
    sort_claims(actual_removed);
    sort_claims(actual_added);
    return actual_removed == removed && actual_added == added && expected == destroyed;
}

bool cached(wi::forest_change<digest> const& delta, std::span<cell> scratch) {
    auto roots = list<digest>();
    auto expected_pos = list<std::uint64_t>();
    auto expected = pairs(delta.after.allocated, expected_pos, list<digest>());
    if (!match(delta.after, roots))
        return false;
    claims actual, auxiliary;
    for (auto const& item : delta.cells) {
        if (item.target)
            actual.push_back({item.where, *item.value});
        if (item.sibling)
            auxiliary.push_back({item.where, *item.value});
    }
    sort_claims(actual);
    sort_claims(auxiliary);
    hashes path;
    for (auto const& node : auxiliary)
        path.push_back(node.value);
    if (actual != expected)
        return false;
    auto result = wi::verify_forest_proof(delta.after, {actual, path}, scratch, parent{});
    return result == true;
}

bool run_case(std::span<cell> scratch) {
    auto action = read<std::string>();
    if (action != "cache" && action != "update")
        return simple(action, scratch);
    auto state = snapshot();
    auto coords = list<std::uint64_t>();
    auto targets = pairs(state.allocated, coords, list<digest>());
    auto deletion = list<digest>();
    auto additions = leaves(list<std::uint64_t>());
    if (action == "update") {
        auto result =
            wi::update_forest(state, {targets, deletion}, additions, {}, {}, scratch, parent{});
        return result && update_data(*result, state.allocated);
    }
    auto remember = list<std::size_t>();
    auto old_pos = list<std::uint64_t>();
    auto old_targets = pairs(state.allocated, old_pos, list<digest>());
    auto old_proof = list<digest>();
    auto capacity = wi::forest_workspace(targets.size(), deletion.size(), old_targets.size(),
                                         old_proof.size(), additions.size());
    if (!capacity)
        return false;
    std::vector<cell> cells(*capacity);
    auto snapshot_next = wi::update_forest(state, {targets, deletion}, additions,
                                           {old_targets, old_proof}, remember, cells, parent{});
    return snapshot_next && cached(*snapshot_next, scratch);
}
}  // namespace

int main() {
    auto total = read<std::size_t>();
    std::vector<cell> scratch(1024);
    BOOST_TEST(total == 559 || total == 588);
    for (std::size_t i = 0; i < total; ++i) {
        if (!BOOST_TEST(run_case(scratch))) {
            std::cerr << "case " << i << " failed\n";
            return boost::report_errors();
        }
    }
    std::string extra;
    BOOST_TEST(!(std::cin >> extra));
    return boost::report_errors();
}
