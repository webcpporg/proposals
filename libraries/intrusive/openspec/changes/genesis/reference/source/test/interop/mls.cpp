// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/config.hpp>

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <intrusive/examples/mls/tree.hpp>
#include <iostream>
#include <optional>
#include <span>
#include <string>
#include <vector>
#include <webcpp/intrusive/algorithm/fold_hashes.hpp>
#include <webcpp/intrusive/geometry.hpp>
#include "../../example/intrusive/examples/mls/fixture.hpp"

namespace {
namespace wi = webcpp::intrusive;
using namespace webcpp::intrusive::examples::mls;
using namespace example::mls;

// The MLS adapter distinguishes the two index domains at its boundary.
struct leaf_index {
    std::size_t value;
};

struct node_index {
    std::size_t value;
};

static_assert(!std::convertible_to<leaf_index, node_index>);
static_assert(!std::convertible_to<node_index, leaf_index>);

std::optional<node_index> as_node(wi::perfect_tree shape, leaf_index index) {
    if (auto position = shape.leaf(index.value)) {
        return node_index{*position};
    }
    return std::nullopt;
}

std::optional<leaf_index> as_leaf(wi::perfect_tree shape, node_index index) {
    if (!shape.contains(index.value) || ((index.value % 2) != 0u)) {
        return std::nullopt;
    }
    return leaf_index{index.value / 2};
}

bool check_math() {
    std::size_t leaf_count = 0;
    std::size_t node_count = 0;
    std::size_t root_id = 0;
    if (!(std::cin >> leaf_count >> node_count >> root_id)) {
        return false;
    }
    wi::perfect_tree const shape(leaf_count);
    if (!shape.valid() || shape.root() != root_id || shape.size() != node_count) {
        return false;
    }
    if (as_node(shape, leaf_index{leaf_count}) || as_leaf(shape, node_index{node_count})) {
        return false;
    }
    for (auto const node_id : shape.nodes()) {
        auto leaf_id = as_leaf(shape, node_index{node_id});
        if (leaf_id.has_value() != (node_id % 2 == 0)) {
            return false;
        }
        if (leaf_id) {
            auto position = as_node(shape, *leaf_id);
            if (!position || position->value != node_id) {
                return false;
            }
        }
        for (auto const actual_id : {
                 shape.left(node_id),
                 shape.right(node_id),
                 shape.parent(node_id),
                 shape.sibling(node_id),
             }) {
            int expected_id = 0;
            if (!(std::cin >> expected_id)) {
                return false;
            }
            if (expected_id < 0 ? actual_id.has_value()
                                : actual_id != static_cast<std::size_t>(expected_id)) {
                return false;
            }
        }
    }
    return true;
}

bool read_nodes(std::vector<bytes>& node_table) {
    std::size_t node_count = 0;
    if (!(std::cin >> node_count) || node_count > 65535 || (node_count == 0u)) {
        return false;
    }
    node_table.resize(node_count);
    for (auto& node_value : node_table) {
        std::string node_hex;
        if (!(std::cin >> node_hex) || !decode(node_hex, node_value)) {
            return false;
        }
    }
    return true;
}

// RFC 9420 section 12.4.3.3. The public node bodies are already encoded.
// Emit extension_data only. Its expected octets stay in the Python driver.
bool emit_extension(std::span<bytes const> node_table) {
    while (!node_table.empty() && node_table.back().empty()) {
        node_table = node_table.first(node_table.size() - 1);
    }
    if (node_table.empty()) {
        return false;
    }
    bytes encoded;
    for (std::size_t node_id = 0; node_id < node_table.size(); ++node_id) {
        auto const& body = node_table[node_id];
        encoded.push_back(body.empty() ? 0 : 1);
        if (!body.empty()) {
            encoded.push_back(node_id % 2 == 0 ? 1 : 2);
            encoded.insert(encoded.end(), body.begin(), body.end());
        }
    }
    auto prefix = length(encoded.size());
    if (prefix.empty()) {
        return false;
    }
    std::cout << "extension " << hex(prefix) << hex(encoded) << '\n';
    return true;
}

// RFC 9420 Figure 21. W is the root and Y its right child. Reconstruct Y
// before W added F, leaving the source and its cache available for comparison.
bool check_witness(unsigned suite, std::vector<bytes> const& nodes,
                   std::vector<bytes> const& cached) {
    wi::perfect_tree const shape((nodes.size() / 2) + 1);
    auto const root = shape.root();
    auto sibling = shape.right(root);
    auto left_child = shape.left(root);
    std::size_t prefix = 0;
    std::vector<std::size_t> excluded;
    if (!left_child || !sibling || !parent_fields(nodes[root], prefix, excluded) ||
        excluded.empty()) {
        return false;
    }
    auto original = nodes;
    for (auto const leaf_id : excluded) {
        auto position = shape.leaf(leaf_id);
        if (!position) {
            return false;
        }
        original[*position].clear();
    }
    for (std::size_t index = 1; index < nodes.size(); index += 2) {
        auto& body = original[index];
        if (body.empty()) {
            continue;
        }
        std::vector<std::size_t> unmerged;
        if (!parent_fields(body, prefix, unmerged)) {
            return false;
        }
        std::erase_if(unmerged,
                      [&](auto id) { return std::ranges::find(excluded, id) != excluded.end(); });
        body.resize(prefix);
        auto size_field = length(4 * unmerged.size());
        body.insert(body.end(), size_field.begin(), size_field.end());
        for (auto const leaf_id : unmerged) {
            append_u32(body, static_cast<std::uint32_t>(leaf_id));
        }
    }
    std::vector<bytes> hashes(nodes.size());
    if (!tree_hash(suite, original, hashes) || hashes[*sibling] == cached[*sibling]) {
        return false;
    }
    // At the root, the parent_hash field is the empty vector.
    auto const& body = nodes[root];
    auto const width = std::size_t{1} << (static_cast<unsigned>(body.front()) >> 6U);
    if (width > body.size()) {
        return false;
    }
    auto size = read_length(std::span(body).first(width));
    if (!size || *size >= body.size() - width || body[width + *size] != 0) {
        return false;
    }
    auto const key_view = std::span(body).subspan(width, *size);
    bytes const key(key_view.begin(), key_view.end());
    auto witness = parent_hash(suite, key, {}, hashes[*sibling]);
    auto other = parent_hash(suite, key, {}, hashes[*left_child]);
    if (!witness || !other) {
        return false;
    }
    std::cout << "parent " << suite << ' ' << hex(*witness) << ' ' << hex(*other) << '\n';
    return true;
}

// Change only Y's public metadata. Every child and the opposite branch
// should retain its hash, while Y and its parent must both change.
bool check_parent_edit(unsigned suite, std::vector<bytes> nodes, std::vector<bytes> const& cached) {
    std::size_t prefix = 0;
    std::vector<std::size_t> unmerged;
    if (!parent_fields(nodes[11], prefix, unmerged) || unmerged.empty()) {
        return false;
    }
    nodes[11].resize(prefix);
    nodes[11].push_back(0);
    auto warm = cached;
    warm[11].clear();
    warm[7].clear();
    std::vector<bytes> fresh(nodes.size());
    if (!tree_hash(suite, nodes, warm, true) || !tree_hash(suite, nodes, fresh) || fresh != warm) {
        return false;
    }
    for (std::size_t index = 0; index < nodes.size(); ++index) {
        if ((index == 11 || index == 7) != (cached[index] != warm[index])) {
            return false;
        }
    }
    std::cout << "parent-edit " << suite << '\n';
    return true;
}

// Exercise two synthetic blank edits to the public hash input only. Count
// calls at the digest boundary in a second, instrumented fold client.
bool check_batch(unsigned suite, std::vector<bytes> nodes, std::vector<bytes> cached) {
    wi::perfect_tree shape(8);
    for (std::size_t const index : {0u, 4u}) {
        if (nodes[index].empty()) {
            return false;
        }
        nodes[index].clear();
        cached[index].clear();
        for (auto const step : shape.path_steps(index)) {
            cached[step.parent].clear();
        }
    }
    std::vector<bytes> fresh(nodes.size());
    auto warm = cached;
    if (!tree_hash(suite, nodes, warm, true) || !tree_hash(suite, nodes, fresh) || fresh != warm ||
        fresh[0] == fresh[4]) {
        return false;
    }
    std::array<unsigned, 15> calls{};
    auto child_at = [&](std::size_t node,
                        std::size_t ordinal) -> result<std::optional<std::size_t>> {
        if (!cached[node].empty() || ordinal >= 2) {
            return std::nullopt;
        }
        return ordinal != 0 ? shape.right(node) : shape.left(node);
    };
    auto start = [&](std::size_t node) -> result<bytes> {
        if (!cached[node].empty()) {
            return bytes{};
        }
        bytes input{static_cast<std::uint8_t>(1 + (node % 2))};
        if (node % 2 == 0) {
            append_u32(input, static_cast<std::uint32_t>(node / 2));
        }
        input.push_back(nodes[node].empty() ? 0 : 1);
        input.insert(input.end(), nodes[node].begin(), nodes[node].end());
        return input;
    };
    auto add = [](bytes& input, bytes const& child) -> result<void> {
        auto prefix = length(child.size());
        input.insert(input.end(), prefix.begin(), prefix.end());
        input.insert(input.end(), child.begin(), child.end());
        return {};
    };
    auto const finish = [&](std::size_t node, bytes&& input) -> result<bytes> {
        if (!cached[node].empty()) {
            return cached[node];
        }
        ++calls[node];
        return suite_digest(suite, {input});
    };
    auto const emit = [&](std::size_t node, bytes const& hash) -> result<void> {
        cached[node] = hash;
        return {};
    };
    std::array<wi::fold_frame<std::size_t, bytes>, 4> frames;
    auto root =
        wi::fold_hashes(shape.root(), child_at, start, add, finish, emit, std::span(frames));
    constexpr std::array<unsigned, 15> expected{1, 1, 0, 1, 1, 1, 0, 1};
    if (!root || *root != fresh[shape.root()] || cached != fresh || calls != expected) {
        return false;
    }
    std::cout << "batch " << suite << '\n';
    return true;
}

bool check_nodes(unsigned suite_id, std::vector<bytes> const& node_table,
                 std::vector<bytes> const& hash_table) {
    std::string hex_input;
    std::vector<std::vector<std::size_t>> resolutions;
    if (!resolve(node_table, resolutions)) {
        return false;
    }
    for (std::size_t node_id = 0; node_id < node_table.size(); ++node_id) {
        std::size_t expected_size = 0;
        if (!(std::cin >> hex_input >> expected_size) || hex_input != hex(hash_table[node_id]) ||
            expected_size != resolutions[node_id].size()) {
            return false;
        }
        for (auto const child_id : resolutions[node_id]) {
            std::size_t expected_id = 0;
            if (!(std::cin >> expected_id) || child_id != expected_id) {
                return false;
            }
        }
    }
    // Figure 21 is the witness case for each ciphersuite.
    if (resolutions.size() == 15 && resolutions[7] == std::vector<std::size_t>{7, 10} &&
        resolutions[11] == std::vector<std::size_t>{11, 10}) {
        return check_witness(suite_id, node_table, hash_table) &&
               check_parent_edit(suite_id, node_table, hash_table) &&
               check_batch(suite_id, node_table, hash_table);
    }
    return true;
}

bool check_case(std::string const& case_name) {
    if (case_name == "math") {
        return check_math();
    }
    unsigned suite_id = 0;
    std::vector<bytes> node_table;
    if (!(std::cin >> suite_id) || !read_nodes(node_table)) {
        return false;
    }
    std::vector<bytes> hash_table(node_table.size());
    auto old_root = tree_hash(suite_id, node_table, hash_table);
    if (!old_root || !emit_extension(node_table)) {
        return false;
    }
    std::string hex_input;
    if (case_name == "root") {
        return (std::cin >> hex_input) && hex(*old_root) == hex_input;
    }
    if (case_name == "nodes") {
        return check_nodes(suite_id, node_table, hash_table);
    }
    if (case_name != "change") {
        return false;
    }
    std::size_t target_id = 0;
    unsigned proposal_kind = 0;
    std::string old_hex;
    bytes leaf_body;
    if (!(std::cin >> old_hex >> proposal_kind >> target_id >> hex_input) ||
        !decode(hex_input, leaf_body)) {
        return false;
    }
    if (old_hex != "-" && hex(*old_root) != old_hex) {
        return false;
    }
    if (!apply_proposal(node_table, hash_table, proposal_kind, target_id, leaf_body)) {
        return false;
    }
    auto new_root = tree_hash(suite_id, node_table, hash_table, true);
    std::vector<bytes> fresh_table(node_table.size());
    auto rebuilt_root = tree_hash(suite_id, node_table, fresh_table);
    if (!new_root || !rebuilt_root || *new_root != *rebuilt_root || hash_table != fresh_table) {
        return false;
    }
    if (!emit_extension(node_table)) {
        return false;
    }
    // Read the reference state only after both computations and serialization.
    std::vector<bytes> expected_table;
    return read_nodes(expected_table) && expected_table == node_table && (std::cin >> hex_input) &&
           (hex_input == "-" || hex(*new_root) == hex_input);
}

int run_tests() {
    std::string case_name;
    int cases_seen = 0;
    while (std::cin >> case_name && case_name != "end") {
        if (!check_case(case_name)) {
            std::cerr << "case " << cases_seen << " failed in " << case_name << "\n";
            return 1;
        }
        ++cases_seen;
    }
    if (case_name != "end" || cases_seen != 128) {
        return 1;
    }
    std::cout << "Verified " << cases_seen << " public MLS records\n";
    return 0;
}
}  // namespace

int main() {
#ifdef WEBCPP_HAS_EXCEPTIONS
    try {
        return run_tests();
    } catch (...) {
        return std::fputs("Unexpected exception in mls interoperability test\n", stderr) == EOF ? 3
                                                                                                : 1;
    }
#else
    return run_tests();
#endif
}
