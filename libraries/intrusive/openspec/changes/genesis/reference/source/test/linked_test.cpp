// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/linked_tree.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/intrusive/bs_set_hook.hpp>
#include <boost/intrusive/options.hpp>
#include <boost/intrusive/trivial_value_traits.hpp>

#if defined(WEBCPP_TARGET_NATIVE)
#include <boost/interprocess/offset_ptr.hpp>
#endif

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <memory>
#include <ranges>
#include <string>
#include <type_traits>
#include <utility>

namespace {
namespace bi = boost::intrusive;
namespace wi = webcpp::intrusive;
using enum wi::child_side;
using enum wi::walk_order;

struct plain_record : bi::bs_set_base_hook<> {};

using default_hook = bi::base_hook<bi::bs_set_base_hook<>>;
using default_count = bi::size_type<std::size_t>;
using small_count = bi::size_type<std::uint8_t>;
using default_tree = wi::make_linked_tree<plain_record>::type;

template <class Tree>
concept borrows_temporary = requires(Tree&& tree_value) { std::move(tree_value).begin(); };
template <class Tree>
concept borrows_traits = requires(Tree&& tree_value) { std::move(tree_value).get_value_traits(); };
static_assert(!borrows_temporary<default_tree> && !borrows_traits<default_tree>);

// BST-002 and BST-003. The canonical type includes just the chosen traits and count.
static_assert(std::same_as<default_tree,
                           wi::make_linked_tree<plain_record, default_hook, default_count>::type>);
static_assert(std::same_as<default_tree, wi::make_linked_tree<plain_record, small_count,
                                                              default_count, default_hook>::type>);
static_assert(std::same_as<wi::make_linked_tree<plain_record, small_count, default_hook>::type,
                           wi::make_linked_tree<plain_record, default_hook, small_count>::type>);
static_assert(std::same_as<wi::linked_tree<plain_record, small_count>::size_type, std::uint8_t>);
template <class T, class... Options>
concept accepts_options = requires { typename wi::linked_tree<T, Options...>; };

struct unsafe_record : bi::bs_set_base_hook<bi::link_mode<bi::normal_link>> {};

static_assert(!accepts_options<unsafe_record>);
static_assert(!accepts_options<plain_record, bi::size_type<bool>>);
static_assert(!accepts_options<plain_record, bi::size_type<std::int32_t>>);
static_assert(!accepts_options<plain_record, bi::compare<std::less<>>>);

struct tree_tag {};

using tag_hook = bi::bs_set_base_hook<bi::tag<tree_tag>>;
using link_hook = bi::bs_set_member_hook<>;

struct record : tag_hook {
    link_hook links;
    char letter;

    explicit record(char value) : letter(value) {}

    record(record const&) = delete;
    record& operator=(record const&) = delete;
};

using member_tree = wi::linked_tree<record, bi::member_hook<record, link_hook, &record::links>>;
using tagged_tree = wi::linked_tree<record, bi::base_hook<tag_hook>>;
static_assert(std::ranges::forward_range<member_tree const>);
static_assert(!std::ranges::bidirectional_range<member_tree>);
static_assert(std::same_as<std::ranges::range_reference_t<member_tree>, record&>);
static_assert(std::same_as<std::ranges::range_reference_t<member_tree const>, record const&>);
static_assert(!std::movable<member_tree>);
static_assert(!std::copy_constructible<record>);
template <class T>
concept dangling_walk = requires(T&& value) { std::move(value).walk(preorder); };
static_assert(!dangling_walk<member_tree>);

// LNK-001..002, LNK-004..009 and TOP-TRE-003..004.
template <class Tree>
std::string order_of(Tree const& tree, wi::walk_order order) {
    std::string result;
    for (auto const& item : tree.walk(order))
        result.push_back(item.letter);
    return result;
}

void memberships() {
    record r('R'), x('X'), y('Y'), a('A'), b('B'), c('C'), d('D');
    member_tree first, second;
    tagged_tree other;
    BOOST_TEST(first.empty());
    BOOST_TEST(first.begin() == first.end());
    BOOST_TEST(first.link_root(r));
    BOOST_TEST(first.link(r, right, y));
    BOOST_TEST_EQ(order_of(first, inorder), "RY");
    BOOST_TEST(first.link(r, left, x));
    BOOST_TEST(first.link(x, left, a));
    BOOST_TEST(first.link(x, right, b));
    BOOST_TEST(first.link(y, left, c));
    BOOST_TEST(first.link(y, right, d));
    BOOST_TEST_EQ(first.size(), 7U);
    BOOST_TEST_EQ(order_of(first, preorder), "RXABYCD");
    BOOST_TEST_EQ(order_of(first, inorder), "AXBRCYD");
    BOOST_TEST_EQ(order_of(first, postorder), "ABXCDYR");
    BOOST_TEST(first.root() == &r);
    BOOST_TEST(first.parent(r) == nullptr);
    BOOST_TEST(first.parent(a) == &x);
    BOOST_TEST(first.child(x, right) == &b);
    BOOST_TEST(first.child(b, right) == nullptr);
    auto itr = first.iterator_to(x);
    auto copy = itr;
    BOOST_TEST(std::addressof(*itr++) == &x);
    BOOST_TEST(std::addressof(*itr) == &a);
    BOOST_TEST(std::addressof(*copy) == &x);
    BOOST_TEST(std::as_const(first).iterator_to(y) ==
               std::ranges::find(std::as_const(first), 'Y', &record::letter));
    BOOST_TEST(other.link_root(r));
    BOOST_TEST(other.link(r, left, x));
    auto other_it = other.iterator_to(x);
    BOOST_TEST(first.link(a, left, r).error() == wi::error::cycle);
    BOOST_TEST(first.link(a, left, c).error() == wi::error::already_linked);
    BOOST_TEST(second.link_root(x).error() == wi::error::already_linked);
    BOOST_TEST(second.unlink_subtree(x).error() == wi::error::wrong_owner);
    BOOST_TEST(second.iterator_to(x) == second.end());
    BOOST_TEST(first.link(a, static_cast<wi::child_side>(99), x).error() ==
               wi::error::invalid_parameters);
    BOOST_TEST_EQ(order_of(first, preorder), "RXABYCD");
    BOOST_TEST(second.empty());
    auto removed = first.unlink_subtree(x);
    BOOST_TEST(removed && *removed == 3);
    BOOST_TEST_EQ(order_of(first, preorder), "RYCD");
    BOOST_TEST_EQ(first.size(), 4U);
    BOOST_TEST(!x.links.is_linked() && !a.links.is_linked() && !b.links.is_linked());
    BOOST_TEST(x.is_linked() && std::addressof(*other_it) == &x);
    BOOST_TEST(first.link(r, right, b).error() == wi::error::conflict);
    BOOST_TEST(first.link_root(b).error() == wi::error::conflict);
    BOOST_TEST(!b.links.is_linked());
    BOOST_TEST(second.link_root(x));
    BOOST_TEST(first.link(x, left, a).error() == wi::error::wrong_owner);
    BOOST_TEST(!first.contains(x));
    BOOST_TEST(second.contains(x));
    BOOST_TEST(first.unlink_subtree(r));
    BOOST_TEST(first.root() == nullptr);
    second.clear();
    other.clear();
    BOOST_TEST(!x.is_linked() && !x.links.is_linked());
    {
        member_tree new_index;
        BOOST_TEST(new_index.link_root(x));
    }
    BOOST_TEST(!x.links.is_linked());
}

// LNK-003, BST-004 and BST-005. The only embedded state is the legacy record.
struct legacy_record {
    legacy_record* up{};
    legacy_record* first{};
    legacy_record* second{};
    char letter{};
};

struct legacy_traits {
    using node = legacy_record;
    using node_ptr = node*;
    using const_node_ptr = node const*;

    static node_ptr get_parent(const_node_ptr p) { return p->up; }

    static node_ptr get_left(const_node_ptr p) { return p->first; }

    static node_ptr get_right(const_node_ptr p) { return p->second; }

    static void set_parent(node_ptr p, node_ptr v) { p->up = v; }

    static void set_left(node_ptr p, node_ptr v) { p->first = v; }

    static void set_right(node_ptr p, node_ptr v) { p->second = v; }
};

using legacy_values = bi::trivial_value_traits<legacy_traits, bi::safe_link>;

struct counting_traits : legacy_values {
    std::size_t* accesses;

    explicit counting_traits(std::size_t& value) : accesses(&value) {}

    const_pointer to_value_ptr(const_node_ptr p) const {
        ++*accesses;
        return p;
    }

    pointer to_value_ptr(node_ptr p) const {
        ++*accesses;
        return p;
    }
};

void traits() {
    legacy_record a{.letter = 'A'}, b{.letter = 'B'};
    std::size_t reads = 0;
    wi::linked_tree<legacy_record, bi::value_traits<counting_traits>> legacy{
        counting_traits(reads)};
    BOOST_TEST(legacy.link_root(a));
    BOOST_TEST(legacy.link(a, right, b));
    BOOST_TEST_EQ(order_of(legacy, inorder), "AB");
    BOOST_TEST(reads >= 2);
    BOOST_TEST(&*legacy.begin() == &a);
    auto const& converter = legacy.get_value_traits();
    auto pointer = converter.to_value_ptr(converter.to_node_ptr(a));
    auto const_pointer = converter.to_value_ptr(converter.to_node_ptr(std::as_const(a)));
    static_assert(std::same_as<decltype(pointer), legacy_record*>);
    static_assert(std::same_as<decltype(const_pointer), legacy_record const*>);
    BOOST_TEST(pointer == &a && const_pointer == &a);
    legacy.clear();
    BOOST_TEST(a.up == nullptr && b.up == nullptr && a.second == nullptr);
#if defined(WEBCPP_TARGET_NATIVE)
    using offset_hook =
        bi::bs_set_base_hook<bi::void_pointer<boost::interprocess::offset_ptr<void>>>;

    struct offset_value : offset_hook {};

    offset_value v, w;
    wi::linked_tree<offset_value> offset_tree;
    BOOST_TEST(offset_tree.link_root(v));
    BOOST_TEST(offset_tree.link(v, left, w));
    BOOST_TEST(&*std::next(offset_tree.begin()) == &w);
    BOOST_TEST(offset_tree.unlink_subtree(w));
    BOOST_TEST(!w.is_linked());
#endif
}

void count_limit() {
    std::array<plain_record, 256> values;
    wi::linked_tree<plain_record, small_count> tree;
    BOOST_TEST(tree.link_root(values.front()));
    for (std::size_t i = 1; i < 255; ++i)
        BOOST_TEST(tree.link(values[i - 1], left, values[i]));
    BOOST_TEST(tree.size() == tree.max_size());
    BOOST_TEST(tree.link(values[254], left, values.back()).error() == wi::error::overflow);
    BOOST_TEST(!values.back().is_linked());
    BOOST_TEST_EQ(std::ranges::distance(tree.walk(postorder)), 255);
    tree.clear();
    BOOST_TEST(std::ranges::none_of(values, [](auto const& value) { return value.is_linked(); }));
}
}  // namespace

int main() {
    memberships();
    traits();
    count_limit();
    return boost::report_errors();
}
