// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_DETAIL_BUILD_VALUE_HPP
#define WEBCPP_BENCODE_DETAIL_BUILD_VALUE_HPP

#include <webcpp/bencode/config.hpp>

#include <boost/container/vector.hpp>
#include <optional>
#include <type_traits>
#include <utility>
#include <webcpp/bencode/events.hpp>
#include <webcpp/bencode/value.hpp>

namespace webcpp::bencode::detail {

/** Builds an owning tree by attaching completed subtrees to their parent.

 Each object frame keeps its pending key across nested values.
 @tparam A Byte allocator for the tree and construction workspace.
 @tparam Stable Whether the whole input stays available until the read ends.
*/
template <class A, bool Stable = false>
class dom_builder {
    using node = basic_value<A>;

    struct frame {
        std::optional<basic_array<A>> array;
        std::optional<basic_object<A>> dict;
        std::optional<basic_byte_string<A>> key;
    };

    using frames_alloc = typename std::allocator_traits<A>::template rebind_alloc<frame>;
    A alloc_;
    boost::container::vector<frame, frames_alloc> stack_;
    std::conditional_t<Stable, bytes_view, std::optional<basic_byte_string<A>>> scalar_;
    std::optional<node> root_;

    result<flow> attach(node item) {
        if (stack_.empty()) {
            root_.emplace(std::move(item));
        } else {
            auto& f = stack_.back();
            if (f.array) {
                auto added = f.array->push_back(std::move(item));
                if (!added)
                    return added.error();
            } else {
                auto added = f.dict->insert(std::move(*f.key), std::move(item));
                if (!added)
                    return added.error();
                f.key.reset();
            }
        }
        return flow::next;
    }

    result<flow> receive(event const& e) {
        using enum event_kind;
        switch (e.type) {
            case array_begin:
                stack_.emplace_back();
                stack_.back().array.emplace(alloc_);
                break;
            case dictionary_begin:
                stack_.emplace_back();
                stack_.back().dict.emplace(alloc_);
                break;
            case array_end:
            case dictionary_end: {
                auto& f = stack_.back();
                node subtree = f.array ? node(std::move(*f.array)) : node(std::move(*f.dict));
                stack_.pop_back();
                return attach(std::move(subtree));
            }
            case key: stack_.back().key.emplace(e.data, alloc_); break;
            case integer_begin:
            case bytes_begin:
                if constexpr (!Stable)
                    scalar_.emplace(alloc_);
                break;
            case integer_part:
            case bytes_part:
                if constexpr (!Stable)
                    scalar_->append_fragment(e.data, e.count);
                break;
            case integer_end: {
                auto n = basic_integer<A>::from_validated_decimal(as_text(payload(e)), alloc_);
                if constexpr (!Stable)
                    scalar_.reset();
                return attach(node(std::move(n)));
            }
            case bytes_end:
                if constexpr (Stable)
                    return attach(node(basic_byte_string<A>(payload(e), alloc_)));
                else {
                    node value(std::move(*scalar_));
                    scalar_.reset();
                    return attach(std::move(value));
                }
            case document_begin:
            case document_end: break;
        }
        return flow::next;
    }

    bytes_view payload(event const& e) const noexcept {
        if constexpr (Stable) {
            // The reader has consumed the complete scalar. Keep a minus sign
            // and exclude only the integer's closing 'e'.
            auto const end = e.type == event_kind::integer_end ? e.end - 1 : e.end;
            return scalar_.subspan(e.payload, end - e.payload);
        } else {
            return scalar_->view();
        }
    }

public:
    /** Accumulates disposable fragments in an unpublished owned scalar. */
    explicit dom_builder(A const& a)
        requires(!Stable)
        : alloc_(a), stack_(frames_alloc(a)) {}

    /** Reads scalar payloads directly from the complete source at their end event. */
    dom_builder(A const& a, bytes_view source)
        requires Stable
        : alloc_(a), stack_(frames_alloc(a)), scalar_(source) {}

    /** Consumes one event and associates a failure with its opening byte. */
    result<flow> operator()(event const& e) {
        auto r = dom_attempt([&] { return receive(e); });
        if (!r) {
            auto error = r.error();
            error.offset = {e.begin};
            return error;
        }
        return r;
    }

    /** Drops the incomplete tree, current scalar and any completed root. */
    void clear()
        requires(!Stable)
    {
        stack_.clear();
        scalar_.reset();
        root_.reset();
    }

    /** Transfers a completed root exactly once. */
    result<node> take() {
        if (!root_)
            return fail(errc::invalid_state);
        node out(std::move(*root_));
        root_.reset();
        return out;
    }
};

}  // namespace webcpp::bencode::detail

#endif  // WEBCPP_BENCODE_DETAIL_BUILD_VALUE_HPP
