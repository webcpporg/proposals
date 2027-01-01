// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/multiproof.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>
#include "../example/intrusive/examples/bitcoin/fixture.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>

namespace {
namespace wi = webcpp::intrusive;
namespace btc = example::bitcoin;
using boost::system::result;
using btc::digest;
using node = wi::proof_node<digest>;
using view = wi::multiproof_view<digest>;
constexpr wi::proof_context before{wi::perfect_tree(8), 1337, 1};
constexpr wi::proof_context after{wi::perfect_tree(8), 1337, 2};
constexpr wi::proof_context foreign{wi::perfect_tree(8), 100, 1};
constexpr wi::proof_context smaller{wi::perfect_tree(4), 1337, 1};
static_assert(std::is_same_v<decltype(view{}.targets), std::span<node const>>);
static_assert(std::is_same_v<decltype(view{}.siblings), std::span<node const>>);
static_assert(wi::positioned_parent<decltype(btc::hash_pair), digest>);
static_assert(!wi::positioned_parent<decltype(btc::empty), digest>);

struct snapshot {
    std::array<digest, 15> nodes{};

    void build() {
        for (std::size_t i = 0; i < 8; ++i)
            nodes[2 * i][0] = static_cast<std::uint8_t>(i + 1);
        rehash();
    }

    void rehash() {
        for (std::size_t step = 2; step <= 8; step *= 2)
            for (std::size_t i = step - 1; i < nodes.size(); i += 2 * step) {
                auto h = btc::hash_pair(i, nodes[i - step / 2], nodes[i + step / 2]);
                if (!BOOST_TEST(h))
                    return;
                nodes[i] = *h;
            }
    }

    result<digest> operator()(std::size_t i) const {
        if (i >= nodes.size())
            return wi::error::missing_node;
        return nodes[i];
    }

    digest root() const { return nodes[7]; }
};

void generation() {
    snapshot tree;
    tree.build();
    std::array<node, 8> buffer{};
    std::array<std::size_t, 8> indices{};
    for (unsigned mask = 1; mask < 256; ++mask) {
        std::size_t count = 0;
        for (unsigned i = 8; i > 0; --i)
            if (mask & (1u << (i - 1)))
                indices[count++] = 2 * (i - 1);
        auto selected = std::span(indices).first(count);
        auto proof = wi::make_multiproof(before, selected, tree, std::span(buffer));
        if (!BOOST_TEST(proof))
            return;
        BOOST_TEST_EQ(proof->targets.size(), count);
        BOOST_TEST(proof->size() <= 8);
        BOOST_TEST(proof->siblings.empty() == (mask == 255));
        for (std::size_t i = 0; i < count; ++i) {
            auto leaf = indices[count - 1 - i];
            BOOST_TEST(proof->targets[i].position == leaf &&
                       proof->targets[i].value == tree.nodes[leaf]);
        }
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
        auto too_small = std::span(buffer).first(proof->size() - 1);
        BOOST_TEST(wi::make_multiproof(before, selected, tree, too_small).error() ==
                   wi::error::insufficient_capacity);
    }
}

void malformed() {
    snapshot tree;
    tree.build();
    std::array<node, 8> out{};
    using positions = std::array<std::size_t, 2>;
    for (auto bad : {positions{2, 2}, positions{2, 1}, positions{0, 16}})
        BOOST_TEST(!wi::make_multiproof(before, bad, tree, std::span(out)));
    BOOST_TEST(!wi::make_multiproof(before, {}, tree, std::span(out)));
    auto fail = [](std::size_t) -> result<digest> { return wi::error::missing_node; };
    BOOST_TEST(wi::make_multiproof(before, positions{0, 2}, fail, std::span(out)).error() ==
               wi::error::missing_node);
    auto p = wi::make_multiproof(before, positions{2, 0}, tree, std::span(out));
    if (!BOOST_TEST(p && p->size() == 4))
        return;
    BOOST_TEST(p->siblings[0].position == 5 && p->siblings[1].position == 11);
    for (auto context : {after, foreign, smaller})
        BOOST_TEST(wi::verify_multiproof(tree.root(), context, *p, btc::hash_pair).error() ==
                   wi::error::stale);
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
    std::array<node, 8> a{}, b{}, c{}, d{}, e{};
    std::array<std::size_t, 2> left{0, 2}, right{2, 12};
    auto p = wi::make_multiproof(before, left, tree, std::span(a));
    auto q = wi::make_multiproof(before, right, tree, std::span(b));
    if (!BOOST_TEST(p && q))
        return;
    auto united = wi::merge_proofs(tree.root(), before, *p, *q, btc::hash_pair, std::span(c));
    if (!BOOST_TEST(united && united->targets.size() == 3))
        return;
    auto verified = wi::verify_multiproof(tree.root(), before, *united, btc::hash_pair);
    BOOST_TEST(verified && *verified);
    auto extracted =
        wi::extract_proof(tree.root(), before, *united, left, btc::hash_pair, std::span(d));
    if (!BOOST_TEST(extracted))
        return;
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
    view unordered{before, duplicates, p->siblings};
    auto normalized = wi::normalize_proof(before, unordered, std::span(d));
    if (!BOOST_TEST(normalized))
        return;
    auto twice = wi::normalize_proof(before, *normalized, std::span(e));
    BOOST_TEST(twice && std::ranges::equal(p->targets, twice->targets) &&
               std::ranges::equal(p->siblings, twice->siblings));
    duplicates[1].value[0] ^= 1;
    BOOST_TEST(wi::normalize_proof(before, unordered, std::span(e)).error() == wi::error::conflict);
    b[1].value[0] ^= 1;
    BOOST_TEST(!wi::merge_proofs(tree.root(), before, *p, *q, btc::hash_pair, std::span(e)));
}

void update() {
    snapshot tree;
    tree.build();
    snapshot changed = tree;
    changed.nodes[2][0] = 42;
    changed.nodes[12][0] = 43;
    changed.rehash();
    std::array<node, 8> a{}, b{}, scratch{}, output{};
    std::array<std::size_t, 2> retained{2, 4}, modified{12, 2};
    auto keep = wi::make_multiproof(before, retained, tree, std::span(a));
    auto edit = wi::make_multiproof(before, modified, tree, std::span(b));
    if (!BOOST_TEST(keep && edit))
        return;
    std::array replacements{node{2, changed.nodes[2]}, node{12, changed.nodes[12]}};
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
    if (!BOOST_TEST(refreshed))
        return;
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
// A non-injective test combiner makes conflicting, explicitly supplied statements
// observable without modifying either source or relying on cryptographic behavior.
void conflicting_statements() {
    using record = wi::proof_node<unsigned>;
    using cover = wi::multiproof_view<unsigned>;
    constexpr wi::proof_context identity{wi::perfect_tree(2), 41, 8};
    std::array first{record{0, 2}, record{2, 3}};
    std::array second{record{2, 4}, record{0, 1}};
    std::array<record, 2> output{};
    cover a{identity, std::span(first).first(1), std::span(first).last(1)};
    cover b{identity, std::span(second).first(1), std::span(second).last(1)};
    auto sum = [](std::size_t, unsigned l, unsigned r) -> result<unsigned> { return l + r; };
    auto left = wi::verify_multiproof(5u, identity, a, sum);
    auto right = wi::verify_multiproof(5u, identity, b, sum);
    BOOST_TEST(left && *left && right && *right);
    auto combined = wi::merge_proofs(5u, identity, a, b, sum, std::span(output));
    BOOST_TEST(combined.error() == wi::error::conflict);
}

}  // namespace

int main() {
    conflicting_statements();
    generation();
    malformed();
    transforms();
    update();
    return boost::report_errors();
}
