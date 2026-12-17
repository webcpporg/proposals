// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_VALUE_HPP
#define WEBCPP_BENCODE_VALUE_HPP

#include <webcpp/bencode/config.hpp>

#include <webcpp/bencode/detail/dom_sequence.hpp>
#include <webcpp/bencode/integer.hpp>

#include <boost/variant2/variant.hpp>

#include <algorithm>
#include <array>
#include <concepts>
#include <memory>
#include <type_traits>
#include <utility>

namespace webcpp::bencode {

/** Hard ceiling on container nesting for owned trees, independent of lower operation limits. */
inline constexpr std::size_t dom_max_depth = 256;

template <class A = default_allocator>
class basic_value;

/** A heterogeneous sequence with read-only child references.
 @tparam A Allocator propagated into all descendants.
*/
template <class A = default_allocator>
class basic_list final : public detail::dom_sequence<basic_value<A>, A> {
    friend class basic_value<A>;
    using item = basic_value<A>;
    using base = detail::dom_sequence<item, A>;

public:
    /** Constructs an empty list with a default allocator. */
    explicit basic_list()
        requires std::default_initializable<A>
        : basic_list(A{}) {}

    /** Constructs an empty list.
     @param a Destination allocator.
    */
    explicit basic_list(A const& a) : base(a) {}

    /** Clones the complete tree into the selected allocator.
     @param source Container supplying all entries.
     @param a Destination allocator.
    */
    basic_list(basic_list const& source, A const& a) : base(source, a) {}

    /** Transfers compatible storage or clones into the selected allocator.
     @param source Container supplying all entries.
     @param a Destination allocator.
    */
    basic_list(basic_list&& source, A const& a) : base(std::move(source), a) {}

    /** Returns the child at an in-range index.
     @param n Zero-based child position.
     @pre The index is less than the list size.
     @return A read-only reference to the child.
    */
    [[nodiscard]] item const& operator[](std::size_t n) const noexcept { return this->items_[n]; }

    /** Checks the index before borrowing a child.
     @param n Zero-based child position.
     @return The child reference or an out-of-range diagnostic.
    */
    [[nodiscard]] result<item const&> at(std::size_t n) const noexcept {
        if (n >= this->size()) {
            return fail(errc::index_out_of_range, n, stage::dom);
        }
        return (*this)[n];
    }

    /** Returns the first child of a nonempty list.
     @pre The list contains at least one value.
     @return A read-only reference to the first child.
    */
    [[nodiscard]] item const& front() const noexcept { return this->items_.front(); }

    /** Returns the last child of a nonempty list.
     @pre The list contains at least one value.
     @return A read-only reference to the last child.
    */
    [[nodiscard]] item const& back() const noexcept { return this->items_.back(); }

    /** Inserts at an index up to size(), checking the resulting depth.
     @tparam V Owned value type with its forwarding qualifiers.
     @param n Insertion position, including the position just past the last child.
     @param child Subtree to copy or move into the container.
     @return Success or a diagnostic for an invalid position, depth or storage limit.
    */
    template <class V>
        requires std::same_as<std::remove_cvref_t<V>, item>
    result<void> insert(std::size_t n, V&& child) {
        if (n > this->size()) {
            return fail(errc::index_out_of_range, n, stage::dom);
        }
        if (child.depth() >= dom_max_depth) {
            return fail(errc::depth_limit_exceeded, 0, stage::dom);
        }
        return detail::dom_attempt([&]() -> result<void> {
            if constexpr (std::same_as<A, default_allocator> && std::same_as<V, item>) {
                if (n == this->size()) {
                    auto const height = child.depth() + 1;
                    this->items_.push_back(std::move(child));
                    this->depth_ = (std::max)(this->depth_, height);
                    return {};
                }
            }
            item prepared(std::forward<V>(child), this->get_allocator());
            auto depth = prepared.depth();
            auto& entries = this->items_;
            entries.insert(entries.begin() + static_cast<std::ptrdiff_t>(n), std::move(prepared));
            this->depth_ = (std::max)(this->depth_, depth + 1);
            return {};
        });
    }

    /** Appends a child after checking its depth.
     @tparam V Owned value type with its forwarding qualifiers.
     @param child Subtree to copy or move into the container.
     @return Success or a depth or storage diagnostic.
    */
    template <class V>
        requires std::same_as<std::remove_cvref_t<V>, item>
    result<void> push_back(V&& child) {
        return insert(this->size(), std::forward<V>(child));
    }

    /** Creates a child at the selected position with this list's allocator.
     @tparam Args Constructor argument types for the new value.
     @param n Insertion position, including the position just past the last child.
     @param args Arguments forwarded before the destination allocator.
     @return Success or a diagnostic for an invalid position, depth or storage limit.
    */
    template <class... Args>
        requires std::constructible_from<item, Args..., A const&>
    result<void> emplace(std::size_t n, Args&&... args) {
        if (n > this->size()) {
            return fail(errc::index_out_of_range, n, stage::dom);
        }
        return detail::dom_attempt([&]() -> result<void> {
            return insert(n, item(std::forward<Args>(args)..., this->get_allocator()));
        });
    }

    /** Creates a child at the end with this list's allocator.
     @tparam Args Constructor argument types for the new value.
     @param args Arguments forwarded before the destination allocator.
     @return Success or a depth or storage diagnostic.
    */
    template <class... Args>
        requires std::constructible_from<item, Args..., A const&>
    result<void> emplace_back(Args&&... args) {
        return emplace(this->size(), std::forward<Args>(args)...);
    }

    /** Erases one child.
     @note References at or after the erased position expire.
     @param n Zero-based child position.
     @return Success or an out-of-range diagnostic.
    */
    result<void> erase(std::size_t n) {
        if (n >= this->size()) {
            return fail(errc::index_out_of_range, n, stage::dom);
        }
        auto const refresh = (*this)[n].depth() + 1 == this->depth_ && this->depth_ > 1;
        this->items_.erase(this->items_.begin() + static_cast<std::ptrdiff_t>(n));
        if (refresh) {
            this->refresh_depth();
        }
        return {};
    }

    /** Removes the last child, or reports an empty list.
     @return Success or an out-of-range diagnostic.
    */
    result<void> pop_back() {
        if (this->empty()) {
            return fail(errc::index_out_of_range, 0, stage::dom);
        }
        return erase(this->size() - 1);
    }

    /** Exchanges lists if their allocators permit storage transfer.
     @param other Object to exchange with this one.
     @return Success or an invalid argument diagnostic for incompatible allocators.
    */
    result<void> swap(basic_list& other) { return this->exchange_with(other); }
};

/** An ordered, unique set of binary keys with immutable pair iteration.
 @tparam A Allocator propagated to both keys and values.
*/
template <class A = default_allocator>
class basic_dictionary final
    : public detail::dom_sequence<std::pair<basic_byte_string<A>, basic_value<A>>, A> {
    friend class basic_value<A>;
    using entry = std::pair<basic_byte_string<A>, basic_value<A>>;
    using base = detail::dom_sequence<entry, A>;

    auto lower(bytes_view key) const noexcept {
        if (!this->empty() && byte_less{}(this->items_.back().first.view(), key)) {
            return this->end();
        }
        return std::lower_bound(this->begin(), this->end(), key, [](entry const& e, bytes_view k) {
            return byte_less{}(e.first.view(), k);
        });
    }

    template <class K, class V>
    result<void> put(K&& key, V&& child, bool replace) {
        auto const pos = lower(key.view());
        bool const found = pos != this->end() && !byte_less{}(key.view(), pos->first.view());
        if (found && !replace) {
            return fail(errc::duplicate_dictionary_key, 0, stage::dom);
        }
        if (child.depth() >= dom_max_depth) {
            return fail(errc::depth_limit_exceeded, 0, stage::dom);
        }
        return detail::dom_attempt([&]() -> result<void> {
            // An ordered, owned pair already uses the destination allocator.
            if constexpr (std::same_as<A, default_allocator> && std::same_as<K, key_type> &&
                          std::same_as<V, mapped_type>) {
                if (pos == this->end()) {
                    auto const height = child.depth() + 1;
                    this->items_.emplace_back(std::move(key), std::move(child));
                    this->depth_ = (std::max)(this->depth_, height);
                    return {};
                }
            }
            auto const index = pos - this->begin();
            auto a = this->get_allocator();
            mapped_type prepared(std::forward<V>(child), a);
            auto const height = prepared.depth() + 1;
            if (found) {
                auto& old = this->items_[static_cast<std::size_t>(index)].second;
                bool const refresh = old.depth() + 1 == this->depth_ && height < this->depth_;
                old = std::move(prepared);
                if (refresh) {
                    this->refresh_depth();
                }
            } else {
                entry e{key_type(std::forward<K>(key), a), std::move(prepared)};
                this->items_.insert(this->items_.begin() + index, std::move(e));
            }
            this->depth_ = (std::max)(this->depth_, height);
            return {};
        });
    }

public:
    /** The immutable key in an entry. */
    using key_type = basic_byte_string<A>;
    /** The owned mapped subtree. */
    using mapped_type = basic_value<A>;
    /** Unsigned lexicographic order on key payloads. */
    using key_compare = byte_less;
    /** A read-only entry position. */
    using typename base::const_iterator;

    /** Constructs an empty dictionary with a default allocator. */
    explicit basic_dictionary()
        requires std::default_initializable<A>
        : basic_dictionary(A{}) {}

    /** Constructs an empty dictionary.
     @param a Destination allocator.
    */
    explicit basic_dictionary(A const& a) : base(a) {}

    /** Clones all keys and values into the specified allocator.
     @param source Container supplying all entries.
     @param a Destination allocator.
    */
    basic_dictionary(basic_dictionary const& source, A const& a) : base(source, a) {}

    /** Transfers compatible storage or clones the entries.
     @param source Container supplying all entries.
     @param a Destination allocator.
    */
    basic_dictionary(basic_dictionary&& source, A const& a) : base(std::move(source), a) {}

    /** Finds the entry with exactly these octets, or returns end().
     @param key Exact payload to look up.
     @return Matching position or the end iterator.
    */
    [[nodiscard]] const_iterator find(bytes_view key) const noexcept {
        auto pos = lower(key);
        return pos != this->end() && !byte_less{}(key, pos->first.view()) ? pos : this->end();
    }

    /** Finds the entry with these characters as bytes.
     @param key Exact payload to look up.
     @return Matching position or the end iterator.
    */
    [[nodiscard]] const_iterator find(std::string_view key) const noexcept {
        return find(as_bytes(key));
    }

    /** Finds the entry with exactly these octets, or returns end().
     @tparam N Array extent including the terminating NUL, if any.
     @param key Array key, excluding only its final NUL if present.
     @return Matching position or the end iterator.
    */
    template <std::size_t N>
    [[nodiscard]] const_iterator find(char const (&key)[N]) const noexcept {
        return find(detail::dom_text(key));
    }

    /** Tests for an exact binary key.
     @param key Exact payload to look up.
     @return True if the key occurs in the dictionary.
    */
    [[nodiscard]] bool contains(bytes_view key) const noexcept { return find(key) != this->end(); }

    /** Tests for a character sequence used as a binary key.
     @param key Exact payload to look up.
     @return True if the key occurs in the dictionary.
    */
    [[nodiscard]] bool contains(std::string_view key) const noexcept {
        return contains(as_bytes(key));
    }

    /** Tests for an exact binary key.
     @tparam N Array extent including the terminating NUL, if any.
     @param key Array key, excluding only its final NUL if present.
     @return True if the key occurs in the dictionary.
    */
    template <std::size_t N>
    [[nodiscard]] bool contains(char const (&key)[N]) const noexcept {
        return contains(detail::dom_text(key));
    }

    /** Counts matching keys, returning zero or one.
     @param key Exact payload to look up.
     @return One for a matching key and zero otherwise.
    */
    [[nodiscard]] std::size_t count(bytes_view key) const noexcept { return contains(key); }

    /** Counts matching keys, returning zero or one.
     @param key Exact payload to look up.
     @return One for a matching key and zero otherwise.
    */
    [[nodiscard]] std::size_t count(std::string_view key) const noexcept { return contains(key); }

    /** Counts matching keys, returning zero or one.
     @tparam N Array extent including the terminating NUL, if any.
     @param key Array key, excluding only its final NUL if present.
     @return One for a matching key and zero otherwise.
    */
    template <std::size_t N>
    [[nodiscard]] std::size_t count(char const (&key)[N]) const noexcept {
        return count(detail::dom_text(key));
    }

    /** Looks up a key without inserting missing values.
     @param key Exact payload to look up.
     @return Read-only reference to the mapped value or a missing key diagnostic.
    */
    [[nodiscard]] result<mapped_type const&> at(bytes_view key) const noexcept {
        auto pos = find(key);
        if (pos == this->end()) {
            return fail(errc::key_not_found, 0, stage::dom);
        }
        return pos->second;
    }

    /** Looks up a character sequence without inserting missing values.
     @param key Exact payload to look up.
     @return Read-only reference to the mapped value or a missing key diagnostic.
    */
    [[nodiscard]] result<mapped_type const&> at(std::string_view key) const noexcept {
        return at(as_bytes(key));
    }

    /** Looks up a key without inserting missing values.
     @tparam N Array extent including the terminating NUL, if any.
     @param key Array key, excluding only its final NUL if present.
     @return Read-only reference to the mapped value or a missing key diagnostic.
    */
    template <std::size_t N>
    [[nodiscard]] result<mapped_type const&> at(char const (&key)[N]) const noexcept {
        return at(detail::dom_text(key));
    }

    /** Inserts a unique entry in canonical order.
     @note Structural edits may invalidate all positions.
     @tparam K Owned key type with its forwarding qualifiers.
     @tparam V Owned value type with its forwarding qualifiers.
     @param key Binary dictionary key.
     @param child Subtree to copy or move into the container.
     @return Success or a duplicate key, depth or storage diagnostic.
    */
    template <class K, class V>
        requires std::same_as<std::remove_cvref_t<K>, key_type> &&
                 std::same_as<std::remove_cvref_t<V>, mapped_type>
    result<void> insert(K&& key, V&& child) {
        return put(std::forward<K>(key), std::forward<V>(child), false);
    }

    /** Replaces an existing value or inserts the key and value.
     @tparam K Owned key type with its forwarding qualifiers.
     @tparam V Owned value type with its forwarding qualifiers.
     @param key Binary dictionary key.
     @param child Subtree to copy or move into the container.
     @return Success or a depth or storage diagnostic.
    */
    template <class K, class V>
        requires std::same_as<std::remove_cvref_t<K>, key_type> &&
                 std::same_as<std::remove_cvref_t<V>, mapped_type>
    result<void> insert_or_assign(K&& key, V&& child) {
        return put(std::forward<K>(key), std::forward<V>(child), true);
    }

    /** Builds the mapped value only when the key is absent.
     @tparam Args Constructor argument types for the new value.
     @param key Binary dictionary key.
     @param args Arguments forwarded before the destination allocator.
     @return Success or a duplicate key, depth or storage diagnostic.
    */
    template <class... Args>
        requires std::constructible_from<mapped_type, Args..., A const&>
    result<void> try_emplace(key_type const& key, Args&&... args) {
        if (contains(key.view())) {
            return fail(errc::duplicate_dictionary_key, 0, stage::dom);
        }
        return detail::dom_attempt([&]() -> result<void> {
            return insert(key, mapped_type(std::forward<Args>(args)..., this->get_allocator()));
        });
    }

    /** Erases a matching key and reports how many entries were erased.
     @param key Exact payload to look up.
     @return One if the key was removed and zero otherwise.
    */
    std::size_t erase(bytes_view key) {
        auto const pos = find(key);
        if (pos == this->end()) {
            return 0;
        }
        bool const refresh = pos->second.depth() + 1 == this->depth_ && this->depth_ > 1;
        this->items_.erase(pos);
        if (refresh) {
            this->refresh_depth();
        }
        return 1;
    }

    /** Erases a matching key and reports how many entries were erased.
     @param key Exact payload to look up.
     @return One if the key was removed and zero otherwise.
    */
    std::size_t erase(std::string_view key) { return erase(as_bytes(key)); }

    /** Erases a matching key and reports how many entries were erased.
     @tparam N Array extent including the terminating NUL, if any.
     @param key Array key, excluding only its final NUL if present.
     @return One if the key was removed and zero otherwise.
    */
    template <std::size_t N>
    std::size_t erase(char const (&key)[N]) {
        return erase(detail::dom_text(key));
    }

    /** Exchanges dictionaries with compatible allocators.
     @param other Object to exchange with this one.
     @return Success or an invalid argument diagnostic for incompatible allocators.
    */
    result<void> swap(basic_dictionary& other) { return this->exchange_with(other); }
};

/** A self-contained tree of exactly one native Bencode kind.
 @tparam A Allocator controlling this value, its keys and all descendants.
*/
template <class A>
class basic_value {
    using traits = std::allocator_traits<A>;
    using storage = boost::variant2::variant<basic_integer<A>, basic_byte_string<A>, basic_list<A>,
                                             basic_dictionary<A>>;
    storage data_;

    template <class T>
    static constexpr bool alternative =
        std::same_as<T, basic_integer<A>> || std::same_as<T, basic_byte_string<A>> ||
        std::same_as<T, basic_list<A>> || std::same_as<T, basic_dictionary<A>>;

    template <class T>
    result<T const&> checked() const noexcept {
        auto* ptr = boost::variant2::get_if<T>(&data_);
        if (!ptr) {
            return fail(errc::type_mismatch, 0, stage::dom);
        }
        return *ptr;
    }

    template <class S>
    static storage relocate(S&& source, A const& alloc) {
        return boost::variant2::visit(
            [&](auto&& x) -> storage {
                using type = std::remove_cvref_t<decltype(x)>;
                return storage(boost::variant2::in_place_type<type>, std::forward<decltype(x)>(x),
                               alloc);
            },
            std::forward<S>(source));
    }

    // Keep complete-tree operations independent of the native call stack.
    // A frame refers to a container, so even a scalar below the deepest
    // allowed container never needs an extra slot.
    using sequence = basic_list<A>;
    using map_type = basic_dictionary<A>;

    // Release children from the back. Once a nested container is empty the
    // parent's pop_back can destroy it without descending into its children.
    void drain() noexcept {
        std::array<basic_value*, dom_max_depth> parents;
        std::size_t used = 0;
        auto* current = this;
        for (;;) {
            auto* list = boost::variant2::get_if<sequence>(&current->data_);
            auto* dict = boost::variant2::get_if<map_type>(&current->data_);
            auto* child = list && !list->empty()   ? &list->items_.back()
                          : dict && !dict->empty() ? &dict->items_.back().second
                                                   : nullptr;
            if (child) {
                if (child->depth() > 1) {
                    parents[used++] = current;
                    current = child;
                } else if (list) {
                    list->items_.pop_back();
                } else {
                    dict->items_.pop_back();
                }
                continue;
            }
            if (list)
                list->depth_ = 1;
            if (dict)
                dict->depth_ = 1;
            if (!used)
                return;
            current = parents[--used];
        }
    }

    // Reserve each destination container before adding children. Slots are
    // stable for the duration of the traversal. A partially built destination
    // remains destructible if allocation fails at any point.
    void copy_tree(basic_value const& src, A const& a) {
        struct frame {
            basic_value const* from;
            basic_value* to;
            std::size_t next;
        };

        std::array<frame, dom_max_depth> path;
        std::size_t used = 0;
        auto* from = &src;
        auto* to = this;
        for (;;) {
            if (auto* number = from->if_integer()) {
                to->data_.template emplace<basic_integer<A>>(*number, a);
            } else if (auto* bytes = from->if_byte_string()) {
                to->data_.template emplace<basic_byte_string<A>>(*bytes, a);
            } else if (auto* list = from->if_list()) {
                auto& dest = to->data_.template emplace<sequence>(a);
                dest.depth_ = list->depth_;
                dest.items_.reserve(list->size());
                path[used++] = {from, to, 0};
            } else {
                auto* dict = from->if_dictionary();
                auto& dest = to->data_.template emplace<map_type>(a);
                dest.depth_ = dict->depth_;
                dest.items_.reserve(dict->size());
                path[used++] = {from, to, 0};
            }
            for (;;) {
                if (!used)
                    return;
                auto& f = path[used - 1];
                if (auto* list = f.from->if_list()) {
                    if (f.next < list->size()) {
                        auto& items = boost::variant2::get<sequence>(f.to->data_).items_;
                        from = &list->items_[f.next++];
                        items.push_back(basic_value(a));
                        to = &items.back();
                        break;
                    }
                } else {
                    auto* dict = f.from->if_dictionary();
                    if (f.next < dict->size()) {
                        auto& items = boost::variant2::get<map_type>(f.to->data_).items_;
                        auto const& pair = dict->items_[f.next++];
                        items.emplace_back(basic_byte_string<A>(pair.first, a), basic_value(a));
                        from = &pair.second;
                        to = &items.back().second;
                        break;
                    }
                }
                --used;
            }
        }
    }

    static bool equal_tree(basic_value const& a, basic_value const& b) {
        struct frame {
            basic_value const* left;
            basic_value const* right;
            std::size_t next;
        };

        std::array<frame, dom_max_depth> path;
        std::size_t used = 0;
        auto* left = &a;
        auto* right = &b;
        for (;;) {
            if (left->kind() != right->kind())
                return false;
            if (auto* number = left->if_integer()) {
                if (*number != *right->if_integer())
                    return false;
            } else if (auto* bytes = left->if_byte_string()) {
                if (*bytes != *right->if_byte_string())
                    return false;
            } else {
                if (auto* list = left->if_list()) {
                    if (list->size() != right->if_list()->size())
                        return false;
                } else if (left->if_dictionary()->size() != right->if_dictionary()->size()) {
                    return false;
                }
                path[used++] = {left, right, 0};
            }
            for (;;) {
                if (!used)
                    return true;
                auto& f = path[used - 1];
                if (auto* list = f.left->if_list()) {
                    if (f.next < list->size()) {
                        left = &list->items_[f.next];
                        right = &f.right->if_list()->items_[f.next++];
                        break;
                    }
                } else {
                    auto* dict = f.left->if_dictionary();
                    if (f.next < dict->size()) {
                        auto const& x = dict->items_[f.next];
                        auto const& y = f.right->if_dictionary()->items_[f.next++];
                        if (x.first != y.first)
                            return false;
                        left = &x.second;
                        right = &y.second;
                        break;
                    }
                }
                --used;
            }
        }
    }

public:
    /** Allocator used for every owned descendant. */
    using allocator_type = A;

    /** The default value is integer zero. */
    basic_value()
        requires std::default_initializable<A>
        : basic_value(A{}) {}

    /** Builds zero with the selected allocator.
     @param a Destination allocator.
    */
    explicit basic_value(A const& a) : data_(boost::variant2::in_place_index<0>, a) {}

    /** Bencode has no null. */
    basic_value(std::nullptr_t) = delete;

    /** Constructs from an integral value without a floating-point intermediate.
     @tparam T Signed or unsigned integral source type.
     @param number Integer to represent exactly.
     @param a Destination allocator.
    */
    template <detail::dom_integer_type T>
    explicit basic_value(T number, A const& a = A{})
        : data_(boost::variant2::in_place_index<0>, number, a) {}

    /** Constructs directly from raw octets.
     @param s Payload to copy.
     @param a Destination allocator.
    */
    explicit basic_value(bytes_view s, A const& a = A{})
        : data_(boost::variant2::in_place_index<1>, s, a) {}

    /** Copies a sized character sequence as bytes.
     @param s Character sequence to copy.
     @param a Destination allocator.
    */
    explicit basic_value(std::string_view s, A const& a = A{})
        : data_(boost::variant2::in_place_index<1>, s, a) {}

    /** Copies an array, including any interior NULs.
     @tparam N Array extent including the terminating NUL, if any.
     @param s Array supplying the bytes.
     @param a Destination allocator.
    */
    template <std::size_t N>
    explicit basic_value(char const (&s)[N], A const& a = A{})
        : data_(boost::variant2::in_place_index<1>, s, a) {}

    /** Owns one native alternative.
     @note Moving transfers its allocator.
     @tparam T One of the four owning types with its forwarding qualifiers.
     @param item Value to copy or move.
    */
    template <class T>
        requires alternative<std::remove_cvref_t<T>>
    explicit basic_value(T&& item)
        : data_(boost::variant2::in_place_type<std::remove_cvref_t<T>>, std::forward<T>(item)) {}

    /** Rehomes an alternative in the requested allocator.
     @tparam T One of the four owning types with its forwarding qualifiers.
     @param item Value to copy or move.
     @param a Destination allocator.
    */
    template <class T>
        requires alternative<std::remove_cvref_t<T>>
    basic_value(T&& item, A const& a)
        : data_(boost::variant2::in_place_type<std::remove_cvref_t<T>>, std::forward<T>(item), a) {}

    /** Deep copy with allocator selection.
     @param src Source subtree.
    */
    basic_value(basic_value const& src)
        : basic_value(src, traits::select_on_container_copy_construction(src.get_allocator())) {}

    /** Deep copy with explicit allocator.
     @param src Source subtree.
     @param a Destination allocator.
    */
    basic_value(basic_value const& src, A const& a) : basic_value(a) { copy_tree(src, a); }

    /** Disposes of descendants without recursive traversal. */
    ~basic_value() noexcept {
        if (depth() > 1)
            drain();
    }

    /** Transfers the represented subtree and its allocator. */
    basic_value(basic_value&&) noexcept = default;

    /** Moves compatible storage or relocates it to the requested allocator.
     @param src Source subtree.
     @param a Destination allocator.
    */
    basic_value(basic_value&& src, A const& a) : data_(relocate(std::move(src.data_), a)) {}

    /** Prepares a full copy before replacing this value.
     @param src Source subtree.
     @return A reference to this value.
    */
    basic_value& operator=(basic_value const& src) {
        if (this != &src) {
            auto a = traits::propagate_on_container_copy_assignment::value ? src.get_allocator()
                                                                           : get_allocator();
            data_ = relocate(src.data_, a);
        }
        return *this;
    }

    /** Assigns by transfer when the allocator permits it.
     @param src Source subtree.
     @return A reference to this value.
    */
    basic_value& operator=(basic_value&& src) noexcept(
        traits::propagate_on_container_move_assignment::value || traits::is_always_equal::value) {
        if (this != &src) {
            if constexpr (traits::propagate_on_container_move_assignment::value) {
                data_ = std::move(src.data_);
            } else {
                data_ = relocate(std::move(src.data_), get_allocator());
            }
        }
        return *this;
    }

    /** Returns the active alternative's allocator.
     @return Allocator associated with this subtree.
    */
    [[nodiscard]] A get_allocator() const noexcept {
        return boost::variant2::visit([](auto const& x) { return x.get_allocator(); }, data_);
    }

    /** Identifies the represented Bencode type.
     @return The active kind.
    */
    [[nodiscard]] bencode::kind kind() const noexcept {
        return static_cast<bencode::kind>(data_.index());
    }

    /** Counts the maximum number of nested containers.
     @return Zero for a scalar or the longest path of nested containers.
    */
    [[nodiscard]] std::size_t depth() const noexcept {
        if (auto const* x = if_list()) {
            return x->depth();
        }
        if (auto const* x = if_dictionary()) {
            return x->depth();
        }
        return 0;
    }

    /** Tests whether the active kind is integer.
     @return True if the integer alternative is active.
    */
    [[nodiscard]] bool is_integer() const noexcept { return kind() == bencode::kind::integer; }

    /** Borrows the integer alternative or returns null.
     @return A read-only pointer on a type match, otherwise null.
    */
    [[nodiscard]] basic_integer<A> const* if_integer() const noexcept {
        return boost::variant2::get_if<basic_integer<A>>(&data_);
    }

    /** Borrows the integer alternative or reports a type mismatch.
     @return A read-only reference on a type match, otherwise a diagnostic.
    */
    [[nodiscard]] result<basic_integer<A> const&> try_as_integer() const noexcept {
        return checked<basic_integer<A>>();
    }

    /** Tests whether the active kind is byte_string.
     @return True if the byte_string alternative is active.
    */
    [[nodiscard]] bool is_byte_string() const noexcept {
        return kind() == bencode::kind::byte_string;
    }

    /** Borrows the byte_string alternative or returns null.
     @return A read-only pointer on a type match, otherwise null.
    */
    [[nodiscard]] basic_byte_string<A> const* if_byte_string() const noexcept {
        return boost::variant2::get_if<basic_byte_string<A>>(&data_);
    }

    /** Borrows the byte_string alternative or reports a type mismatch.
     @return A read-only reference on a type match, otherwise a diagnostic.
    */
    [[nodiscard]] result<basic_byte_string<A> const&> try_as_byte_string() const noexcept {
        return checked<basic_byte_string<A>>();
    }

    /** Tests whether the active kind is list.
     @return True if the list alternative is active.
    */
    [[nodiscard]] bool is_list() const noexcept { return kind() == bencode::kind::list; }

    /** Borrows the list alternative or returns null.
     @return A read-only pointer on a type match, otherwise null.
    */
    [[nodiscard]] basic_list<A> const* if_list() const noexcept {
        return boost::variant2::get_if<basic_list<A>>(&data_);
    }

    /** Borrows the list alternative or reports a type mismatch.
     @return A read-only reference on a type match, otherwise a diagnostic.
    */
    [[nodiscard]] result<basic_list<A> const&> try_as_list() const noexcept {
        return checked<basic_list<A>>();
    }

    /** Tests whether the active kind is dictionary.
     @return True if the dictionary alternative is active.
    */
    [[nodiscard]] bool is_dictionary() const noexcept {
        return kind() == bencode::kind::dictionary;
    }

    /** Borrows the dictionary alternative or returns null.
     @return A read-only pointer on a type match, otherwise null.
    */
    [[nodiscard]] basic_dictionary<A> const* if_dictionary() const noexcept {
        return boost::variant2::get_if<basic_dictionary<A>>(&data_);
    }

    /** Borrows the dictionary alternative or reports a type mismatch.
     @return A read-only reference on a type match, otherwise a diagnostic.
    */
    [[nodiscard]] result<basic_dictionary<A> const&> try_as_dictionary() const noexcept {
        return checked<basic_dictionary<A>>();
    }

    /** Checks storage compatibility before exchanging subtrees.
     @param other Object to exchange with this one.
     @return Success or an invalid argument diagnostic for incompatible allocators.
    */
    result<void> swap(basic_value& other) {
        if constexpr (!traits::propagate_on_container_swap::value) {
            if (get_allocator() != other.get_allocator()) {
                return fail(errc::invalid_argument, 0, stage::dom);
            }
        }
        data_.swap(other.data_);
        return {};
    }

    /** Compares structure and exact contents.
     @param a Left operand.
     @param b Right operand.
     @return True if both types and all nested values agree.
    */
    friend bool operator==(basic_value const& a, basic_value const& b) { return equal_tree(a, b); }
};

/** An owned list with default storage. */
using list = basic_list<>;
/** An owned dictionary with default storage. */
using dictionary = basic_dictionary<>;
/** An owned value with default storage. */
using value = basic_value<>;

}  // namespace webcpp::bencode

#endif  // WEBCPP_BENCODE_VALUE_HPP
