// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_WIRE_OUTPUT_HPP
#define WEBCPP_WIRE_OUTPUT_HPP

#include <webcpp/wire/config.hpp>

#include <webcpp/wire/error.hpp>
#include <webcpp/wire/schema.hpp>

#include <boost/container/vector.hpp>
#include <boost/mp11.hpp>
#include <boost/variant2/variant.hpp>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <ranges>
#include <type_traits>
#include <utility>

namespace webcpp::wire {

/** The record key order a writer selects, declaration order by default.
    @param w Structural writer.
    @return The policy for the current output.
*/
template <class W>
[[nodiscard]] key_order record_order_of(W const& w) noexcept {
    if constexpr (requires {
                      { w.record_order() } -> std::convertible_to<key_order>;
                  })
        return w.record_order();
    else
        return key_order::declaration;
}

namespace detail {

/** A writer that orders dynamic map keys with its own comparator. */
template <class W, class K>
concept sorting_writer = requires(W const& w, K const& a, K const& b) {
    { w.map_key_less(a, b) } -> std::convertible_to<bool>;
};

template <class W, class K>
bool sorts_map_keys(W const& w) {
    if constexpr (!sorting_writer<W, K>)
        return false;
    else if constexpr (requires {
                           { w.sort_map_keys() } -> std::convertible_to<bool>;
                       })
        return w.sort_map_keys();
    else
        return true;
}

template <class R>
std::optional<std::size_t> size_hint(R const& r) {
    if constexpr (std::ranges::sized_range<R const>)
        return static_cast<std::size_t>(std::ranges::size(r));
    else
        return std::nullopt;
}

template <class T, class B>
struct output_state;

/** Hold the traversal state of the active member of a record only. */
template <class T, class B>
class member_state {
    template <class D>
    using state = output_state<std::remove_cvref_t<decltype(std::declval<T&>().*D::pointer)>, B>;
    using types = boost::mp11::mp_unique<boost::mp11::mp_transform<state, public_members<T>>>;
    boost::mp11::mp_rename<boost::mp11::mp_push_front<types, boost::variant2::monostate>,
                           boost::variant2::variant>
        active_;

public:
    template <class M>
    output_state<M, B>& get() {
        if (auto* current = boost::variant2::get_if<output_state<M, B>>(&active_))
            return *current;
        return active_.template emplace<output_state<M, B>>();
    }

    void finish() { active_.template emplace<0>(); }
};

/** A scalar leaf is submitted in a single step. */
template <class T, class B>
struct output_state {
    bool active() const noexcept { return false; }

    template <class W>
    auto operator()(T const& value, W& w) {
        return w.leaf(value);
    }
};

/** Keep one iterator and the state of the current element. */
template <class T, class B>
    requires sequence_for<T, B>
struct output_state<T, B> {
    std::optional<std::ranges::iterator_t<T const>> position;
    [[no_unique_address]] output_state<std::ranges::range_value_t<T const>, B> child;

    bool active() const noexcept { return position.has_value(); }

    template <class W>
    auto operator()(T const& items, W& w) {
        if (!position) {
            auto status = w.begin_sequence(size_hint(items));
            if (status)
                position.emplace(std::ranges::begin(items));
            return status;
        }
        if (*position == std::ranges::end(items)) {
            auto status = w.end_sequence();
            if (status)
                position.reset();
            return status;
        }
        auto status = child(**position, w);
        if (status && !child.active())
            ++*position;
        return status;
    }
};

/** Borrow stable entries, ordering their addresses only when the writer asks. */
template <class T, class B>
    requires map_for<T, B>
struct output_state<T, B> {
    using entry = std::ranges::range_value_t<T const>;
    boost::container::vector<entry const*> order;
    std::size_t index{};
    enum class step { start, key, value } state{};
    [[no_unique_address]] output_state<typename T::mapped_type, B> child;

    bool active() const noexcept { return state != step::start; }

    template <class W>
    auto operator()(T const& items, W& w) {
        using K = typename T::key_type;
        if (!active()) {
            auto status = w.begin_map(size_hint(items));
            if (!status)
                return status;
            order.clear();
            if constexpr (std::ranges::sized_range<T const>)
                order.reserve(std::ranges::size(items));
            for (auto const& item : items)
                order.push_back(std::addressof(item));
            if constexpr (sorting_writer<W, K>) {
                if (sorts_map_keys<W, K>(w)) {
                    auto less = [&w](entry const* a, entry const* b) {
                        return w.map_key_less(a->first, b->first);
                    };
                    if (!std::is_sorted(order.begin(), order.end(), less))
                        std::sort(order.begin(), order.end(), less);
                }
            }
            index = 0;
            state = step::key;
            return status;
        }
        if (index == order.size()) {
            auto status = w.end_map();
            if (status) {
                order.clear();
                state = step::start;
            }
            return status;
        }
        auto const& item = *order[index];
        if (state == step::key) {
            auto status = w.map_key(item.first);
            if (status)
                state = step::value;
            return status;
        }
        auto status = child(item.second, w);
        if (status && !child.active()) {
            ++index;
            state = step::key;
        }
        return status;
    }
};

/** Visit members in the selected precomputed order, holding one member state. */
template <class T, class B>
    requires record_for<T, B>
struct output_state<T, B> {
    using layout = record_schema<T, B>;
    member_state<T, B> child;
    std::array<std::size_t, layout::count> const* order{};
    std::size_t index{};
    enum class step { start, key, value } state{};

    bool active() const noexcept { return state != step::start; }

    template <class W>
    auto operator()(T const& item, W& w) {
        if (!active()) {
            auto status = w.begin_record(layout::count);
            if (status) {
                order = &layout::permutation(record_order_of(w));
                index = 0;
                state = step::key;
            }
            return status;
        }
        if (index == layout::count) {
            auto status = w.end_record();
            if (status)
                state = step::start;
            return status;
        }
        if constexpr (layout::count == 0) {
            std::unreachable();  // index == count was handled above
        } else {
            auto const member = (*order)[index];
            if (state == step::key) {
                auto status = w.field(layout::declared[member]);
                if (status)
                    state = step::value;
                return status;
            }
            return layout::visit(item, member, [&](auto const& field) {
                using M = std::remove_cvref_t<decltype(field)>;
                auto& cursor = child.template get<M>();
                auto status = cursor(field, w);
                if (status && !cursor.active()) {
                    child.finish();
                    ++index;
                    state = step::key;
                }
                return status;
            });
        }
    }
};

}  // namespace detail

/** A resumable output traversal of one borrowed application value.

    Each successful call submits exactly one operation to the writer: a
    container boundary, a record field key, a map key or a leaf. A failed
    call leaves the traversal where it was, so the caller can stop. Record
    keys follow the writer's precomputed order. Map entries follow source
    iteration, or the writer's comparator when it sorts keys, using O(n)
    borrowed pointers. No step builds a document or a textual intermediate.

    Keep the source and every referenced element alive and unchanged until
    the traversal finishes or is abandoned. Allocation and iterator
    exceptions propagate.

    The writer protocol: `begin_record(count)`, `field(key)`, `end_record()`,
    `begin_sequence(size)`, `end_sequence()`, `begin_map(size)`, `end_map()`,
    `map_key(key)` and `leaf(value)` return one result type contextually
    convertible to bool. Optional `record_order()`, `map_key_less(a, b)` and
    `sort_map_keys()` select the order.
    @tparam T Supported source type.
    @tparam B Format binding.
*/
template <class T, class B>
    requires source_for<T, B>
class output_traversal {
    T const* source_;
    detail::output_state<T, B> state_{};
    bool started_{};

public:
    /** Bind a stable source.
        @param source Root value, kept alive and unchanged during traversal.
    */
    explicit output_traversal(T const& source) noexcept : source_(std::addressof(source)) {}

    /** Submit the next operation.
        @param w Structural writer.
        @return The writer's result for the submitted operation.
    */
    template <class W>
    auto operator()(W& w) {
        started_ = true;
        return state_(*source_, w);
    }

    /** Whether the root has been delivered completely.
        @return True after the last operation of the root succeeded.
    */
    [[nodiscard]] bool done() const noexcept { return started_ && !state_.active(); }
};

}  // namespace webcpp::wire

#endif  // WEBCPP_WIRE_OUTPUT_HPP
