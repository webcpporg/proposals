// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** External binary links with stable ordinals and iterative traversals. */
#ifndef WEBCPP_INTRUSIVE_LINKED_TREE_HPP
#define WEBCPP_INTRUSIVE_LINKED_TREE_HPP

#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/error.hpp>

#include <boost/intrusive/bs_set.hpp>
#include <boost/intrusive/bs_set_hook.hpp>
#include <boost/intrusive/bstree_algorithms.hpp>
#include <boost/intrusive/link_mode.hpp>
#include <boost/intrusive/options.hpp>
#include <boost/iterator/iterator_facade.hpp>
#include <boost/system/result.hpp>

#include <concepts>
#include <cstddef>
#include <iterator>
#include <limits>
#include <memory>
#include <ranges>
#include <type_traits>
#include <utility>

namespace webcpp::intrusive {

/**
    Choose a fixed slot of a binary parent.

    The slots are independent. Linking a right child to an empty parent leaves its left slot vacant.
*/
enum class child_side {
    /** Select the left child, visited before the right subtree. */
    left,
    /** Select the right child, even when the left slot is vacant. */
    right,
};

/**
    Choose when to visit a record relative to its two subtrees.

    All orders descend through the left slot before the right slot. Vacant slots are skipped.
*/
enum class walk_order {
    /** Visit the parent before both subtrees. */
    preorder,
    /** Visit the parent after the left subtree and before the right subtree. */
    inorder,
    /** Visit the parent after both subtrees. */
    postorder,
};

namespace detail {
/** Only options with observable effects on a positional tree are accepted. */
template <class Option>
inline constexpr bool link_option = false;
/** Select a base hook. */
template <class Hook>
inline constexpr bool link_option<boost::intrusive::base_hook<Hook>> = true;
/** Select a member hook. */
template <class Value, class Hook, Hook Value::* Member>
inline constexpr bool link_option<boost::intrusive::member_hook<Value, Hook, Member>> = true;
/** Select application conversions. */
template <class Traits>
inline constexpr bool link_option<boost::intrusive::value_traits<Traits>> = true;
/** Select a bounded count. */
template <class Size>
inline constexpr bool link_option<boost::intrusive::size_type<Size>> = true;

/** Check the resolved configuration after Boost handles repetitions and defaults. */
template <class Traits, class Size>
concept safe_binary_links = std::unsigned_integral<Size> && !std::same_as<Size, bool> &&
                            std::same_as<Size, std::remove_cv_t<Size>> &&
                            Traits::link_mode == boost::intrusive::safe_link &&
                            requires(Traits const& value_map, Traits::value_type& item_value,
                                     Traits::value_type const& const_item) {
                                {
                                    value_map.to_node_ptr(item_value)
                                } -> std::same_as<typename Traits::node_traits::node_ptr>;
                                {
                                    value_map.to_node_ptr(const_item)
                                } -> std::same_as<typename Traits::node_traits::const_node_ptr>;
                                {
                                    value_map.to_value_ptr(value_map.to_node_ptr(item_value))
                                } -> std::same_as<typename Traits::pointer>;
                                {
                                    value_map.to_value_ptr(value_map.to_node_ptr(const_item))
                                } -> std::same_as<typename Traits::const_pointer>;
                            };

/** Use the public Boost factory purely for resolving options. */
template <class Value, class... Options>
using link_defaults = boost::intrusive::make_bs_set<Value, Options...>::type;
}  // namespace detail

/**
    Organize caller-owned records by explicit left and right links.

    Use `linked_tree` to select hooks through Boost.Intrusive options. This implementation keeps the
    resolved value traits, root link and record count. The caller determines placement with
    `link_root` and `link`. Insertion performs no key comparisons, rotations or allocation.

    A hook can participate in only one index at a time. Keep each linked record alive and at a fixed
    address until it is unlinked or the tree is cleared or destroyed. Other indexes can use distinct
    hooks in the same record. Payload edits must preserve the hooks and value-to-node mapping.
    Conversions must be reversible. Link operations and conversions must not throw.

    The root hook points to itself as its physical parent, keeping a singleton visibly linked. The
    public `parent` query reports no parent there. Iteration uses parent links instead of an
    auxiliary stack. A single increment can cross the tree height, while a full traversal takes
    linear time and constant extra space.

    Every structural edit invalidates traversal iterators. The tree and its stored mapping must
    outlive all iterator use. Detaching records never destroys the values.

    @tparam ValueTraits Boost.Intrusive value traits with safe binary links and mutable and const
        pointer conversions.
    @tparam Size Unqualified unsigned integral count type other than `bool`. Its maximum bounds
        the number of records.
*/
template <class ValueTraits, class Size>
    requires detail::safe_binary_links<ValueTraits, Size>
class linked_tree_impl {
public:
    /** Record type borrowed by the tree. */
    using value_type = ValueTraits::value_type;
    /** Mapping between record pointers and binary hook pointers. */
    using value_traits = ValueTraits;
    /** Operations for reading and writing the underlying parent and child links. */
    using node_traits = ValueTraits::node_traits;
    /** Unsigned type used to count associated records. */
    using size_type = Size;
    /** Mutable reference for payload access while preserving the hook. */
    using reference = value_type&;
    /** Read-only reference to a caller-owned record. */
    using const_reference = value_type const&;
    /** A mutable pointer respecting the selected pointer family. */
    using pointer = ValueTraits::pointer;
    /** A read-only pointer respecting the selected pointer family. */
    using const_pointer = ValueTraits::const_pointer;
    /** Signed difference type of traversal iterators. */
    using difference_type = std::ptrdiff_t;

private:
    using node_ptr = node_traits::node_ptr;
    using const_node_ptr = node_traits::const_node_ptr;
    using operations = boost::intrusive::bstree_algorithms<node_traits>;
    [[no_unique_address]] ValueTraits traits_;
    node_ptr root_{};
    size_type count_{};

    static auto get_child(const_node_ptr const& node_pos, child_side node_side) {
        return node_side == child_side::left ? node_traits::get_left(node_pos)
                                             : node_traits::get_right(node_pos);
    }

    static void set_child(node_ptr const& node_pos, child_side node_side,
                          node_ptr const& child_pos) {
        if (node_side == child_side::left) {
            node_traits::set_left(node_pos, child_pos);
        } else {
            node_traits::set_right(node_pos, child_pos);
        }
    }

    // A count bound also stops ascent through a different tree's sentinel.
    [[nodiscard]] bool reaches(const_node_ptr start_pos, const_node_ptr const& ancestor_pos) const {
        for (auto steps_left = count_; steps_left != 0 && start_pos; --steps_left) {
            if (start_pos == ancestor_pos) {
                return true;
            }
            auto const parent_pos = node_traits::get_parent(start_pos);
            if (parent_pos == start_pos) {
                break;
            }
            start_pos = parent_pos;
        }
        return false;
    }

    template <class Position>
    static Position first_node(Position node_pos, walk_order node_order) {
        if (node_order == walk_order::preorder) {
            return node_pos;
        }
        while (node_pos) {
            auto child_pos = node_traits::get_left(node_pos);
            if (!child_pos && node_order == walk_order::postorder) {
                child_pos = node_traits::get_right(node_pos);
            }
            if (!child_pos) {
                break;
            }
            node_pos = child_pos;
        }
        return node_pos;
    }

    template <class Position>
    static Position next_node(Position node_pos, walk_order node_order) {
        if (node_order == walk_order::preorder) {
            if (auto const child_pos = node_traits::get_left(node_pos)) {
                return child_pos;
            }
        }
        if (node_order != walk_order::postorder) {
            if (auto const child_pos = node_traits::get_right(node_pos)) {
                return first_node(child_pos, node_order);
            }
        }
        for (;;) {
            auto const parent_pos = node_traits::get_parent(node_pos);
            if (parent_pos == node_pos) {
                return {};
            }
            if (node_traits::get_left(parent_pos) == node_pos) {
                if (node_order == walk_order::inorder) {
                    return parent_pos;
                }
                if (auto const sibling_pos = node_traits::get_right(parent_pos)) {
                    return first_node(sibling_pos, node_order);
                }
            }
            if (node_order == walk_order::postorder) {
                return parent_pos;
            }
            node_pos = parent_pos;
        }
    }

    size_type reset_branch(node_ptr const& branch_root) {
        if (branch_root == root_) {
            root_ = node_ptr{};
        } else {
            auto const parent_pos = node_traits::get_parent(branch_root);
            auto const node_side = node_traits::get_left(parent_pos) == branch_root
                                       ? child_side::left
                                       : child_side::right;
            set_child(parent_pos, node_side, node_ptr{});
        }
        auto const old_count = count_;
        auto node_pos = first_node(branch_root, walk_order::postorder);
        while (node_pos != branch_root) {
            auto const next_pos = next_node(node_pos, walk_order::postorder);
            operations::init(node_pos);
            --count_;
            node_pos = next_pos;
        }
        operations::init(branch_root);
        --count_;
        return static_cast<size_type>(old_count - count_);
    }

    template <bool ReadOnly>
    class cursor
        : public boost::iterator_facade<cursor<ReadOnly>,
                                        std::conditional_t<ReadOnly, value_type const, value_type>,
                                        std::forward_iterator_tag> {
        friend class boost::iterator_core_access;
        friend class linked_tree_impl;
        template <bool>
        friend class cursor;
        using position = std::conditional_t<ReadOnly, const_node_ptr, node_ptr>;
        ValueTraits const* mapping_{};
        position current_{};
        walk_order order_{};

        cursor(ValueTraits const& node_map, position const& node_pos, walk_order node_order)
            : mapping_(std::addressof(node_map)), current_(node_pos), order_(node_order) {}

        /** Borrow the current record through the tree's mapping. */
        [[nodiscard]] auto& dereference() const { return *mapping_->to_value_ptr(current_); }

        /** Advance through the selected depth-first walk. */
        void increment() { current_ = next_node(current_, order_); }

        /** Each walk belongs to a particular mapping and traversal order, even at its end. */
        [[nodiscard]] bool equal(cursor const& other_pos) const {
            return mapping_ == other_pos.mapping_ && current_ == other_pos.current_ &&
                   order_ == other_pos.order_;
        }

    public:
        /** Copies can advance independently in the selected order. */
        using iterator_concept = std::forward_iterator_tag;
        /** Record pointer from the selected value traits. */
        using pointer = std::conditional_t<ReadOnly, typename ValueTraits::const_pointer,
                                           typename ValueTraits::pointer>;
        /** Create a singular iterator without an associated tree. */
        cursor() = default;

        /**
            Borrow the same traversal position with read-only access.

            Preserve the order and the mapping even at the end of a walk. Each copy can
            advance independently until a structural edit invalidates both.

            @tparam OtherReadOnly False for a mutable source iterator.
            @param source_pos Position in the mutable traversal.
        */
        template <bool OtherReadOnly>
            requires(ReadOnly && !OtherReadOnly)
        explicit(false) cursor(cursor<OtherReadOnly> const& source_pos)
            : mapping_(source_pos.mapping_),
              current_(source_pos.current_),
              order_(source_pos.order_) {}

        /**
            Access a record through its configured pointer family.

            Boost.Iterator derives a raw pointer from an lvalue reference. Mapping the link
            directly preserves fancy pointers such as `offset_ptr` for both access modes.

            @pre The iterator is valid and dereferenceable.
            @return The current record pointer from the tree's value traits.
        */
        [[nodiscard]] pointer operator->() const { return mapping_->to_value_ptr(current_); }
    };

public:
    /** Mutable forward iterator that borrows the tree mapping and its records. */
    using iterator = cursor<false>;
    /** Read-only forward iterator, implicitly constructible from a mutable iterator. */
    using const_iterator = cursor<true>;

    /** Construct an empty tree using default-initialized value traits. */
    linked_tree_impl()
        requires std::default_initializable<ValueTraits>
    = default;

    /**
        Construct an empty tree with a supplied record mapping.

        @param value_map Traits moved into the tree and used for all navigation and iteration.
    */
    explicit linked_tree_impl(ValueTraits value_map) : traits_(std::move(value_map)) {}

    /** The same hook cannot belong to a copied index. */
    linked_tree_impl(linked_tree_impl const&) = delete;
    /** Assignment would duplicate membership. */
    linked_tree_impl& operator=(linked_tree_impl const&) = delete;

    /**
        Reset all linked hooks before releasing the mapping.

        Destruction takes linear time and constant auxiliary space. Records must remain alive until
        their hooks are reset.
    */
    ~linked_tree_impl() { clear(); }

    /**
        Inspect the mapping used by this tree and its iterators.

        @return A reference to the stored traits, valid until tree destruction.
    */
    [[nodiscard]] value_traits const& get_value_traits() const& noexcept { return traits_; }

    /**
        Test for an empty tree in constant time.

        @return True if no record is linked as the root.
    */
    [[nodiscard]] bool empty() const noexcept { return count_ == 0; }

    /**
        Count all linked records in constant time.

        @return The root and all descendants counted once each, or zero for an empty tree.
    */
    [[nodiscard]] size_type size() const noexcept { return count_; }

    /**
        Report the bound imposed by the count type.

        @return The largest representable record count. The tree reserves no record storage.
    */
    [[nodiscard]] static constexpr size_type max_size() noexcept {
        return std::numeric_limits<size_type>::max();
    }

    /**
        Look up the root record in constant time.

        @return A borrowed read-only pointer to the root, or null for an empty tree.
    */
    [[nodiscard]] const_pointer root() const {
        return root_ ? traits_.to_value_ptr(const_node_ptr(root_)) : const_pointer{};
    }

    /**
        Follow one parent link in constant time.

        Membership is unchecked. Use `contains` first when the association is uncertain.

        @param node_value Record whose parent is requested.
        @pre The record belongs to this tree.
        @return A borrowed read-only pointer to its parent, or null at the root.
    */
    [[nodiscard]] const_pointer parent(const_reference node_value) const {
        auto node_pos = traits_.to_node_ptr(node_value);
        if (node_pos == root_) {
            return {};
        }
        return traits_.to_value_ptr(const_node_ptr(node_traits::get_parent(node_pos)));
    }

    /**
        Read a fixed child slot in constant time.

        @param node_value Parent record whose links are inspected.
        @param node_side Left or right slot, independent of whether the other slot is occupied.
        @pre The parent belongs to this tree and the side is a valid `child_side`.
        @return A borrowed read-only pointer to the selected child, or null for a vacant slot.
    */
    [[nodiscard]] const_pointer child(const_reference node_value, child_side node_side) const {
        auto node_pos = get_child(traits_.to_node_ptr(node_value), node_side);
        return node_pos ? traits_.to_value_ptr(const_node_ptr(node_pos)) : const_pointer{};
    }

    /**
        Check whether a record belongs to this tree.

        The check follows parent links. For a member it inspects one record per level, from that
        record to the root. For any candidate the search stops after at most `size()` records.

        @param node_value Live record with an initialized hook compatible with this mapping.
        @return True if the parent chain reaches this root, including when the record is the root
            itself.
    */
    [[nodiscard]] bool contains(const_reference node_value) const {
        return !empty() && reaches(traits_.to_node_ptr(node_value), root_);
    }

    /**
        Make a detached record the root of an empty tree in constant time.

        @param root_value Record whose selected hook will become the root.
        @return Success, `error::conflict` if the tree already has a root, or
            `error::already_linked` if the hook is in use.
        @post On success the tree contains that record alone. A reported error changes no links.
    */
    [[nodiscard]] boost::system::result<void> link_root(reference root_value) {
        auto const node_pos = traits_.to_node_ptr(root_value);
        if (!empty()) {
            return error::conflict;
        }
        if (!operations::inited(node_pos)) {
            return error::already_linked;
        }
        node_traits::set_parent(node_pos, node_pos);
        root_ = node_pos;
        ++count_;
        return {};
    }

    /**
        Attach a record as a leaf in a specified child slot.

        The tree first checks the parent chain, then writes the two links and updates the count. For
        a member parent the work is linear in its depth plus one. A foreign parent check is bounded
        by `size()`.

        @param parent_value Intended parent in this tree.
        @param node_side Slot to fill without disturbing the other child.
        @param child_value Record with a detached hook to link.
        @return Success or `error::invalid_parameters` for an invalid side, `error::wrong_owner` for
            a foreign parent, `error::cycle` for the parent itself or an ancestor,
            `error::already_linked` for another occupied hook, `error::conflict` for an occupied
            slot, or `error::overflow` at the count limit.
        @post Success invalidates traversal iterators. A reported error leaves all links and the
            count unchanged.
    */
    [[nodiscard]] boost::system::result<void> link(reference parent_value, child_side node_side,
                                                   reference child_value) {
        if (node_side != child_side::left && node_side != child_side::right) {
            return error::invalid_parameters;
        }
        if (!contains(parent_value)) {
            return error::wrong_owner;
        }
        auto const parent_pos = traits_.to_node_ptr(parent_value);
        auto const child_pos = traits_.to_node_ptr(child_value);
        if (!operations::inited(child_pos)) {
            if (reaches(parent_pos, child_pos)) {
                return error::cycle;
            }
            return error::already_linked;
        }
        if (get_child(parent_pos, node_side)) {
            return error::conflict;
        }
        if (count_ == max_size()) {
            return error::overflow;
        }
        node_traits::set_parent(child_pos, parent_pos);
        set_child(parent_pos, node_side, child_pos);
        ++count_;
        return {};
    }

    /**
        Detach a subtree and reset each of its hooks for reuse.

        After checking membership the tree releases the branch in postorder, including the selected
        record. The removed records remain alive as independent values. The operation takes constant
        extra space and time linear in the membership check plus the removed count.

        @param branch_value Root of the branch to detach. Selecting this tree's root clears the
            tree.
        @return The number of records detached, or `error::wrong_owner` with no changes for a
            nonmember.
        @post Successful removal invalidates traversal iterators.
    */
    [[nodiscard]] boost::system::result<size_type> unlink_subtree(reference branch_value) {
        if (!contains(branch_value)) {
            return error::wrong_owner;
        }
        return reset_branch(traits_.to_node_ptr(branch_value));
    }

    /**
        Detach every record and restore the empty tree.

        The tree resets hooks in postorder in linear time and constant auxiliary space. All
        traversal iterators are invalidated. The caller retains the records.
    */
    void clear() {
        if (root_) {
            // Detaching the root clears root_ before the walk starts.
            auto const old_root = root_;
            reset_branch(old_root);
        }
    }

    /**
        Traverse records in a selected order with mutable payload access.

        Constructing a preorder range takes constant time. Inorder and postorder can descend one
        path to find the first record. A full traversal takes linear time and constant auxiliary
        space.

        @param node_order Visit order used by both iterators of the returned range.
        @return A forward range of record references, empty for an empty tree. Its iterators depend
            on this tree and remain valid until structural modification or destruction.
        @pre Use a valid `walk_order` and preserve all hooks while accessing records.
    */
    [[nodiscard]] auto walk(walk_order node_order) & {
        return std::ranges::subrange(iterator(traits_, first_node(root_, node_order), node_order),
                                     iterator(traits_, {}, node_order));
    }

    /**
        Traverse records in a selected order through read-only references.

        Finding the first record takes constant time in preorder and at most one descent otherwise.
        The complete walk takes linear time and constant auxiliary space.

        @param node_order Visit order used by both iterators of the returned range.
        @return A forward range over the current tree, valid until structural modification or
            destruction.
        @pre Use a valid `walk_order`.
    */
    [[nodiscard]] auto walk(walk_order node_order) const& {
        return std::ranges::subrange(
            const_iterator(traits_, first_node(root_, node_order), node_order),
            const_iterator(traits_, {}, node_order));
    }

    /** Prevent a walk from retaining a destroyed mapping. */
    void walk(walk_order) const&& = delete;

    /**
        Find a record and continue a mutable preorder traversal from it.

        The cost is that of `contains`. Advancing the result continues through the whole tree,
        including positions outside the selected subtree.

        @param node_value Live record with an initialized hook.
        @return Its preorder iterator, or `end()` for a nonmember.
    */
    [[nodiscard]] iterator iterator_to(reference node_value) & {
        return contains(node_value)
                   ? iterator(traits_, traits_.to_node_ptr(node_value), walk_order::preorder)
                   : end();
    }

    /**
        Find a record and continue a read-only preorder traversal from it.

        The cost is that of `contains`. The traversal boundary is the end of the entire preorder
        sequence.

        @param node_value Live record with an initialized hook.
        @return Its const preorder iterator, or `end()` for a nonmember.
    */
    [[nodiscard]] const_iterator iterator_to(const_reference node_value) const& {
        return contains(node_value)
                   ? const_iterator(traits_, traits_.to_node_ptr(node_value), walk_order::preorder)
                   : end();
    }

    /**
        Start mutable preorder traversal in constant time.

        @return An iterator to the root, equal to `end()` for an empty tree.
    */
    [[nodiscard]] iterator begin() & { return walk(walk_order::preorder).begin(); }

    /**
        Obtain the mutable preorder boundary in constant time.

        @return The past-the-end iterator for the mutable preorder sequence.
    */
    [[nodiscard]] iterator end() & { return walk(walk_order::preorder).end(); }

    /**
        Start read-only preorder traversal in constant time.

        @return A const iterator to the root, equal to `end()` for an empty tree.
    */
    [[nodiscard]] const_iterator begin() const& { return walk(walk_order::preorder).begin(); }

    /**
        Obtain the read-only preorder boundary in constant time.

        @return The past-the-end iterator for the read-only preorder sequence.
    */
    [[nodiscard]] const_iterator end() const& { return walk(walk_order::preorder).end(); }

    /**
        Request a read-only preorder iterator even from a mutable tree.

        @return An iterator to the root, equal to `cend()` for an empty tree.
    */
    [[nodiscard]] const_iterator cbegin() const& { return begin(); }

    /**
        Request the read-only preorder boundary even from a mutable tree.

        @return The past-the-end iterator matching `cbegin()`.
    */
    [[nodiscard]] const_iterator cend() const& { return end(); }

    /** A temporary index cannot lend its conversion state. */
    [[nodiscard]] value_traits const& get_value_traits() const&& = delete;
    /** Iterators depend on the index and its traits. */
    [[nodiscard]] const_iterator iterator_to(const_reference) const&& = delete;
    /** A temporary index cannot lend its first position. */
    [[nodiscard]] const_iterator begin() const&& = delete;
    /** A temporary index cannot lend a traversal boundary. */
    [[nodiscard]] const_iterator end() const&& = delete;
    /** Const traversal also requires a live index. */
    [[nodiscard]] const_iterator cbegin() const&& = delete;
    /** Const traversal also requires a live boundary. */
    [[nodiscard]] const_iterator cend() const&& = delete;
};

/**
    Resolve Boost.Intrusive hook and count options to a positional tree type.

    Boost resolves defaults and repeated options before the resulting traits are checked. The hook
    must use `safe_link`. The count type must be unqualified and unsigned and cannot be `bool`.
    The nested `type` is the same for option lists that resolve to the same traits and count type.

    @tparam Value External record type containing the selected binary hook.
    @tparam Options Boost.Intrusive `base_hook`, `member_hook`, `value_traits` or `size_type`
        options.
*/
template <class Value, class... Options>
    requires(detail::link_option<Options> && ...) &&
            detail::safe_binary_links<
                typename detail::link_defaults<Value, Options...>::value_traits,
                typename detail::link_defaults<Value, Options...>::size_type>
struct make_linked_tree {
    /** Implementation specialized on the resolved mapping and count type. */
    using type = linked_tree_impl<typename detail::link_defaults<Value, Options...>::value_traits,
                                  typename detail::link_defaults<Value, Options...>::size_type>;
};

/**
    Borrow records in a binary tree whose child positions are chosen explicitly.

    Choose a binary search tree hook with safe linking, then supply the records to `link_root` and
    `link`. The tree uses only the hook links. Iteration defaults to preorder and `walk` selects
    alternative depth-first orders. For the full lifetime and iterator contracts see
    `linked_tree_impl`.

    @tparam Value Stable caller-owned record type with a compatible hook.
    @tparam Options Boost.Intrusive `base_hook`, `member_hook`, `value_traits` or `size_type`
        options.
*/
template <class Value, class... Options>
using linked_tree = make_linked_tree<Value, Options...>::type;
}  // namespace webcpp::intrusive
#endif
