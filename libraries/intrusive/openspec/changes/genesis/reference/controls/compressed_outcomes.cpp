// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Additional CMP-002, CMP-006 and CMP-008 checks for compressed_sparse.hpp.
#include <webcpp/intrusive/compressed_sparse.hpp>
#include <webcpp/intrusive/compressed_sparse_tree.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace {
namespace wi = webcpp::intrusive;
using wi::error;

struct empty {
    boost::system::result<unsigned> operator()(std::size_t) const { return 0u; }
};

struct add {
    boost::system::result<unsigned> operator()(std::size_t, unsigned left, unsigned right) const {
        return left + right;
    }
};

using rows = wi::compressed_sparse_aos<unsigned, 4, std::uint16_t>;
using columns = wi::compressed_sparse_soa<unsigned, 4, std::uint16_t>;
using cache = std::array<wi::compressed_checkpoint<unsigned>, 4>;
using retention = wi::compressed_commitments<wi::patricia_paths, wi::checkpoint_interval<1>>;

template <class Store>
using binding = wi::basic_compressed_sparse_tree<unsigned, wi::sparse_depth<4>, wi::storage<Store>,
                                                 wi::sparse_empty<empty>, wi::sparse_parent<add>,
                                                 wi::materialization<retention>>;

// Equal endpoint and incoming columns cannot compensate for a missing descriptor.
void truncated_descriptors() {
    std::array<std::optional<unsigned>, 1> values{};
    std::array<std::optional<unsigned>, 1> tops{};
    columns incomplete{values, tops, {}};
    binding<columns> const rejected{incomplete, {}, {}};
    BOOST_TEST(rejected.status().error() == error::invalid_parameters);
}

// A dirty endpoint alone must prevent binding and survive the failed claim.
void occupied_slot() {
    std::array<rows::slot_type, 1> slots{};
    slots[0].value.emplace(11u);
    rows arena{slots};
    {
        binding<rows> const rejected{arena, {}, {}};
        BOOST_TEST(rejected.status().error() == error::invalid_state);
    }
    BOOST_TEST(slots[0].value == 11u && !slots[0].top);
}

// A split followed by an erase leaves two free nodes and one free checkpoint
// below the two high-water marks. A batch must clone both holes, then reuse them.
void reuse_shadow() {
    using tree = binding<rows>;
    std::array<rows::slot_type, 3> live_slots{};
    std::array<rows::slot_type, 3> shadow_slots{};
    cache live_cache{};
    cache shadow_cache{};
    rows live{live_slots, live_cache};
    tree model{live, {}, {}};
    std::array<tree::frame_type, tree::workspace_size> work{};
    if (!BOOST_TEST(model.insert_or_assign({0}, 3u, work).has_value()) ||
        !BOOST_TEST(model.insert_or_assign({1}, 5u, work).has_value())) {
        return;
    }
    BOOST_TEST(model.root() == 8u && model.size() == 3u && model.checkpoint_count() == 4u);
    if (!BOOST_TEST(model.erase({1}, work).has_value())) {
        return;
    }
    BOOST_TEST(model.root() == 3u && model.size() == 1u && model.checkpoint_count() == 3u);
    std::array const edits{tree::edit_type{.key = {0}, .value = 7u}};
    {
        // A matching slot count with one fewer checkpoint is not a valid shadow.
        rows short_cache{shadow_slots, std::span(shadow_cache).first(3)};
        BOOST_TEST(model.apply_batch(edits, short_cache, work).error() ==
                   error::invalid_parameters);
        BOOST_TEST(model.root() == 3u && model.at({0}) == 3u);
    }
    rows shadow{shadow_slots, shadow_cache};
    if (!BOOST_TEST(model.apply_batch(edits, shadow, work).has_value())) {
        return;
    }
    BOOST_TEST(model.root() == 7u && model.size() == 1u && model.checkpoint_count() == 3u);
    BOOST_TEST(model.insert_or_assign({1}, 11u, work).has_value());
    BOOST_TEST(model.root() == 18u && model.size() == 3u && model.checkpoint_count() == 4u);
    BOOST_TEST(model.at({0}) == 7u && model.at({1}) == 11u);
}
}  // namespace

int main() {
    truncated_descriptors();
    occupied_slot();
    reuse_shadow();
    return boost::report_errors();
}
