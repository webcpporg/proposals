// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_DETAIL_DOM_SEQUENCE_HPP
#define WEBCPP_BENCODE_DETAIL_DOM_SEQUENCE_HPP

#include <webcpp/bencode/config.hpp>

#include <webcpp/bencode/byte_string.hpp>
#include <webcpp/bencode/detail/dom_allocate.hpp>

#include <boost/container/vector.hpp>

#include <algorithm>
#include <memory>
#include <memory_resource>
#include <type_traits>
#include <utility>
#include <vector>

namespace webcpp::bencode::detail {

/** Owns entries, propagates allocators and tracks depth for arrays and objects. */
template <class T, class A>
class dom_sequence {
    using traits = std::allocator_traits<A>;
    using alloc = typename traits::template rebind_alloc<T>;
    // Boost.Container 1.93 probes the PMR copy selector before recursive
    // entries are complete. std::vector supports incomplete elements here.
    using storage = std::conditional_t<std::is_same_v<alloc, std::pmr::polymorphic_allocator<T>>,
                                       std::pmr::vector<T>, boost::container::vector<T, alloc>>;

    static T clone(T const& item, A const& a) {
        if constexpr (requires { item.second; }) {
            return T(basic_byte_string<A>(item.first, a), typename T::second_type(item.second, a));
        } else {
            return T(item, a);
        }
    }

    void commit(dom_sequence&& other) noexcept {
        static_assert(std::is_nothrow_move_constructible_v<storage>);
        std::destroy_at(&items_);
        std::construct_at(&items_, std::move(other.items_));
        depth_ = std::exchange(other.depth_, 1);
    }

protected:
    storage items_;
    std::size_t depth_ = 1;

    explicit dom_sequence(A const& a) : items_(alloc(a)) {}

    dom_sequence(dom_sequence const& other, A const& a) : items_(alloc(a)), depth_(other.depth_) {
        items_.reserve(other.size());
        for (auto const& item : other) {
            items_.push_back(clone(item, a));
        }
    }

    dom_sequence(dom_sequence const& other)
        : dom_sequence(other,
                       traits::select_on_container_copy_construction(other.get_allocator())) {}

    dom_sequence(dom_sequence&& other) noexcept
        : items_(std::move(other.items_)), depth_(std::exchange(other.depth_, 1)) {}

    dom_sequence(dom_sequence&& other, A const& a) : dom_sequence(a) {
        if (a == other.get_allocator()) {
            items_ = std::move(other.items_);
            depth_ = std::exchange(other.depth_, 1);
        } else {
            commit(dom_sequence(other, a));
        }
    }

    dom_sequence& operator=(dom_sequence const& other) {
        if (this != &other) {
            auto a = traits::propagate_on_container_copy_assignment::value ? other.get_allocator()
                                                                           : get_allocator();
            commit(dom_sequence(other, a));
        }
        return *this;
    }

    dom_sequence& operator=(dom_sequence&& other) noexcept(
        traits::propagate_on_container_move_assignment::value || traits::is_always_equal::value) {
        if (this != &other) {
            if constexpr (traits::propagate_on_container_move_assignment::value) {
                commit(std::move(other));
            } else {
                commit(dom_sequence(std::move(other), get_allocator()));
            }
        }
        return *this;
    }

    void refresh_depth() noexcept {
        depth_ = 1;
        for (auto const& item : items_) {
            if constexpr (requires { item.second; }) {
                depth_ = (std::max)(depth_, 1 + item.second.depth());
            } else {
                depth_ = (std::max)(depth_, 1 + item.depth());
            }
        }
    }

    result<void> exchange_with(dom_sequence& other) {
        if constexpr (!traits::propagate_on_container_swap::value) {
            if (get_allocator() != other.get_allocator()) {
                return fail(errc::invalid_argument, 0, stage::dom);
            }
        }
        items_.swap(other.items_);
        std::swap(depth_, other.depth_);
        return {};
    }

public:
    /** Allocator used by this container and its children. */
    using allocator_type = A;
    /** Type of an entry. */
    using value_type = T;
    /** Child inspection never exposes a mutable subtree. */
    using reference = T const&;
    /** Immutable entry reference. */
    using const_reference = reference;
    /** Read-only position. */
    using iterator = typename storage::const_iterator;
    /** Read-only position. */
    using const_iterator = iterator;
    /** Reverse read-only position. */
    using reverse_iterator = typename storage::const_reverse_iterator;
    /** Reverse read-only position. */
    using const_reverse_iterator = reverse_iterator;
    /** Count of entries. */
    using size_type = std::size_t;
    /** Distance between positions. */
    using difference_type = std::ptrdiff_t;

    /** Returns the allocator before rebinding. */
    [[nodiscard]] A get_allocator() const noexcept { return A(items_.get_allocator()); }

    /** Counts containers on the longest path, including this container. */
    [[nodiscard]] size_type depth() const noexcept { return depth_; }

    /** Returns the number of entries. */
    [[nodiscard]] size_type size() const noexcept { return items_.size(); }

    /** Tests for an empty container. */
    [[nodiscard]] bool empty() const noexcept { return items_.empty(); }

    /** Returns the number of slots available without growing. */
    [[nodiscard]] size_type capacity() const noexcept { return items_.capacity(); }

    /** Returns the first position. */
    [[nodiscard]] iterator begin() const noexcept { return items_.begin(); }

    /** Returns the past-the-end position. */
    [[nodiscard]] iterator end() const noexcept { return items_.end(); }

    /** Returns the first position. */
    [[nodiscard]] const_iterator cbegin() const noexcept { return begin(); }

    /** Returns the past-the-end position. */
    [[nodiscard]] const_iterator cend() const noexcept { return end(); }

    /** Returns the last position in reverse order. */
    [[nodiscard]] reverse_iterator rbegin() const noexcept { return items_.rbegin(); }

    /** Returns the past-the-end position in reverse order. */
    [[nodiscard]] reverse_iterator rend() const noexcept { return items_.rend(); }

    /** Returns the last position in reverse order. */
    [[nodiscard]] const_reverse_iterator crbegin() const noexcept { return rbegin(); }

    /** Returns the past-the-end position in reverse order. */
    [[nodiscard]] const_reverse_iterator crend() const noexcept { return rend(); }

    /** Reserves space for entries. Growth invalidates iterators and references. */
    result<void> reserve(size_type n) {
        if (n > items_.max_size()) {
            return fail(errc::size_limit_exceeded, 0, stage::dom);
        }
        return dom_attempt([&]() -> result<void> {
            items_.reserve(n);
            return {};
        });
    }

    /** Removes every entry and invalidates its references. */
    void clear() noexcept {
        items_.clear();
        depth_ = 1;
    }

    /** Compares entries in order and ignores allocation and capacity. */
    friend bool operator==(dom_sequence const& a, dom_sequence const& b) {
        return a.items_ == b.items_;
    }
};

}  // namespace webcpp::bencode::detail

#endif  // WEBCPP_BENCODE_DETAIL_DOM_SEQUENCE_HPP
