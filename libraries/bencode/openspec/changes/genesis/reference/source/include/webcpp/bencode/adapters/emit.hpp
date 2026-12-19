// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_ADAPTERS_EMIT_HPP
#define WEBCPP_BENCODE_ADAPTERS_EMIT_HPP
#include <webcpp/bencode/config.hpp>

#include <webcpp/bencode/adapters/record.hpp>

#include <boost/container/vector.hpp>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <ranges>
#include <type_traits>
#include <utility>

namespace webcpp::bencode {
namespace adapters::detail {
// Each call submits exactly one operation. A child stays active until its
// closing marker. An inactive state can be reused for the next sibling.
/** Emit a scalar in a single step without retaining any state. */
template <class T>
struct emit_state {
    /** Report that a scalar has no remaining steps. */
    bool active() const noexcept { return false; }

    /** Submit the entire scalar to the writer. */
    result<void> operator()(T const& value, auto& writer) {
        if constexpr (number<T>)
            return writer.integer(value);
        else
            return writer.bytes(as_bytes(value));
    }
};

/** Keep one iterator and the state of its current element. */
template <sequence T>
struct emit_state<T> {
    /** Current borrowed position, absent outside the array. */
    std::optional<std::ranges::iterator_t<T const>> position;
    /** Traversal of the current element. */
    [[no_unique_address]] emit_state<std::ranges::range_value_t<T const>> child;

    /** Test whether the array has an outstanding end marker. */
    bool active() const noexcept { return position.has_value(); }

    /** Advance the current element or write an array marker. */
    result<void> operator()(T const& items, auto& writer) {
        if (!position) {
            position.emplace(std::ranges::begin(items));
            return writer.begin_array();
        }
        if (*position == std::ranges::end(items)) {
            position.reset();
            return writer.end_array();
        }
        auto status = child(**position, writer);
        if (status && !child.active())
            ++*position;
        return status;
    }
};

/** Borrow stable entries and sort their addresses by unsigned key bytes. */
template <mapping T>
struct emit_state<T> {
    /** Map entry exposed by const iteration. */
    using entry = std::ranges::range_value_t<T const>;
    /** Entry addresses sorted by the bytes of the keys. */
    boost::container::vector<entry const*> order;
    /** Next entry in canonical order. */
    std::size_t index{};
    /** Next operation in the dictionary traversal. */
    enum class step {
        /** Enter the dictionary. */
        start,
        /** Submit a key or the final delimiter. */
        key,
        /** Continue the value associated with this key. */
        value
    };
    /** Active traversal phase. */
    step state{};
    /** Traversal of the mapped value. */
    [[no_unique_address]] emit_state<typename T::mapped_type> child;

    /** Test whether the dictionary is open. */
    bool active() const noexcept { return state != step::start; }

    /** Advance one entry in canonical order or write a dictionary marker. */
    result<void> operator()(T const& items, auto& writer) {
        if (!active()) {
            auto status = writer.begin_object();
            if (!status)
                return status;
            if constexpr (std::ranges::sized_range<T const>)
                order.reserve(std::ranges::size(items));
            for (auto const& item : items)
                order.push_back(std::addressof(item));
            auto before_key = [](entry const* a, entry const* b) {
                return byte_less{}(as_bytes(a->first), as_bytes(b->first));
            };
            if (!std::is_sorted(order.begin(), order.end(), before_key))
                std::sort(order.begin(), order.end(), before_key);
            index = 0;
            state = step::key;
            return status;
        }
        if (index == order.size()) {
            order.clear();
            state = step::start;
            return writer.end_object();
        }
        auto const& item = *order[index];
        if (state == step::key) {
            state = step::value;
            return writer.key(item.first);
        }
        auto status = child(item.second, writer);
        if (status && !child.active()) {
            ++index;
            state = step::key;
        }
        return status;
    }
};

/** Dispatch fields in schema order and store only the active field state. */
template <record T>
struct emit_state<T> {
    /** Fields sorted by effective key. */
    using layout = schema<T>;
    /** Traversal of the current member. */
    field_state<T, emit_state> child;
    /** Position of the member in wire order. */
    std::size_t index{};
    /** Next operation in the dictionary traversal. */
    enum class step {
        /** Enter the dictionary. */
        start,
        /** Submit a key or the final delimiter. */
        key,
        /** Continue the value associated with this key. */
        value
    };
    /** Active traversal phase. */
    step state{};

    /** Test whether the record still has output. */
    bool active() const noexcept { return state != step::start; }

    /** Advance the active member or write its dictionary framing. */
    result<void> operator()(T const& item, auto& writer) {
        if (!active()) {
            index = 0;
            state = step::key;
            return writer.begin_object();
        }
        if (index == layout::count) {
            state = step::start;
            return writer.end_object();
        }
        if (state == step::key) {
            state = step::value;
            return writer.key(layout::names[index]);
        }
        return layout::visit(item, index, [&](auto const& field) {
            using M = std::remove_cvref_t<decltype(field)>;
            auto& cursor = child.template get<M>();
            auto status = cursor(field, writer);
            if (status && !cursor.active()) {
                child.finish();
                ++index;
                state = step::key;
            }
            return status;
        });
    }
};
}  // namespace adapters::detail

/** Bind a scalar, described record, sequence or map for canonical traversal.

    Keep the source and all referenced elements alive and unchanged until the
    traversal finishes or is abandoned. Array order follows iteration. Record
    fields use compile-time byte order. A map with n entries uses O(n) borrowed
    pointers and O(n log n) comparisons, or O(n) comparisons if already ordered.
    No cursor step builds a document. Allocation and iterator exceptions propagate.
    Application overloads of bencode_cursor are found by argument-dependent
    lookup and must perform one encoder operation per successful step.
    @tparam T Supported application source type.
    @param source Borrowed root, kept alive and unchanged until completion.
    @return A stateful cursor for one canonical traversal.
*/
template <adapters::detail::source T>
auto bencode_cursor(T const& source) {
    return [&source, state = adapters::detail::emit_state<T>{}](auto& writer) mutable {
        return state(source, writer);
    };
}
}  // namespace webcpp::bencode
#endif
