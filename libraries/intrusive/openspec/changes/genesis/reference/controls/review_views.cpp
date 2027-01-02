// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/algorithm/sparse.hpp>
#include <webcpp/intrusive/dense.hpp>
#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/frontier_iterator.hpp>
#include <webcpp/intrusive/linked_tree.hpp>
#include <webcpp/intrusive/radix.hpp>
#include <webcpp/intrusive/sparse.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/intrusive/bs_set_hook.hpp>
#include <boost/system/result.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace {
namespace wi = webcpp::intrusive;

void dense_bounds() {
    std::array<wi::dense_slot<unsigned>, 7> storage{};
    auto tree = wi::dense_tree<unsigned>::bind(3, storage);
    if (!BOOST_TEST(tree.has_value())) {
        return;
    }
    BOOST_TEST(!tree->contains(tree->shape().size()));
    if (!BOOST_TEST(tree->set_padding(3, 17u))) {
        return;
    }
    auto const rejected = tree->set_padding(tree->shape().leaf_count(), 31u);
    BOOST_TEST(!rejected && rejected.error() == wi::error::invalid_parameters);
    auto const* padding = tree->find(6);
    BOOST_TEST(padding && *padding == 17u);
}

void messages() {
    auto const& errors = wi::category();
    BOOST_TEST(errors.message(0) == "unknown webcpp.intrusive error");
    auto const code = static_cast<int>(wi::error::overflow);
    // Neither empty range admits a write. The category returns its own description.
    char guard = 'x';
    auto const* absent = errors.message(code, nullptr, 0);
    auto const* empty = errors.message(code, &guard, 0);
    BOOST_TEST(absent && std::string_view(absent) == errors.message(code));
    BOOST_TEST(empty && std::string_view(empty) == errors.message(code));
    BOOST_TEST_EQ(guard, 'x');
}

struct record : boost::intrusive::bs_set_base_hook<> {};

void membership() {
    record root;
    record child;
    record const detached{};
    wi::linked_tree<record> tree;
    auto const& view = tree;
    BOOST_TEST(view.walk(wi::walk_order::inorder).empty());
    if (!BOOST_TEST(tree.link_root(root))) {
        return;
    }
    // With one record the step budget expires. With two the null parent stops ascent.
    BOOST_TEST(view.iterator_to(detached) == view.end());
    if (!BOOST_TEST(tree.link(root, wi::child_side::left, child))) {
        return;
    }
    BOOST_TEST(view.iterator_to(detached) == view.end());
    BOOST_TEST(view.iterator_to(child) != view.end());
    BOOST_TEST(!detached.is_linked() && view.size() == 2u);
}

struct empty_value {
    boost::system::result<unsigned> operator()(std::size_t /*height*/) const { return 0u; }
};

struct combine {
    boost::system::result<unsigned> operator()(std::size_t /*height*/, unsigned left,
                                               unsigned right) const {
        return left + right;
    }
};

void sparse_boundaries() {
    // A canonical empty sibling is represented by a set bit and no explicit record.
    constexpr std::array<unsigned, 1> explicit_empty{0};
    std::array<std::uint8_t, 1> bits{};
    std::array<unsigned, 1> path{7};
    auto const bad =
        wi::expand_sparse_proof<1, unsigned>(explicit_empty, bits, path, empty_value{});
    BOOST_TEST(!bad && bad.error() == wi::error::invalid_parameters);
    bits.front() = 1;
    auto const good = wi::expand_sparse_proof<1, unsigned>({}, bits, path, empty_value{});
    BOOST_TEST(good && path.front() == 0u);

    std::array<wi::sparse_slot<unsigned>, 2> slots{};
    wi::sparse_aos<unsigned> rows{slots};
    using model = wi::sparse_tree<unsigned, wi::sparse_depth<1>, wi::sparse_storage<decltype(rows)>,
                                  wi::sparse_empty<empty_value>, wi::sparse_parent<combine>>;
    slots.back().value.emplace(19u);
    {
        model const rejected{rows, {}, {}};
        auto const status = rejected.status();
        BOOST_TEST(!status && status.error() == wi::error::invalid_state);
        BOOST_TEST_EQ(rejected.capacity(), 0u);
    }
    BOOST_TEST(slots.back().value == 19u);
}

// QLT-004. These WebCPP cursors explicitly compare the owner or mask. Compare
// live bindings directly. No standard algorithm mixes their unrelated ranges.
void sequence_identity() {
    std::array<std::optional<unsigned>, 2> const first{3u, 7u};
    auto const second = first;
    using peak = wi::detail::peak_iterator<unsigned, unsigned>;
    peak const position(first.data(), 3u, 1);
    BOOST_TEST(position != peak(second.data(), 3u, 1));
    BOOST_TEST(position != peak(first.data(), 2u, 1));
    BOOST_TEST(position == peak(first.data(), 3u, 1));

    std::array<wi::dense_slot<unsigned>, 1> table_a{};
    std::array<wi::dense_slot<unsigned>, 1> table_b{};
    auto a = wi::dense_tree<unsigned>::bind(1, table_a);
    auto const b = wi::dense_tree<unsigned>::bind(1, table_b);
    if (!BOOST_TEST(a && b)) {
        return;
    }
    BOOST_TEST(a->begin() != b->begin());
    auto const combine = [](std::size_t, unsigned left,
                            unsigned right) -> boost::system::result<unsigned> {
        return left + right;
    };
    table_a.front().dirty = false;
    BOOST_TEST(a->recompute_dirty(combine).error() == wi::error::missing_node);

    std::array<wi::radix_slot<int, 2>, 1> slots_a{};
    std::array<wi::radix_slot<int, 2>, 1> slots_b{};
    int record_value = 42;
    wi::radix_index<int, 2> first_index(slots_a);
    wi::radix_index<int, 2> second_index(slots_b);
    constexpr wi::radix_key<2> prefix{.data = {0, 0}, .bits = 1};
    if (!BOOST_TEST(first_index.insert(prefix, record_value) &&
                    second_index.insert(prefix, record_value))) {
        return;
    }
    BOOST_TEST(first_index.begin() != second_index.begin());
    BOOST_TEST(first_index.common_prefixes(prefix).begin() !=
               second_index.common_prefixes(prefix).begin());
}
}  // namespace

int main() {
    sequence_identity();
    dense_bounds();
    messages();
    membership();
    sparse_boundaries();
    return boost::report_errors();
}
