// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_SERIALIZE_HPP
#define WEBCPP_BENCODE_SERIALIZE_HPP

#include <webcpp/bencode/config.hpp>

#include <webcpp/bencode/serializer.hpp>

#include <iterator>
#include <new>
#include <vector>

namespace webcpp::bencode {

/** Result of writing to a byte output iterator.
 @tparam Out Destination iterator type.
*/
template <class Out>
struct output_result {
    /** Destination position after the final byte. */
    Out out;
    /** Byte count advanced by this operation. */
    std::size_t written;
};

namespace detail {

/** Adapts an output iterator to the synchronous segment writer. */
template <class Out>
struct write_iterator_sink {
    /** Position that receives the next byte. */
    Out out;

    /** Emits the entire span and advances the output iterator. */
    result<void> write(bytes_view bytes) {
        for (auto octet : bytes) {
            *out++ = octet;
        }
        return {};
    }
};

}  // namespace detail

/** Emits one canonical root without allocating traversal storage.
 @tparam Capacity Maximum number of simultaneous container frames.
 @tparam Value Owning DOM value or indexed value view.
 @tparam Sink Synchronous all-or-error destination.
 @param source A complete DOM or indexed value.
 @param sink Destination accepting or refusing each segment as a unit.
 @param options Logical budgets. Capacity separately bounds the stack.
 @return Total bytes written or the first diagnostic. Earlier writes remain visible.
*/
template <std::size_t Capacity = 64, class Value, byte_sink_for Sink>
    requires detail::write_source<Value>
[[nodiscard]] result<std::size_t> serialize_to(Value const& source, Sink& sink,
                                               serialize_options options = {}) {
    basic_serializer<Value, Capacity> cursor;
    auto bound = cursor.reset(source, options);
    if (!bound) {
        return bound.error();
    }
    return cursor.write_to(sink);
}

/** Measures a canonical encoding without copying or scanning string payloads.
 @tparam Capacity Maximum number of simultaneous container frames.
 @tparam Value Owning DOM value or indexed value view.
 @param source Complete value to measure.
 @param options Logical budgets checked during traversal.
 @return Canonical byte count, which may differ from a view's encoded_size().
*/
template <std::size_t Capacity = 64, class Value>
    requires detail::write_source<Value>
[[nodiscard]] result<std::size_t> serialized_size(Value const& source,
                                                  serialize_options options = {}) {
    count_sink sink;
    return serialize_to<Capacity>(source, sink, options);
}

/** Measures and encodes one root into fixed storage without allocating.
 @tparam Capacity Maximum number of simultaneous container frames.
 @tparam Value Owning DOM value or indexed value view.
 @param source Complete value kept stable during measurement and emission.
 @param output Destination for the canonical bytes.
 @param options Logical budgets for both passes.
 @pre Output and immutable input do not overlap.
 @return Bytes written. An insufficient buffer remains untouched.
*/
template <std::size_t Capacity = 64, class Value>
    requires detail::write_source<Value>
[[nodiscard]] result<std::size_t> serialize_into(Value const& source, buffer output,
                                                 serialize_options options = {}) {
    auto size = serialized_size<Capacity>(source, options);
    if (!size) {
        return size.error();
    }
    if (*size > output.size()) {
        return fail(errc::insufficient_buffer, 0, stage::serialize);
    }
    span_sink sink(output);
    return serialize_to<Capacity>(source, sink, options);
}

/** Encodes with a caller-selected output allocator independent of the input.
 @tparam Capacity Maximum number of simultaneous container frames.
 @tparam Value Owning DOM value or indexed value view.
 @tparam Allocator Byte allocator of the returned vector.
 @param source A complete immutable value.
 @param alloc Allocator for the output octets.
 @param options Logical budgets.
 @return The complete output or an error. With exceptions enabled, a reported
   bad_alloc is translated to allocation_failure.
*/
template <std::size_t Capacity = 64, class Value, class Allocator>
    requires detail::write_source<Value>
[[nodiscard]] result<std::vector<std::byte, Allocator>> serialize_with_allocator(
    Value const& source, Allocator const& alloc, serialize_options options = {}) {
    auto size = serialized_size<Capacity>(source, options);
    if (!size) {
        return size.error();
    }
#ifndef WEBCPP_BENCODE_NO_EXCEPTIONS
    try {
#endif
        std::vector<std::byte, Allocator> output(alloc);
        if (*size > output.max_size()) {
            return fail(errc::size_limit_exceeded, 0, stage::serialize);
        }
        output.resize(*size);
        span_sink sink(output);
        auto written = serialize_to<Capacity>(source, sink, options);
        if (!written) {
            return written.error();
        }
        return output;
#ifndef WEBCPP_BENCODE_NO_EXCEPTIONS
    } catch (std::bad_alloc const&) {
        return fail(errc::allocation_failure, 0, stage::serialize);
    }
#endif
}

/** Produces canonical bytes without modifying the original data.
 @tparam Capacity Maximum number of simultaneous container frames.
 @tparam Value Owning DOM value or indexed value view.
 @param source Complete value kept stable during measurement and emission.
 @param options Logical budgets for both passes.
 @return The owned encoding or a diagnostic.
*/
template <std::size_t Capacity = 64, class Value>
    requires detail::write_source<Value>
[[nodiscard]] result<bytes> serialize(Value const& source, serialize_options options = {}) {
    return serialize_with_allocator<Capacity>(source, default_allocator{}, options);
}

/** Writes canonical bytes through an output iterator.
 @tparam Capacity Maximum number of simultaneous container frames.
 @tparam Value Owning DOM value or indexed value view.
 @tparam Out Iterator accepting individual octets.
 @param source Complete value to encode.
 @param output Iterator pointing to the first destination position.
 @param options Logical budgets checked during traversal.
 @pre The destination has space for the entire output and never invalidates
   the source. The iterator must signal exceptions itself. Use serialize_to
   with a fallible sink when partial external effects must be counted.
 @return The advanced iterator and count, or a diagnostic. No rollback.
*/
template <std::size_t Capacity = 64, class Value, std::output_iterator<std::byte> Out>
    requires detail::write_source<Value>
[[nodiscard]] result<output_result<Out>> serialize(Value const& source, Out output,
                                                   serialize_options options = {}) {
    detail::write_iterator_sink<Out> sink{std::move(output)};
    auto written = serialize_to<Capacity>(source, sink, options);
    if (!written) {
        return written.error();
    }
    return output_result<Out>{std::move(sink.out), *written};
}

}  // namespace webcpp::bencode

#endif  // WEBCPP_BENCODE_SERIALIZE_HPP
