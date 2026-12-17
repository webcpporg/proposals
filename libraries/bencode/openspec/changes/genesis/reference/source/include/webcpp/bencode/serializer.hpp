// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_SERIALIZER_HPP
#define WEBCPP_BENCODE_SERIALIZER_HPP

#include <webcpp/bencode/config.hpp>

#include <webcpp/bencode/detail/write_packet.hpp>
#include <webcpp/bencode/value.hpp>

#include <boost/variant2/variant.hpp>

#include <utility>

namespace webcpp::bencode {

namespace views {
class value_view;
}

namespace detail {

/** Identifies indexed roots that can be traversed without materializing a tree. */
template <class Value>
inline constexpr bool write_source = std::same_as<Value, views::value_view>;

/** Allows an owning root with any supported byte allocator. */
template <class A>
inline constexpr bool write_source<basic_value<A>> = true;

}  // namespace detail

/** A resumable canonical traversal of one DOM or indexed value.

 The traversal borrows the source and uses only its own fixed stack. Keys are
 already strictly ordered by the DOM and index contracts. Indexed strings
 always receive a fresh minimal length. Use encoded_bytes() to obtain the
 original spelling. Work is linear in the encoded size plus the number of calls.
 @tparam Value A basic_value specialization or views::value_view.
 @tparam Capacity Physical capacity in simultaneously open containers.
*/
template <class Value, std::size_t Capacity = 64>
    requires detail::write_source<Value>
class basic_serializer {
    using list_iterator = decltype(std::declval<Value const&>().try_as_list()->begin());
    using pair_iterator = decltype(std::declval<Value const&>().try_as_dictionary()->begin());

    struct elements {
        list_iterator current, last;
    };

    struct members {
        pair_iterator current, last;
        bool value_pending{};
    };

    using frame = boost::variant2::variant<boost::variant2::monostate, elements, members>;

    // Reading a child may push another frame. Fixed storage keeps the
    // parent's iterators valid throughout that step.
    std::array<frame, Capacity> stack_{};
    std::size_t depth_{};
    Value const* pending_{};
    bool started_{};
    detail::write_packet packet_;

    result<void> enter(Value const& item) {
        if (item.is_integer()) {
            return packet_.integer(item.try_as_integer()->decimal());
        }
        if (item.is_byte_string()) {
            return packet_.string(item.try_as_byte_string()->view());
        }
        if (depth_ >= packet_.bounds.max_depth) {
            return packet_.reject(errc::depth_limit_exceeded);
        }
        if (depth_ >= Capacity) {
            return packet_.reject(errc::workspace_exhausted);
        }
        if (item.is_list()) {
            auto list = item.try_as_list();
            if (list->size() > packet_.bounds.max_list_elements) {
                return packet_.reject(errc::element_limit_exceeded);
            }
            stack_[depth_++] = elements{list->begin(), list->end()};
            return packet_.marker('l');
        }
        auto dictionary = item.try_as_dictionary();
        if (dictionary->size() > packet_.bounds.max_dictionary_entries) {
            return packet_.reject(errc::element_limit_exceeded);
        }
        stack_[depth_++] = members{dictionary->begin(), dictionary->end()};
        return packet_.marker('d');
    }

    result<void> prepare() {
        if (!packet_.empty()) {
            return {};
        }
        if (pending_) {
            return enter(*std::exchange(pending_, nullptr));
        }
        auto& top = stack_[depth_ - 1];
        if (auto* list = boost::variant2::get_if<elements>(&top)) {
            if (list->current != list->last) {
                auto ready = enter(*list->current);
                ++list->current;
                return ready;
            }
        } else if (auto* dict = boost::variant2::get_if<members>(&top)) {
            if (dict->current != dict->last) {
                auto const& pair = *dict->current;
                if (!dict->value_pending) {
                    dict->value_pending = true;
                    return packet_.string(pair.first.view());
                }
                dict->value_pending = false;
                auto ready = enter(pair.second);
                ++dict->current;
                return ready;
            }
        }
        top = boost::variant2::monostate{};
        --depth_;
        return packet_.marker('e');
    }

public:
    /** Creates an unbound cursor. */
    basic_serializer() = default;

    /** Starts a traversal, discarding a previous traversal and its diagnostic.
     @param source Root borrowed for the traversal.
     @param options Logical budgets for the new encoding.
     @pre The value, any backing index and all storage remain alive and
       unchanged until completion or reset. The cursor never owns these data.
     @return Success. Resource checks occur as values are visited.
    */
    [[nodiscard]] result<void> reset(Value const& source, serialize_options options = {}) {
        while (depth_ != 0) {
            stack_[--depth_] = boost::variant2::monostate{};
        }
        packet_.reset(options);
        pending_ = std::addressof(source);
        started_ = true;
        return {};
    }

    /** A retained cursor cannot borrow a temporary root. */
    result<void> reset(Value const&&, serialize_options = {}) = delete;

    /** Reports whether the last byte has been accepted.
     @return True after successful traversal and delivery of the complete root.
    */
    [[nodiscard]] bool done() const noexcept {
        return started_ && !pending_ && depth_ == 0 && packet_.empty() && !packet_.failure();
    }

    /** Counts accepted bytes across read and write_to calls.
     @return Length of the accepted prefix since the last reset.
    */
    [[nodiscard]] std::size_t bytes_written() const noexcept { return packet_.total(); }

    /** Fills the supplied buffer or reaches the end of one canonical root.
     @param output Writable storage that does not overlap the source or cursor.
     @return Bytes produced, zero after completion. An empty output with bytes
       pending reports insufficient_buffer without changing the cursor. For a
       traversal error, total includes the emitted prefix and consumed is the
       portion in this call. Discard the incomplete output.
    */
    [[nodiscard]] result<std::size_t> read(buffer output) {
        if (!started_) {
            return fail(errc::invalid_state, 0, stage::serialize);
        }
        if (packet_.failure()) {
            return *packet_.failure();
        }
        if (!done() && output.empty()) {
            auto d = fail(errc::insufficient_buffer, bytes_written(), stage::serialize);
            d.total = bytes_written();
            return d;
        }
        std::size_t n{};
        while (n < output.size() && !done()) {
            auto ready = prepare();
            if (!ready) {
                auto d = ready.error();
                d.consumed = n;
                return d;
            }
            n += packet_.copy_into(output.subspan(n));
        }
        return n;
    }

    /** Drains remaining segments to a synchronous sink without staging a copy.
     @tparam Sink Destination accepting whole segments synchronously.
     @param sink Destination for the unconsumed part of the encoding.
     @pre The sink does not re-enter the cursor or write over its source.
     @return Bytes accepted during this call or a sticky failure with the
       total accepted prefix length. A sink exception propagates to its caller.
    */
    template <byte_sink_for Sink>
    [[nodiscard]] result<std::size_t> write_to(Sink& sink) {
        if (!started_) {
            return fail(errc::invalid_state, 0, stage::serialize);
        }
        if (packet_.failure()) {
            return *packet_.failure();
        }
        auto const start = bytes_written();
        while (!done()) {
            auto ready = prepare();
            if (!ready) {
                return ready.error();
            }
            auto sent = packet_.send(sink);
            if (!sent) {
                return sent.error();
            }
        }
        return bytes_written() - start;
    }
};

/** Default-allocator DOM cursor with 64 container slots. */
using serializer = basic_serializer<value>;

}  // namespace webcpp::bencode

#endif  // WEBCPP_BENCODE_SERIALIZER_HPP
