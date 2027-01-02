// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <intrusive/examples/mssmt/tree.hpp>
#include <webcpp/intrusive/compressed_sparse_tree.hpp>

#include <boost/core/lightweight_test.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>
#include <optional>

namespace {
std::size_t allocations = 0;
std::size_t releases = 0;
}  // namespace

// The measured types have ordinary alignment. Count C++ scalar and array
// forms in this executable without interposing the target's C runtime.
void* operator new(std::size_t size) {
    auto* block = std::malloc(size ? size : 1);
    if (!block)
        std::abort();
    ++allocations;
    return block;
}

void operator delete(void* block) noexcept {
    if (block)
        ++releases;
    std::free(block);
}

void operator delete(void* block, std::size_t) noexcept {
    ::operator delete(block);
}

void* operator new[](std::size_t size) {
    return ::operator new(size);
}

void operator delete[](void* block) noexcept {
    ::operator delete(block);
}

void operator delete[](void* block, std::size_t) noexcept {
    ::operator delete(block);
}

namespace {
namespace wi = webcpp::intrusive;
namespace ms = wi::examples::mssmt;

bool exercise() {
    using store = wi::compressed_sparse_aos<ms::sum, 256, std::uint16_t>;
    using model = wi::basic_compressed_sparse_tree<
        ms::sum, wi::storage<store>,
        wi::materialization<
            wi::compressed_commitments<wi::patricia_paths, wi::checkpoint_interval<16>>>,
        wi::sparse_empty<ms::zero_table>, wi::sparse_parent<ms::branch>>;
    std::array<store::slot_type, 3> slots{}, other{};
    std::array<wi::compressed_checkpoint<ms::sum>, 30> saved{}, backup{};
    std::array<model::frame_type, 257> work{};
    ms::empty_chain chain{};
    ms::proof proof{};
    if (!ms::fill(chain))
        return false;
    store arena{slots, saved}, shadow{other, backup};
    model tree{arena, ms::zero_table{&chain}, ms::branch{&chain, true}};
    auto left = ms::leaf("left", 3), right = ms::leaf("right", 5);
    if (!left || !right || !tree.status() || !tree.insert_or_assign({}, *left, work) ||
        !tree.insert_or_assign({1}, *right, work) || !(tree.prove({2}, proof) == false) ||
        tree.insert_or_assign({2}, *left, work).error() != wi::error::insufficient_capacity ||
        tree.erase({1}, {}).error() != wi::error::insufficient_capacity)
        return false;
    auto before = tree.root();
    std::array<model::edit_type, 2> edits{
        {{{0}, std::nullopt}, {{1}, *ms::leaf("v1", UINT64_MAX)}}};
    if (!before || !tree.apply_batch(edits, shadow, work) || tree.leaf_count() != 1)
        return false;
    edits[0].value = *left;
    if (tree.apply_batch(edits, shadow, work).error() != wi::error::overflow)
        return false;
    return tree.root()->total == UINT64_MAX && tree.erase({1}, work) && tree.empty();
}
}  // namespace

int main() {
    auto count = allocations;
    auto released = releases;
    void* (*volatile control)(std::size_t) = &::operator new;
    ::operator delete(control(16));
    BOOST_TEST_EQ(allocations - count, 1u);
    BOOST_TEST_EQ(releases - released, 1u);
    count = allocations;
    released = releases;
    auto ok = exercise();
    auto added = allocations - count;
    auto freed = releases - released;
    BOOST_TEST(ok);
    BOOST_TEST_EQ(added, 0u);
    BOOST_TEST_EQ(freed, 0u);
    return boost::report_errors();
}
