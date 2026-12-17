// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_CODECS_HPP
#define WEBCPP_BENCODE_CODECS_HPP
#include <webcpp/bencode/config.hpp>

#include <webcpp/bencode/conversion.hpp>
#include <webcpp/bencode/encoder.hpp>
#include <webcpp/bencode/parse.hpp>
#include <webcpp/bencode/serialize.hpp>
#include <webcpp/codecs.hpp>

#include <functional>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>

namespace webcpp::bencode {

/** Binary whole-document format for the optional WebCPP Codecs integration.
 @tparam Context Mapping context or a reference wrapper bound with with_context().
*/
template <class Context = conversion_context>
struct basic_format {
    /** Public format identifier. */
    static constexpr std::string_view name = "bencode";
    /** The context supplied to the adaptation hooks. */
    using context_type = std::remove_cvref_t<std::unwrap_reference_t<Context>>;
    /** Logical budgets for both directions. */
    bencode::limits limits{};
    /** Optional collector, borrowed for the duration of each synchronous call. */
    std::optional<diagnostic>* collector{};
    /** Storage for a copyable policy or a reference wrapper. */
    Context context;
    /** Optional exclusive key storage, reused on every direct encoding pass. */
    std::optional<encoder_workspace> workspace{};

    /** Get the selected policy, unwrapping a context reference if present.
     @return A borrowed reference to the conversion policy.
    */
    context_type const& get_context() const noexcept { return context; }

    /** Publish only the native operation failure, preserving its complete diagnostic.
     @param problem Native failure to copy to the optional collector.
     @return The error code corresponding to the diagnostic.
    */
    boost::system::error_code report(diagnostic const& problem) const noexcept {
        if (collector)
            *collector = problem;
        return make_error_code(problem.code);
    }
};

/** Default binary format with strict framing and a default byte allocator. */
using format = basic_format<>;

namespace adapters {
/** Bind a caller-owned diagnostic collector.

 Keep the collector alive throughout every conversion.
 @tparam C Current storage and mapping policy.
 @param fmt Format whose other settings are preserved.
 @param collector Destination for native errors.
 @return A copy of the format bound to the collector.
*/
template <class C>
[[nodiscard]] basic_format<C> with_diagnostics(basic_format<C> fmt,
                                               std::optional<diagnostic>& collector) {
    fmt.collector = &collector;
    return fmt;
}

/** Borrow an lvalue mapping policy.

 Every format copy borrows the same object.
 @tparam C Prior context or reference wrapper.
 @tparam Policy Application mapping policy to borrow.
 @param base Format supplying limits, collector and scratch space.
 @param policy Object that must outlive the bound format.
 @return A format using the selected mapping policy.
*/
template <class C, class Policy>
[[nodiscard]] auto with_context(basic_format<C> const& base, Policy& policy) {
    return basic_format<decltype(std::cref(policy))>{base.limits, base.collector, std::cref(policy),
                                                     base.workspace};
}
}  // namespace adapters

namespace detail {
/** A writer supporting both the counting and emission passes. */
template <class T, class Context>
concept direct_writer = value_writable<T, encoder<count_sink>, Context> &&
                        value_writable<T, encoder<span_sink>, Context>;

/** Submit one adapted value and verify root completion before reporting its size. */
template <class Sink, class T, class C>
result<std::size_t> emit_typed(Sink& sink, T const& x, basic_format<C> const& fmt) {
    return convert_checked([&]() -> result<std::size_t> {
        auto settings = serialize_options{fmt.limits};
        auto out = fmt.workspace ? encoder<Sink>(sink, settings, *fmt.workspace)
                                 : encoder<Sink>(sink, settings);
        auto emitted = value_traits<T>::write(out, x, fmt.get_context());
        if (!emitted)
            return emitted.error();
        auto complete = out.finish();
        if (!complete)
            return complete.error();
        return out.bytes_written();
    });
}

// The count pass and byte pass share adaptation priority and policy. Direct writers
// operate without an intermediate DOM. Existing values also avoid an owning copy.
/** Measure or emit a complete value with the same policy in both passes. */
template <class T, class C>
result<std::size_t> transcode(basic_format<C> const& fmt, T const& x,
                              std::optional<buffer> output) {
    using context = typename basic_format<C>::context_type;
    if constexpr (direct_writer<T, context>) {
        count_sink count;
        auto size = emit_typed(count, x, fmt);
        if (!size || !output)
            return size;
        if (*size > output->size())
            return fail(errc::insufficient_buffer, 0, stage::serialize);
        span_sink sink(*output);
        auto actual = emit_typed(sink, x, fmt);
        if (actual && *actual != *size)
            return fail(errc::invalid_state, 0, stage::convert);
        return actual;
    } else {
        auto process = [&](auto const& tree) {
            serialize_options settings{fmt.limits};
            return output ? serialize_into(tree, *output, settings)
                          : serialized_size(tree, settings);
        };
        if constexpr (std::same_as<T, context_value<context>>) {
            return process(x);
        } else {
            auto tree = value_from(x, fmt.get_context());
            if (!tree)
                return tree.error();
            return process(*tree);
        }
    }
}

/** Translate native size failures to the Codecs sentinel values. */
inline std::size_t refusal_size(errc code) noexcept {
    if (code == errc::output_limit_exceeded || code == errc::size_limit_exceeded) {
        return (std::numeric_limits<std::size_t>::max)();
    }
    return 0;
}
}  // namespace detail
}  // namespace webcpp::bencode

namespace webcpp::codecs {
/** Clear the Bencode collector exactly at a public conversion boundary. */
template <class C>
struct operation_entry<bencode::basic_format<C>> {
    /** Called once before any core token preflight. */
    static void begin(bencode::basic_format<C> const& fmt) noexcept {
        if (fmt.collector)
            fmt.collector->reset();
    }
};

/** Binary integration for each independently supported direction. */
template <class C, class T>
struct value_codec<bencode::basic_format<C>, T> {
    /** The bound Bencode policy. */
    using format_type = bencode::basic_format<C>;
    /** The unwrapped conversion context. */
    using context = typename format_type::context_type;
    /** The value type used for a strict whole-document read. */
    using tree_type = bencode::detail::context_value<context>;
    /** The format produces bytes. */
    static constexpr output_kind output = output_kind::bytes;

    /** Whether this context permits direct encoding or construction of a DOM. */
    static constexpr bool writable =
        bencode::detail::direct_writer<T, context> || bencode::value_convertible<T, context>;

    /** Silent size query. Size refusals saturate, other failures return zero. */
    static std::size_t encoded_size(format_type const& fmt, T const& x)
        requires writable
    {
        auto count = bencode::detail::transcode(fmt, x, std::nullopt);
        return count ? *count : bencode::detail::refusal_size(count.error().code);
    }

    /** Emit one canonical document into caller storage after checking its capacity. */
    static result<std::size_t> encode(format_type const& fmt, T const& x,
                                      std::span<std::uint8_t> out)
        requires writable
    {
        auto size = bencode::detail::transcode(fmt, x, std::as_writable_bytes(out));
        if (!size)
            return fmt.report(size.error());
        return *size;
    }

    /** Produce a composition intermediate without mutating diagnostic observers. */
    static result<std::size_t> encode_for_size(format_type fmt, T const& x,
                                               std::span<std::uint8_t> out)
        requires writable
    {
        fmt.collector = nullptr;
        return encode(fmt, x, out);
    }

    /** Decode one strict document. A result may never borrow the temporary tree. */
    static result<T> decode(format_type const& fmt, std::span<std::uint8_t const> input)
        requires(bencode::value_readable<T, tree_type, context> && !bencode::borrows_value<T>)
    {
        auto const& policy = fmt.get_context();
        auto tree = bencode::parse(std::as_bytes(input), bencode::parse_options{fmt.limits},
                                   bencode::detail::conversion_allocator(policy));
        if (!tree)
            return fmt.report(tree.error());
        if constexpr (std::same_as<T, tree_type>) {
            return std::move(*tree);
        } else {
            auto converted = bencode::value_to<T>(*tree, policy);
            if (!converted)
                return fmt.report(converted.error());
            return std::move(*converted);
        }
    }
};
}  // namespace webcpp::codecs
#endif  // WEBCPP_BENCODE_CODECS_HPP
