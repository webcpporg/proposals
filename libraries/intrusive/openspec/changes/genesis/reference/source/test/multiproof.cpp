// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/multiproof.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>
#include "../example/intrusive/examples/bitcoin/fixture.hpp"
#include "support/checked_main.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <type_traits>
#include <utility>

namespace {
namespace wi = webcpp::intrusive;
namespace btc = example::bitcoin;
using boost::system::result;
using btc::digest;
using node = wi::proof_node<digest>;
using view = wi::multiproof_view<digest>;
constexpr wi::proof_context before{.shape = wi::perfect_tree(8), .domain = 1337, .generation = 1};
constexpr wi::proof_context after{.shape = wi::perfect_tree(8), .domain = 1337, .generation = 2};
constexpr wi::proof_context foreign{.shape = wi::perfect_tree(8), .domain = 100, .generation = 1};
constexpr wi::proof_context smaller{.shape = wi::perfect_tree(4), .domain = 1337, .generation = 1};
static_assert(std::is_same_v<decltype(view{}.targets), std::span<node const>>);
static_assert(std::is_same_v<decltype(view{}.siblings), std::span<node const>>);
static_assert(wi::positioned_parent<decltype(btc::hash_pair), digest>);
static_assert(!wi::positioned_parent<decltype(btc::empty), digest>);

struct snapshot {
    std::array<digest, 15> nodes{};

    void build() {
        for (std::size_t i = 0; i < 8; ++i) {
            nodes[2 * i][0] = static_cast<std::uint8_t>(i + 1);
        }
        rehash();
    }

    void rehash() {
        for (std::size_t step = 2; step <= 8; step *= 2) {
            for (std::size_t i = step - 1; i < nodes.size(); i += 2 * step) {
                auto h = btc::hash_pair(i, nodes[i - (step / 2)], nodes[i + (step / 2)]);
                if (!BOOST_TEST(h)) {
                    return;
                }
                nodes[i] = *h;
            }
        }
    }

    result<digest> operator()(std::size_t i) const {
        if (i >= nodes.size()) {
            return wi::error::missing_node;
        }
        return nodes[i];
    }

    [[nodiscard]] digest root() const { return nodes[7]; }
};

// Present each subset in descending order to test canonical target ordering.
std::span<std::size_t> select_positions(unsigned mask, std::array<std::size_t, 8>& indices) {
    std::size_t count = 0;
    for (std::size_t i = indices.size(); i > 0; --i) {
        if ((mask & (1u << (i - 1))) != 0u) {
            indices[count++] = 2 * (i - 1);
        }
    }
    return std::span(indices).first(count);
}

void check_targets(snapshot const& tree, view const& proof, std::span<std::size_t const> selected) {
    if (!BOOST_TEST(proof.targets.size() == selected.size())) {
        return;
    }
    for (std::size_t i = 0; i < selected.size(); ++i) {
        auto const leaf = selected[selected.size() - 1 - i];
        BOOST_TEST(proof.targets[i].position == leaf && proof.targets[i].value == tree.nodes[leaf]);
    }
}

void generation() {
    snapshot tree;
    tree.build();
    std::array<node, 8> buffer{};
    std::array<std::size_t, 8> indices{};
    for (unsigned mask = 1; mask < 256; ++mask) {
        auto const selected = select_positions(mask, indices);
        auto proof = wi::make_multiproof(before, selected, tree, std::span(buffer));
        if (!BOOST_TEST(proof)) {
            return;
        }
        check_targets(tree, *proof, selected);
        BOOST_TEST(proof->size() <= 8);
        BOOST_TEST(proof->siblings.empty() == (mask == 255));
        std::size_t calls = 0;
        auto checked = [&](std::size_t position, digest const& l, digest const& r) {
            ++calls;
            BOOST_TEST(l == tree.nodes[*before.shape.left(position)] &&
                       r == tree.nodes[*before.shape.right(position)]);
            return btc::hash_pair(position, l, r);
        };
        auto valid = wi::verify_multiproof(tree.root(), before, *proof, checked);
        BOOST_TEST(valid && *valid);
        BOOST_TEST_EQ(calls, proof->size() - 1);
        auto invalid = wi::verify_multiproof(digest{}, before, *proof, btc::hash_pair);
        BOOST_TEST(invalid && !*invalid);
        auto const too_small = std::span(buffer).first(proof->size() - 1);
        BOOST_TEST(wi::make_multiproof(before, selected, tree, too_small).error() ==
                   wi::error::insufficient_capacity);
    }
}

void malformed() {
    snapshot tree;
    tree.build();
    std::array<node, 8> out{};
    using positions = std::array<std::size_t, 2>;
    for (auto bad : {positions{2, 2}, positions{2, 1}, positions{0, 16}}) {
        BOOST_TEST(!wi::make_multiproof(before, bad, tree, std::span(out)));
    }
    BOOST_TEST(!wi::make_multiproof(before, {}, tree, std::span(out)));
    auto fail = [](std::size_t) -> result<digest> { return wi::error::missing_node; };
    BOOST_TEST(wi::make_multiproof(before, positions{0, 2}, fail, std::span(out)).error() ==
               wi::error::missing_node);
    auto p = wi::make_multiproof(before, positions{2, 0}, tree, std::span(out));
    if (!BOOST_TEST(p && p->size() == 4)) {
        return;
    }
    BOOST_TEST(p->siblings[0].position == 5 && p->siblings[1].position == 11);
    for (auto const context : {after, foreign, smaller}) {
        BOOST_TEST(wi::verify_multiproof(tree.root(), context, *p, btc::hash_pair).error() ==
                   wi::error::stale);
    }
    auto bad_parent = [](std::size_t, digest const&, digest const&) -> result<digest> {
        return wi::error::invalid_state;
    };
    BOOST_TEST(wi::verify_multiproof(tree.root(), before, *p, bad_parent).error() ==
               wi::error::invalid_state);
    auto broken = *p;
    broken.siblings = broken.siblings.first(1);
    BOOST_TEST(!wi::verify_multiproof(tree.root(), before, broken, btc::hash_pair));
    broken.siblings = std::span(out).subspan(2, 3);
    BOOST_TEST(!wi::verify_multiproof(tree.root(), before, broken, btc::hash_pair));
    std::swap(out[2], out[3]);
    BOOST_TEST(!wi::verify_multiproof(tree.root(), before, *p, btc::hash_pair));
    std::swap(out[2], out[3]);
    out[2].position = 1;
    BOOST_TEST(!wi::verify_multiproof(tree.root(), before, *p, btc::hash_pair));
    out[0].position = 2;
    BOOST_TEST(!wi::verify_multiproof(tree.root(), before, *p, btc::hash_pair));
}

void transforms() {
    snapshot tree;
    tree.build();
    std::array<node, 8> a{};
    std::array<node, 8> b{};
    std::array<node, 8> c{};
    std::array<node, 8> d{};
    std::array<node, 8> e{};
    constexpr std::array<std::size_t, 2> left{0, 2};
    constexpr std::array<std::size_t, 2> right{2, 12};
    auto p = wi::make_multiproof(before, left, tree, std::span(a));
    auto q = wi::make_multiproof(before, right, tree, std::span(b));
    if (!BOOST_TEST(p && q)) {
        return;
    }
    auto united = wi::merge_proofs(tree.root(), before, *p, *q, btc::hash_pair, std::span(c));
    if (!BOOST_TEST(united && united->targets.size() == 3)) {
        return;
    }
    auto verified = wi::verify_multiproof(tree.root(), before, *united, btc::hash_pair);
    BOOST_TEST(verified && *verified);
    auto extracted =
        wi::extract_proof(tree.root(), before, *united, left, btc::hash_pair, std::span(d));
    if (!BOOST_TEST(extracted)) {
        return;
    }
    BOOST_TEST(std::ranges::equal(p->targets, extracted->targets) &&
               std::ranges::equal(p->siblings, extracted->siblings));
    BOOST_TEST(
        !wi::extract_proof(tree.root(), before, *extracted, right, btc::hash_pair, std::span(e)));
    auto stale = *q;
    stale.context = after;
    BOOST_TEST(
        wi::merge_proofs(tree.root(), before, *p, stale, btc::hash_pair, std::span(e)).error() ==
        wi::error::stale);
    auto duplicates = std::array{a[1], a[0], a[0]};
    view const unordered{.context = before, .targets = duplicates, .siblings = p->siblings};
    auto normalized = wi::normalize_proof(before, unordered, std::span(d));
    if (!BOOST_TEST(normalized)) {
        return;
    }
    auto twice = wi::normalize_proof(before, *normalized, std::span(e));
    BOOST_TEST(twice && std::ranges::equal(p->targets, twice->targets) &&
               std::ranges::equal(p->siblings, twice->siblings));
    duplicates[1].value[0] ^= 1u;
    BOOST_TEST(wi::normalize_proof(before, unordered, std::span(e)).error() == wi::error::conflict);
    b[1].value[0] ^= 1u;
    BOOST_TEST(!wi::merge_proofs(tree.root(), before, *p, *q, btc::hash_pair, std::span(e)));
}

void update() {
    snapshot tree;
    tree.build();
    snapshot changed = tree;
    changed.nodes[2][0] = 42;
    changed.nodes[12][0] = 43;
    changed.rehash();
    std::array<node, 8> a{};
    std::array<node, 8> b{};
    std::array<node, 8> scratch{};
    std::array<node, 8> output{};
    constexpr std::array<std::size_t, 2> retained{2, 4};
    constexpr std::array<std::size_t, 2> modified{12, 2};
    auto keep = wi::make_multiproof(before, retained, tree, std::span(a));
    auto edit = wi::make_multiproof(before, modified, tree, std::span(b));
    if (!BOOST_TEST(keep && edit)) {
        return;
    }
    node const first{.position = 2, .value = changed.nodes[2]};
    node const second{.position = 12, .value = changed.nodes[12]};
    std::array replacements{first, second};
    auto ok =
        wi::verify_update(tree.root(), changed.root(), before, *edit, replacements, btc::hash_pair);
    auto bad =
        wi::verify_update(digest{}, changed.root(), before, *edit, replacements, btc::hash_pair);
    auto other =
        wi::verify_update(tree.root(), digest{}, before, *edit, replacements, btc::hash_pair);
    BOOST_TEST(ok && *ok && bad && !*bad && other && !*other);
    auto refreshed =
        wi::update_proof(tree.root(), changed.root(), before, after, *keep, *edit, replacements,
                         btc::hash_pair, std::span(scratch), std::span(output));
    if (!BOOST_TEST(refreshed)) {
        return;
    }
    auto check = wi::verify_multiproof(changed.root(), after, *refreshed, btc::hash_pair);
    BOOST_TEST(check && *check && refreshed->targets.front().value == changed.nodes[2]);
    auto old = wi::verify_multiproof(tree.root(), before, *keep, btc::hash_pair);
    BOOST_TEST(old && *old);
    BOOST_TEST(!wi::update_proof(tree.root(), digest{}, before, after, *keep, *edit, replacements,
                                 btc::hash_pair, std::span(scratch), std::span(output)));
    BOOST_TEST(!wi::update_proof(tree.root(), changed.root(), before, foreign, *keep, *edit,
                                 replacements, btc::hash_pair, std::span(scratch),
                                 std::span(output)));
    std::swap(replacements[0], replacements[1]);
    BOOST_TEST(!wi::verify_update(tree.root(), changed.root(), before, *edit, replacements,
                                  btc::hash_pair));
}
}  // namespace

namespace {
// G10. A client can overload the address operator for records of its value type.
struct payload {
    unsigned number;
    bool operator==(payload const&) const = default;
};

template <class Record>
    requires std::same_as<decltype(Record::value), payload>
constexpr auto operator&(Record const& item) {
    return item.value.number != 0 ? std::addressof(item) : nullptr;
}

void record_addresses() {
    using record = wi::proof_node<payload>;
    using proof = wi::multiproof_view<payload>;
    constexpr wi::proof_context singleton{
        .shape = wi::perfect_tree(1),
        .domain = 1,
        .generation = 1,
    };
    constexpr std::array target{record{.position = 0, .value = {0}}};
    auto const sum = [](std::size_t, payload left, payload right) -> result<payload> {
        return payload{left.number + right.number};
    };
    static_assert(&target[0] == nullptr);
    proof const one{.context = singleton, .targets = target, .siblings = {}};
    BOOST_TEST(wi::validate_multiproof(singleton, one));
    BOOST_TEST(wi::verify_multiproof(payload{0}, singleton, one, sum) == true);

    constexpr wi::proof_context pair{.shape = wi::perfect_tree(2), .domain = 1, .generation = 1};
    constexpr std::array repeated{target[0], target[0], record{.position = 2, .value = {0}}};
    std::array<record, 3> output{};
    proof const duplicates{.context = pair, .targets = repeated, .siblings = {}};
    auto const normalized = wi::normalize_proof(pair, duplicates, std::span(output));
    BOOST_TEST(normalized && normalized->targets.size() == 2 &&
               normalized->targets[0] == repeated[0] && normalized->targets[1] == repeated[2]);
}

// G09 and G11. Each bit represents one leaf. The tables give subtree and parent
// membership at every in-order position, independently of the navigation routines.
void all_small_unions() {
    using record = wi::proof_node<unsigned>;
    using proof = wi::multiproof_view<unsigned>;
    constexpr std::array<unsigned, 7> subtree{1, 3, 2, 15, 4, 12, 8};
    constexpr std::array<unsigned, 7> parent{3, 15, 3, 0, 12, 15, 12};
    std::array<std::array<record, 4>, 16> records{};
    std::array<proof, 16> covers{};
    for (unsigned mask = 1; mask < covers.size(); ++mask) {
        auto const buffer = std::span(records[mask]);
        std::size_t count = 0;
        for (std::size_t i = 0; i < subtree.size(); i += 2) {
            if ((subtree[i] & mask) != 0) {
                buffer[count++] = {.position = i, .value = subtree[i]};
            }
        }
        auto const targets = buffer.first(count);
        for (std::size_t i = 0; i < subtree.size(); ++i) {
            if ((subtree[i] & mask) == 0 && (parent[i] & mask) != 0) {
                buffer[count++] = {.position = i, .value = subtree[i]};
            }
        }
        covers[mask] = {
            .context = smaller,
            .targets = targets,
            .siblings = buffer.first(count).subspan(targets.size()),
        };
    }
    auto const join = [](std::size_t, unsigned left, unsigned right) -> result<unsigned> {
        return left | right;
    };
    for (unsigned a = 1; a < covers.size(); ++a) {
        for (unsigned b = 1; b < covers.size(); ++b) {
            std::array<record, 4> output{};
            auto const merged =
                wi::merge_proofs(15u, smaller, covers[a], covers[b], join, std::span(output));
            auto const& expected = covers[a | b];
            BOOST_TEST(merged && std::ranges::equal(merged->targets, expected.targets) &&
                       std::ranges::equal(merged->siblings, expected.siblings));
        }
    }
}

// A non-injective test combiner makes conflicting, explicitly supplied statements
// observable without modifying either source or relying on cryptographic behavior.
void conflicting_statements() {
    using record = wi::proof_node<unsigned>;
    using cover = wi::multiproof_view<unsigned>;
    constexpr wi::proof_context identity{
        .shape = wi::perfect_tree(2),
        .domain = 41,
        .generation = 8,
    };
    std::array first{record{.position = 0, .value = 2}, record{.position = 2, .value = 3}};
    std::array second{record{.position = 2, .value = 4}, record{.position = 0, .value = 1}};
    std::array<record, 2> output{};
    cover const a{
        .context = identity,
        .targets = std::span(first).first(1),
        .siblings = std::span(first).last(1),
    };
    cover const b{
        .context = identity,
        .targets = std::span(second).first(1),
        .siblings = std::span(second).last(1),
    };
    auto sum = [](std::size_t, unsigned l, unsigned r) -> result<unsigned> { return l + r; };
    auto left = wi::verify_multiproof(5u, identity, a, sum);
    auto right = wi::verify_multiproof(5u, identity, b, sum);
    BOOST_TEST(left && *left && right && *right);
    auto const combined = wi::merge_proofs(5u, identity, a, b, sum, std::span(output));
    BOOST_TEST(combined.error() == wi::error::conflict);
}

// Ordered boundary lookup also has a contract for incomplete inputs.
void boundary_records() {
    using node = wi::proof_node<unsigned>;
    std::array first{node{.position = 1, .value = 0}, node{.position = 3, .value = 9}};
    std::array second{
        node{.position = 1, .value = 0},
        node{.position = 3, .value = 8},
        node{.position = 5, .value = 7},
    };
    auto const lookup = [](std::span<node const> a, std::span<node const> b, std::size_t position) {
        return wi::detail::read_boundary<unsigned>(a, b, position);
    };
    BOOST_TEST(lookup(first, {}, 3) == 9u);
    BOOST_TEST(lookup(first, second, 5) == 7u);
    BOOST_TEST(lookup(first, second, 1) == 0u);
    BOOST_TEST(lookup(first, second, 3).error() == wi::error::conflict);
    BOOST_TEST(lookup(first, second, 2).error() == wi::error::missing_node);
    BOOST_TEST(lookup({}, {}, 0).error() == wi::error::missing_node);
}
}  // namespace

namespace {
void run_tests() {
    boundary_records();
    record_addresses();
    all_small_unions();
    conflicting_statements();
    generation();
    malformed();
    transforms();
    update();
}
}  // namespace

int main() {
    return webcpp::test::checked_main(run_tests);
}
