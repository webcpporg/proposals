// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <algorithm>
#include <array>
#include <bit>
#include <boost/core/lightweight_test.hpp>
#include <concepts>
#include <cstdint>
#include <intrusive/examples/mssmt/tree.hpp>
#include <limits>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>
#include <webcpp/intrusive/sparse.hpp>

namespace {
namespace wi = webcpp::intrusive;
using boost::system::result;
using wi::error;
using namespace webcpp::intrusive::examples::mssmt;
using narrow = std::uint16_t;
using layout = wi::sparse_aos<sum, narrow>;
using split = wi::sparse_soa<sum, narrow>;
using direct = wi::sparse_tree<sum, wi::sparse_parent<branch>, wi::sparse_empty<zero_table>,
                               wi::sparse_storage<layout>>;
// BST-002, BST-003. Test the canonical specialization and effective arguments.
using alternate = wi::make_sparse_tree<sum, wi::sparse_depth<3>, wi::sparse_storage<layout>,
                                       wi::sparse_empty<zero_table>, wi::sparse_depth<256>,
                                       wi::sparse_parent<branch>>::type;
static_assert(std::same_as<direct, alternate>);
static_assert(!std::copy_constructible<direct> && !std::move_constructible<direct>);
static_assert(!std::copy_constructible<layout>);
template <class I>
concept valid_index = requires { typename wi::sparse_slot<sum, I>; };
static_assert(valid_index<narrow> && valid_index<std::uint64_t> && !valid_index<bool> &&
              !valid_index<int>);
template <class C>
concept valid_config = requires {
    typename wi::make_sparse_tree<C, wi::sparse_storage<layout>, wi::sparse_empty<zero_table>,
                                  wi::sparse_parent<branch>>::type;
};
static_assert(valid_config<sum> && !valid_config<int>);
template <class F>
concept can_verify = requires(sum value, key address, std::span<sum const> path, F parent) {
    wi::verify_sparse_inclusion<256>(value, address, value, path, wi::lsb_path<256>{}, zero_table{},
                                     parent);
};
static_assert(can_verify<branch> && !can_verify<int>);  // BST-009

struct row {
    key path;
    sum commitment;
};

struct project {
    using type = key;

    key operator()(row const& source) const { return source.path; }
};

struct value {
    unsigned n;
    value() = delete;

    explicit value(unsigned x) : n(x) {}

    bool operator==(value const&) const = default;
};

struct zero {
    result<value> operator()(std::size_t) const { return value{0}; }
};

struct combine {
    unsigned* calls;
    unsigned* fail_at;

    result<value> operator()(std::size_t, value left, value right) const {
        if (++*calls == *fail_at)
            return error::stale;
        return value{2 * left.n + right.n};
    }
};

using tiny =
    wi::sparse_tree<value, wi::sparse_depth<3>, wi::sparse_empty<zero>, wi::sparse_parent<combine>>;

void limits() {
    BOOST_TEST((wi::sparse_storage_size<3>(0) == 0u));
    BOOST_TEST((wi::sparse_storage_size<3>(8) == 15u));
    BOOST_TEST((wi::sparse_storage_size<3>(9).error() == error::invalid_parameters));
    BOOST_TEST((wi::sparse_storage_size<256, narrow>(263).error() == error::overflow));
    BOOST_TEST((wi::sparse_storage_size<256, narrow>(262).has_value()));
    BOOST_TEST((wi::sparse_storage_size<256>(SIZE_MAX).error() == error::overflow));
    BOOST_TEST((wi::sparse_storage_size<7, std::uint8_t>(128) == 255u));
    std::array<wi::sparse_slot<sum, std::uint8_t>, 256> slots{};
    wi::sparse_aos<sum, std::uint8_t> arena{slots};
    using short_tree = wi::sparse_tree<sum, wi::sparse_storage<decltype(arena)>,
                                       wi::sparse_parent<branch>, wi::sparse_empty<zero_table>>;
    short_tree tree{arena, {}, {}};
    BOOST_TEST(tree.status().error() == error::overflow);
    BOOST_TEST(tree.root().error() == error::overflow);
    std::array<wi::sparse_slot<value>, 4> storage{};
    wi::sparse_aos<value> external{storage};
    unsigned calls = 0, fault = 0;
    {
        tiny first{external, {}, combine{&calls, &fault}};
        tiny second{external, {}, combine{&calls, &fault}};
        BOOST_TEST(second.status().error() == error::already_linked);
        std::array<tiny::frame_type, 4> scratch{};
        BOOST_TEST(first.insert_or_assign({0}, value{2}, std::span(scratch).first(3)).error() ==
                   error::insufficient_capacity);
        BOOST_TEST(first.insert_or_assign({0}, value{2}, scratch).has_value());
        BOOST_TEST(first.insert_or_assign({1}, value{1}, scratch).error() ==
                   error::insufficient_capacity);
        BOOST_TEST(first.root() == value{16});
    }
    for (auto& slot : storage)
        BOOST_TEST(!slot.value);
    tiny third{external, {}, combine{&calls, &fault}};
    BOOST_TEST(third.status().has_value());
}

void exhaustive() {
    std::array<wi::sparse_slot<value>, 15> storage{};
    wi::sparse_aos<value> external{storage};
    unsigned calls = 0, fault = 0;
    tiny tree{external, {}, combine{&calls, &fault}};
    std::array<tiny::frame_type, 4> scratch{};
    static_assert(std::ranges::forward_range<decltype(tree.nodes())>);
    static_assert(
        std::same_as<std::ranges::range_reference_t<decltype(tree.nodes())>, value const&>);
    unsigned previous = 0;
    for (unsigned n = 1; n < 256; ++n) {
        unsigned const mask = n ^ (n >> 1);
        unsigned const index = std::countr_zero(mask ^ previous);
        tiny::key_type address{static_cast<std::uint8_t>(index)};
        auto const before = tree.root();
        auto const live = tree.size();
        fault = calls + 3;
        BOOST_TEST(tree.insert_or_assign(address, value{12}, scratch).error() == error::stale);
        BOOST_TEST(tree.root() == *before && tree.size() == live);
        if (mask & (1u << index))
            BOOST_TEST(tree.insert_or_assign(address, value{index + 1}, scratch).has_value());
        else
            BOOST_TEST(tree.erase(address, scratch).has_value());
        unsigned oracle = 0;
        for (unsigned i = 0; i < 8; ++i)
            if (mask & (1u << i))
                oracle += (i + 1) << (3 - std::popcount(i));
        BOOST_TEST(tree.root() == value{oracle});
        BOOST_TEST_EQ(tree.leaf_count(), static_cast<std::size_t>(std::popcount(mask)));
        BOOST_TEST_EQ(static_cast<std::size_t>(std::ranges::distance(tree.nodes())), tree.size());
        BOOST_TEST_EQ(static_cast<std::size_t>(std::ranges::distance(tree.leaves())),
                      tree.leaf_count());
        previous = mask;
    }
    tree.clear();
    BOOST_TEST(tree.empty() && tree.root() == value{0});
    std::array<value, 3> path{value{0}, value{1}, value{0}}, expanded = path;
    std::array<std::uint8_t, 1> bits{};
    BOOST_TEST((wi::compress_sparse_proof<3, value>(path, expanded, bits, zero{}) == 1u));
    BOOST_TEST_EQ(bits[0], 5u);
    bits[0] |= 128;
    BOOST_TEST(
        (!wi::expand_sparse_proof<3, value>(std::span(expanded).first(1), bits, path, zero{})));
}

// TOP-TRI-006. Keep byte order intact and reverse only the decisions inside each byte.
struct msb_first {
    using key_type = key;

    bool operator()(key const& path, std::size_t depth) const {
        return ((path[depth / 8] >> (7 - depth % 8)) & 1u) != 0;
    }
};

void orientation(empty_chain const& table) {
    using mirrored = wi::sparse_tree<sum, wi::sparse_parent<branch>, wi::sparse_empty<zero_table>,
                                     wi::sparse_storage<layout>, wi::sparse_bits<msb_first>>;
    std::vector<wi::sparse_slot<sum, narrow>> a(513), b(513);
    layout first{a}, second{b};
    branch v0{&table, false};
    direct low{first, zero_table{&table}, v0};
    mirrored high{second, zero_table{&table}, v0};
    std::vector<direct::frame_type> work(257);
    auto commitment = leaf("left", 3);
    if (!BOOST_TEST(commitment.has_value()))
        return;
    for (auto index : {0u, 7u, 8u, 255u}) {
        key original{}, reflected{};
        original[index / 8] = static_cast<std::uint8_t>(1u << (index % 8));
        reflected[index / 8] = static_cast<std::uint8_t>(128u >> (index % 8));
        low.clear();
        high.clear();
        BOOST_TEST(low.insert_or_assign(original, *commitment, work).has_value());
        BOOST_TEST(high.insert_or_assign(original, *commitment, work).has_value());
        BOOST_TEST(*low.root() != *high.root());
        high.clear();
        BOOST_TEST(high.insert_or_assign(reflected, *commitment, work).has_value());
        BOOST_TEST(*low.root() == *high.root());
        BOOST_TEST(high.at(original) == table[0]);
        BOOST_TEST_EQ(high.size(), 257u);
    }
}

void profiles() {
    auto chain = std::make_unique<empty_chain>();
    auto& table = *chain;
    if (!BOOST_TEST(fill(table).has_value()))
        return;
    orientation(table);
    zero_table empty{&table};
    branch v0{&table, false}, v1{&table, true};
    BOOST_TEST(hex(table[0]) == "af5570f5a1810b7af78caf4bc70a660f0df51e42baf91d4de5b2328de0e83dfc");
    BOOST_TEST(hex(table[256]) ==
               "b1e8e8f2dc3b266452988cfe169aa73be25405eeead02ab5dd6b3c6fd0ca8d67");
    BOOST_TEST(hex(*leaf("left", 0x0102030405060708ULL)) ==
               "923794a920add90252da9a89735dc24f96f6b83d9de1eb1dbd99ea41358daa38");
    for (std::size_t i = 0; i < 256; ++i)
        BOOST_TEST(v1(i + 1, table[i], table[i]) == table[i + 1]);
    auto occupied = *leaf("left", 0);
    BOOST_TEST(occupied != table[0]);
    BOOST_TEST(*v1(1, occupied, occupied) != *v0(1, occupied, occupied));
    for (auto bit : {0u, 7u, 8u, 15u, 16u, 127u, 128u, 254u, 255u}) {
        key address{};
        address[bit / 8] = static_cast<std::uint8_t>(1u << (bit % 8));
        for (unsigned i = 0; i < 256; ++i)
            BOOST_TEST(wi::lsb_path<256>{}(address, i) == (i == bit));
    }
    std::vector<wi::sparse_slot<sum, narrow>> a(513), b(513);
    std::vector<std::optional<sum>> commits(513);
    std::vector<std::array<narrow, 2>> links(513);
    layout left{a}, right{b};
    split other{commits, links};
    direct old{left, empty, v0}, next{right, empty, v1};
    using columns =
        wi::sparse_tree<sum, wi::sparse_parent<branch>, wi::sparse_empty<zero_table>,
                        wi::sparse_storage<split>, boost::intrusive::key_of_value<project>>;
    columns rows{other, empty, v0};
    std::vector<direct::frame_type> scratch(257);
    key address{}, opposite{1}, near{};
    near[31] = 128;
    auto l = *leaf("left", 3), r = *leaf("right", 5);
    for (auto const& entry : {row{address, l}, row{opposite, r}}) {
        BOOST_TEST(rows.insert_or_assign(entry, &row::commitment, scratch).has_value());
        BOOST_TEST(old.insert_or_assign(entry.path, entry.commitment, scratch).has_value());
        BOOST_TEST(next.insert_or_assign(entry.path, entry.commitment, scratch).has_value());
        BOOST_TEST(*old.root() == *rows.root());
    }
    auto root = *old.root(), newer = *next.root();
    BOOST_TEST(hex(root) == "0b37c4a105f9d928c87dfbe9f1329b4e7d41746fe956dfdb33cedce26348dd42");
    BOOST_TEST(hex(newer) == "c7901fd145288ed984460ce100ce23dfea0c00435f01e836b8b2766f964c9a6f");
    BOOST_TEST(root.total == 8 && newer.total == 8);
    BOOST_TEST(old.insert_or_assign(address, *leaf("big", UINT64_MAX), scratch).error() ==
               error::overflow);
    BOOST_TEST(next.root() == newer && old.root() == root);
    auto paths = std::make_unique<std::array<proof, 2>>();
    auto& [path, compare] = *paths;
    BOOST_TEST(old.prove(address, path) == true);
    BOOST_TEST(rows.prove(address, compare) == true && path == compare);
    BOOST_TEST(next.prove(address, compare) == true);
    auto bits = wi::lsb_path<256>{};
    BOOST_TEST(wi::verify_sparse_inclusion<256>(newer, address, l, compare, bits, empty, v1) ==
               true);
    BOOST_TEST(wi::verify_sparse_inclusion<256>(root, address, l, path, bits, empty, v0) == true);
    auto altered = root;
    ++altered.total;
    BOOST_TEST(wi::verify_sparse_inclusion<256>(altered, address, l, path, bits, empty, v0) ==
               false);
    BOOST_TEST(wi::verify_sparse_inclusion<256>(root, opposite, l, path, bits, empty, v0) == false);
    BOOST_TEST(!wi::verify_sparse_inclusion<256>(root, address, l, std::span(path).first(255), bits,
                                                 empty, v0));
    BOOST_TEST(old.prove(near, compare) == false);
    BOOST_TEST(wi::verify_sparse_absence<256>(root, near, compare, bits, empty, v0) == true);
    BOOST_TEST(wi::verify_sparse_inclusion<256>(root, address, l, path, bits, empty, v1) == false);
    BOOST_TEST(old.erase(address, scratch).has_value());
    BOOST_TEST(wi::verify_sparse_update<256>(root, *old.root(), address, l, table[0], path, bits,
                                             v0) == true);
    BOOST_TEST(wi::verify_sparse_update<256>(root, root, address, l, table[0], path, bits, v0) ==
               false);
    path[0].total = UINT64_MAX;
    BOOST_TEST(wi::verify_sparse_inclusion<256>(root, address, l, path, bits, empty, v0).error() ==
               error::overflow);
    old.clear();
    BOOST_TEST(old.insert_or_assign(address, l, scratch).has_value());
    BOOST_TEST(old.insert_or_assign(near, r, scratch).has_value());
    BOOST_TEST_EQ(old.size(), 258u);
    // Python hashlib, pairing the leaves at bit 255 and inserting on the left thereafter.
    BOOST_TEST(hex(*old.root()) ==
               "b7b0bdbda9d3497276834a5fb3ac53543e96b0b69fcac26c1357c369d2386a07");
    BOOST_TEST(old.prove(address, path) == true && path[0] == r);
    BOOST_TEST(old.at(address) == l && old.at(opposite) == table[0]);
    BOOST_TEST(!old.prove(address, std::span(path).first(255)));
    std::vector<sum> excessive(257);
    BOOST_TEST(old.prove(address, excessive).error() == error::invalid_parameters);
    BOOST_TEST(!wi::verify_sparse_inclusion<256>(root, address, l, excessive, bits, empty, v0));
    BOOST_TEST(old.insert_or_assign(address, table[0], scratch).error() ==
               error::invalid_parameters);
    auto encoded = encode(path, empty);
    if (!BOOST_TEST(encoded.has_value()))
        return;
    BOOST_TEST(decode(encoded->bytes(), compare, empty).has_value() && path == compare);
    auto bytes = encoded->bytes();
    BOOST_TEST(!decode(bytes.first(bytes.size() - 1), compare, empty));
    BOOST_TEST(!decode(std::span(encoded->data).first(bytes.size() + 1), compare, empty));
    encoded->data[bytes.size() - 1] = 0;
    BOOST_TEST(!decode(bytes, compare, empty));
    encoded->data[0] = 1;
    encoded->data[1] = 1;
    BOOST_TEST(!decode(bytes, compare, empty));
}
}  // namespace

int main() {
    limits();
    exhaustive();
    profiles();
    return boost::report_errors();
}

template <class Reader>
concept fits_nine = requires(typename Reader::key_type key_value, Reader key_bits, sum node_value,
                             std::span<sum const> path_nodes) {
    typename wi::make_sparse_tree<sum, wi::sparse_depth<9>, wi::sparse_bits<Reader>,
                                  wi::sparse_empty<zero_table>, wi::sparse_parent<branch>>::type;
    wi::verify_sparse_inclusion<9>(node_value, key_value, node_value, path_nodes, key_bits,
                                   zero_table{}, branch{});
};
static_assert(fits_nine<wi::lsb_path<9>>);
static_assert(!fits_nine<wi::lsb_path<8>>);

struct insufficient_storage {
    using value_type = sum;
    using index_type = int;
};
template <class Store>
concept valid_arena = requires {
    typename wi::make_sparse_tree<sum, wi::sparse_storage<Store>, wi::sparse_empty<zero_table>,
                                  wi::sparse_parent<branch>>::type;
};
static_assert(!valid_arena<insufficient_storage>);

struct missing_columns {
    using value_type = sum;
    using index_type = std::uint16_t;
    std::size_t capacity() const noexcept;
};

struct throwing_column : missing_columns {
    bool bound;
    bool valid() const noexcept;
    std::array<index_type, 2>& links(std::size_t) noexcept;
    std::optional<sum>& value(std::size_t);
};

static_assert(!valid_arena<missing_columns>);
static_assert(!valid_arena<throwing_column>);
