// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_CBOR_ADAPTERS_DOCUMENT_HPP
#define WEBCPP_CBOR_ADAPTERS_DOCUMENT_HPP
#include <algorithm>
#include <array>
#include <cstring>
#include <iterator>
#include <optional>
#include <type_traits>
#include <webcpp/cbor/adapters/context.hpp>
#include <webcpp/cbor/codecs.hpp>
#include <webcpp/cbor/config.hpp>
#include <webcpp/cbor/detail/document_date.hpp>
#include <webcpp/cbor/detail/document_number.hpp>
#include <webcpp/document/containers.hpp>
#include <webcpp/document/document.hpp>
#include <webcpp/document/literal.hpp>
#include <webcpp/document/value.hpp>

namespace webcpp::cbor::adapters {
/** Explicit date semantics for document values. */
enum class date_mapping {
    /** Dates and date tags are unsupported. */ disabled,
    /** Tag 0, UTC, four-digit years and exact milliseconds. */ utc_rfc3339,
    /** Tag 1 with native integer or exactly representable binary seconds. */ epoch_seconds_exact
};
/** Numeric wire representation, independent of document's normalized numeric storage. */
enum class document_number_mapping {
    /** Use native integer encoding whenever it preserves the numeric value. */ prefer_integer,
    /** Encode finite decimal values as tag 4, including integral decimals. */ decimal_fraction
};
/** One borrowed key/value record in deterministic map-order workspace.
 @tparam Traits Document representation policy.
 @tparam Storage Document image ownership policy.
*/
template <class Traits, class Storage>
using document_order_entry =
    typename decltype(std::declval<webcpp::document::basic_const_value<Traits, Storage>>()
                          .entries()
                          .begin())::value_type;

/** Explicit document storage, exact mapping policies and temporary workspace.
 @tparam Traits Document representation policy.
 @tparam Storage Owned or external image policy.
 @note All spans are borrowed and must remain valid for the operation. The external image
 must also outlive the returned document. Scratch and backing spans must not overlap each other
 or input/output storage. No scratch arena silently falls back to an allocator.
*/
template <class Traits = webcpp::document::default_traits, class Storage = webcpp::document::owned>
struct document_context {
    /** Maximum owned image capacity in bytes. */ std::uint64_t max_bytes =
        webcpp::document::default_max_bytes;
    /** Aligned external image storage; unused for owned construction. */ std::span<std::byte>
        backing{};
    /** Joining space for a fragmented string, key, bytes value or date text. */
    std::span<std::uint8_t> string_workspace{};
    /** Base-10 coefficient digits for bignums requiring more than the inline 64 digits. */
    std::span<std::uint8_t> number_workspace{};
    /** Records for the sum of entry counts of simultaneously open deterministic maps. */
    std::span<document_order_entry<Traits, Storage>> map_order{};
    /** Dates are unsupported unless a mapping is selected. */ date_mapping dates =
        date_mapping::disabled;
    /** Preferred wire form of finite decimal values. */
    document_number_mapping numbers = document_number_mapping::prefer_integer;
};
}  // namespace webcpp::cbor::adapters

namespace webcpp::cbor::detail {
/** Copies matching context settings, or selects the documented owned defaults. */
template <class Traits, class Storage, class Context>
adapters::document_context<Traits, Storage> document_settings(Context const& context) {
    if constexpr (std::same_as<Context, adapters::document_context<Traits, Storage>>)
        return context;
    else
        return {};
}

/** Maps public document failures without exposing private implementation types. */
inline errc document_error(boost::system::error_code const& error) {
    if (error == webcpp::document::errc::capacity)
        return errc::output_too_small;
    if (error == webcpp::document::errc::range)
        return errc::number_out_of_range;
    return errc::unsupported_representation;
}

/** Fetches one required pull event, retaining parser diagnostics. */
template <class Reader>
basic_result<basic_event_view<typename Reader::traits_type>, typename Reader::traits_type>
document_next(Reader& reader) {
    auto next = reader.next();
    if (!next)
        return next.error();
    if (!*next)
        return reader.failure(errc::unexpected_eof);
    return **next;
}

/** Joins only physically fragmented payloads, borrowing contiguous complete-buffer bytes. */
template <class Reader>
basic_result<bytes_view, typename Reader::traits_type> document_blob(
    Reader& reader, event_kind opening, std::span<std::uint8_t> scratch) {
    const bool text = opening == event_kind::begin_text;
    bytes_view data{};
    bool copied = false;
    for (;;) {
        auto event = document_next(reader);
        if (!event)
            return event.error();
        if (event->type() == (text ? event_kind::end_text : event_kind::end_bytes))
            return data;
        bytes_view part{};
        if (event->type() == event_kind::text_part) {
            const auto string = *event->as_text_part();
            part = {reinterpret_cast<std::uint8_t const*>(string.data()), string.size()};
        } else if (event->type() == event_kind::bytes_part)
            part = *event->as_bytes_part();
        else
            continue;
        if (part.empty())
            continue;
        if (data.empty() && !copied) {
            data = part;
            continue;
        }
        if (!copied && data.data() + data.size() == part.data()) {
            data = bytes_view(data.data(), data.size() + part.size());
            continue;
        }
        if (data.size() > scratch.size() || part.size() > scratch.size() - data.size())
            return reader.failure(errc::workspace_too_small, error_stage::resource);
        if (!copied) {
            std::memcpy(scratch.data(), data.data(), data.size());
            copied = true;
        }
        std::memcpy(scratch.data() + data.size(), part.data(), part.size());
        data = bytes_view(scratch.data(), data.size() + part.size());
    }
}

/** Reads a native or bignum integer coefficient, preserving arbitrary leading/trailing zeros. */
template <class Reader>
basic_result<bool, typename Reader::traits_type> document_mantissa(
    Reader& reader, basic_event_view<typename Reader::traits_type> const& first,
    document_coefficient& coefficient) {
    if (first.type() == event_kind::unsigned_integer ||
        first.type() == event_kind::negative_integer) {
        const bool negative = first.type() == event_kind::negative_integer;
        if (!coefficient.assign(*first.as_uint64()) ||
            (negative && !coefficient.multiply_add(1, 1)))
            return reader.failure(errc::workspace_too_small, error_stage::resource);
        return negative;
    }
    if (first.type() != event_kind::tag || (*first.as_uint64() != 2 && *first.as_uint64() != 3))
        return reader.failure(errc::invalid_tag_content);
    const bool negative = *first.as_uint64() == 3;
    auto opening = document_next(reader);
    if (!opening)
        return opening.error();
    if (opening->type() != event_kind::begin_bytes)
        return reader.failure(errc::invalid_tag_content);
    coefficient.size = 0;
    for (;;) {
        auto next = document_next(reader);
        if (!next)
            return next.error();
        if (next->type() == event_kind::end_bytes)
            break;
        if (next->type() != event_kind::bytes_part)
            continue;
        for (auto byte : *next->as_bytes_part())
            if (!coefficient.multiply_add(256, byte))
                return reader.failure(errc::workspace_too_small, error_stage::resource);
    }
    if (negative && !coefficient.multiply_add(1, 1))
        return reader.failure(errc::workspace_too_small, error_stage::resource);
    return negative;
}

/** Consumes one exact document number, including tag-4 native/bignum mantissas. */
template <class Number, class Reader, class Context>
basic_result<Number, typename Reader::traits_type> read_document_number(
    Reader& reader, basic_event_view<typename Reader::traits_type> first, Context const& context) {
    if (first.type() == event_kind::floating_point) {
        const auto bits = *first.as_float_bits();
        if constexpr (std::same_as<Number, double>)
            return as_double(bits);
        else {
            const auto digits = exact_binary_digits(bits);
            if (!digits)
                return reader.failure(errc::number_out_of_range);
            const auto value = exact_document_number<Number>(*digits);
            if (!value)
                return reader.failure(errc::number_out_of_range);
            return *value;
        }
    }
    std::int64_t exponent = 0;
    const bool fraction = first.type() == event_kind::tag && *first.as_uint64() == 4;
    if (fraction) {
        auto opening = document_next(reader);
        if (!opening)
            return opening.error();
        if (opening->type() != event_kind::begin_array ||
            (*opening->as_count() && **opening->as_count() != 2))
            return reader.failure(errc::invalid_tag_content);
        auto power = document_next(reader);
        if (!power)
            return power.error();
        if (power->type() != event_kind::unsigned_integer &&
            power->type() != event_kind::negative_integer)
            return reader.failure(errc::invalid_tag_content);
        const auto argument = *power->as_uint64();
        if (argument > static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)()))
            return reader.failure(errc::number_out_of_range);
        exponent = power->type() == event_kind::negative_integer
                       ? -static_cast<std::int64_t>(argument) - 1
                       : static_cast<std::int64_t>(argument);
        auto mantissa = document_next(reader);
        if (!mantissa)
            return mantissa.error();
        first = *mantissa;
    }
    std::array<std::uint8_t, 64> local{};
    document_coefficient coefficient{context.number_workspace.size() > local.size()
                                         ? context.number_workspace
                                         : std::span<std::uint8_t>(local)};
    auto negative = document_mantissa(reader, first, coefficient);
    if (!negative)
        return negative.error();
    if (fraction) {
        auto ending = document_next(reader);
        if (!ending)
            return ending.error();
        if (ending->type() != event_kind::end_array || *ending->as_uint64() != 2)
            return reader.failure(errc::invalid_tag_content);
    }
    const auto digits = coefficient.normalized(*negative, exponent);
    if (!digits)
        return reader.failure(errc::number_out_of_range);
    const auto value = exact_document_number<Number>(*digits);
    if (!value)
        return reader.failure(errc::number_out_of_range);
    return *value;
}

/** Consumes the selected exact date representation, rejecting any mismatched tag or precision. */
template <class Reader, class Context>
basic_result<webcpp::document::date_ms, typename Reader::traits_type> read_document_date(
    Reader& reader, std::uint64_t tag, Context const& context) {
    using adapters::date_mapping;
    if (context.dates == date_mapping::disabled ||
        (tag == 0 && context.dates != date_mapping::utc_rfc3339) ||
        (tag == 1 && context.dates != date_mapping::epoch_seconds_exact))
        return reader.failure(errc::unsupported_representation);
    auto content = document_next(reader);
    if (!content)
        return content.error();
    std::optional<std::int64_t> milliseconds;
    if (tag == 0) {
        if (content->type() != event_kind::begin_text)
            return reader.failure(errc::invalid_tag_content);
        auto bytes = document_blob(reader, event_kind::begin_text, context.string_workspace);
        if (!bytes)
            return bytes.error();
        milliseconds =
            parse_document_date({reinterpret_cast<char const*>(bytes->data()), bytes->size()});
    } else {
        if (content->type() == event_kind::floating_point)
            milliseconds = document_epoch_milliseconds(*content->as_float_bits());
        else if (content->type() == event_kind::unsigned_integer ||
                 content->type() == event_kind::negative_integer) {
            const bool negative = content->type() == event_kind::negative_integer;
            const auto argument = *content->as_uint64();
            const auto limit =
                static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)()) / 1000;
            if (argument <= limit && (!negative || argument < limit)) {
                const auto seconds = negative ? -static_cast<std::int64_t>(argument) - 1
                                              : static_cast<std::int64_t>(argument);
                milliseconds = seconds * 1000;
            }
        } else
            return reader.failure(errc::invalid_tag_content);
    }
    if (!milliseconds)
        return reader.failure(errc::number_out_of_range);
    return webcpp::document::date_ms{std::chrono::milliseconds{*milliseconds}};
}

/** Builds one owned/external document using only public result-returning APIs. */
template <class DocumentTraits, class Storage, class Reader, class Context>
basic_result<webcpp::document::basic_document<DocumentTraits, Storage>,
             typename Reader::traits_type>
read_document(Reader& reader, Context const& supplied) {
    namespace doc = webcpp::document;
    using traits = typename Reader::traits_type;
    using document_type = doc::basic_document<DocumentTraits, Storage>;
    using handle = doc::basic_value<DocumentTraits, Storage>;
    const auto context = document_settings<DocumentTraits, Storage>(supplied);
    auto made = [&] {
        if constexpr (std::same_as<Storage, doc::owned>)
            return document_type::create(context.max_bytes);
        else
            return doc::format<DocumentTraits>(context.backing);
    }();
    if (!made)
        return reader.failure(document_error(made.error()), error_stage::resource);

    struct frame {
        std::optional<handle> value{};
        std::uint64_t index{};
        bool map{}, key = true;
        std::optional<handle> target{};
    };

    std::array<frame, traits::max_depth> stack{};
    std::size_t used = 0;
    bool root_complete = false;
    for (;;) {
        auto event = document_next(reader);
        if (!event)
            return event.error();
        const auto type = event->type();
        if (type == event_kind::document_begin)
            continue;
        if (type == event_kind::document_end) {
            if (!root_complete || used != 0)
                return reader.failure(errc::invalid_state);
            return std::move(*made);
        }
        if (type == event_kind::end_array || type == event_kind::end_map) {
            if (used == 0)
                return reader.failure(errc::invalid_state);
            --used;
            if (used == 0)
                root_complete = true;
            continue;
        }
        if (used != 0 && stack[used - 1].map && stack[used - 1].key) {
            if (type != event_kind::begin_text)
                return reader.failure(errc::unsupported_representation);
            auto bytes = document_blob(reader, type, context.string_workspace);
            if (!bytes)
                return bytes.error();
            const std::string_view key{reinterpret_cast<char const*>(bytes->data()), bytes->size()};
            auto object = stack[used - 1].value->as_object();
            if (!object)
                return reader.failure(document_error(object.error()));
            auto inserted = object->insert(key, nullptr);
            if (!inserted)
                return reader.failure(document_error(inserted.error()));
            if (!inserted->second)
                return reader.failure(errc::duplicate_key);
            // Store the inserted node handle, never a handle borrowing the scratch key.
            stack[used - 1].target.emplace(inserted->first->second);
            stack[used - 1].key = false;
            continue;
        }
        std::optional<handle> target(std::in_place, made->root());
        if (used != 0) {
            auto& parent = stack[used - 1];
            if (parent.map) {
                target.emplace(*parent.target);
                parent.key = true;
                ++parent.index;
            } else {
                auto appended = parent.value->push(nullptr);
                if (!appended)
                    return reader.failure(document_error(appended.error()));
                target.emplace((*parent.value)[parent.index++]);
            }
        } else if (root_complete)
            return reader.failure(errc::trailing_data);
        doc::result<void> assigned;
        switch (type) {
            case event_kind::begin_array: assigned = target->set(doc::array{}); break;
            case event_kind::begin_map: assigned = target->set(doc::object{}); break;
            case event_kind::null: assigned = target->set(nullptr); break;
            case event_kind::boolean: assigned = target->set(*event->as_bool()); break;
            case event_kind::begin_text:
            case event_kind::begin_bytes: {
                auto bytes = document_blob(reader, type, context.string_workspace);
                if (!bytes)
                    return bytes.error();
                if (type == event_kind::begin_text)
                    assigned = target->set(std::string_view(
                        reinterpret_cast<char const*>(bytes->data()), bytes->size()));
                else
                    assigned = target->set(std::as_bytes(*bytes));
                break;
            }
            case event_kind::unsigned_integer:
            case event_kind::negative_integer:
            case event_kind::floating_point: {
                auto number =
                    read_document_number<typename DocumentTraits::number>(reader, *event, context);
                if (!number)
                    return number.error();
                assigned = target->set(*number);
                break;
            }
            case event_kind::tag: {
                const auto tag = *event->as_uint64();
                if (tag <= 1) {
                    auto date = read_document_date(reader, tag, context);
                    if (!date)
                        return date.error();
                    assigned = target->set(*date);
                } else if (tag == 2 || tag == 3 || tag == 4) {
                    auto number = read_document_number<typename DocumentTraits::number>(
                        reader, *event, context);
                    if (!number)
                        return number.error();
                    assigned = target->set(*number);
                } else
                    return reader.failure(errc::unsupported_representation);
                break;
            }
            default: return reader.failure(errc::unsupported_representation);
        }
        if (!assigned)
            return reader.failure(document_error(assigned.error()));
        if (type == event_kind::begin_array || type == event_kind::begin_map) {
            if (used == stack.size())
                return reader.failure(errc::depth_limit, error_stage::resource);
            auto& next = stack[used++];
            next.value.emplace(*target);
            next.index = 0;
            next.map = type == event_kind::begin_map;
            next.key = true;
            next.target.reset();
        } else if (used == 0)
            root_complete = true;
    }
}

/** Reads one Unicode scalar from UTF-16, rejecting unpaired surrogates. */
inline std::optional<std::uint32_t> document_codepoint(std::u16string_view value, std::size_t& at) {
    const auto first = static_cast<std::uint32_t>(value[at++]);
    if (first < 0xd800 || first > 0xdfff)
        return first;
    if (first > 0xdbff || at == value.size())
        return {};
    const auto second = static_cast<std::uint32_t>(value[at++]);
    if (second < 0xdc00 || second > 0xdfff)
        return {};
    return 0x10000U + ((first - 0xd800U) << 10U) + (second - 0xdc00U);
}

/** Computes the exact UTF-8 byte length before a definite string header is emitted. */
template <class String>
std::optional<std::size_t> document_text_size(String value) {
    if constexpr (std::same_as<String, std::string_view>)
        return value.size();
    else {
        std::size_t length = 0, at = 0;
        while (at < value.size()) {
            auto cp = document_codepoint(value, at);
            if (!cp)
                return {};
            const unsigned count = *cp < 0x80 ? 1 : *cp < 0x800 ? 2 : *cp < 0x10000 ? 3 : 4;
            if (length > (std::numeric_limits<std::size_t>::max)() - count)
                return {};
            length += count;
        }
        return length;
    }
}

/** Compares Unicode scalar sequences in their UTF-8 lexicographic order. */
template <class String>
bool document_text_less(String a, String b) {
    if constexpr (std::same_as<String, std::string_view>)
        return a < b;
    else {
        std::size_t left = 0, right = 0;
        while (left < a.size() && right < b.size()) {
            const auto ac = *document_codepoint(a, left), bc = *document_codepoint(b, right);
            if (ac != bc)
                return ac < bc;
        }
        return left == a.size() && right != b.size();
    }
}

/** Streams UTF-16 as UTF-8 without constructing an intermediate string. */
template <class Encoder, class String>
basic_result<void, typename Encoder::traits_type> write_document_text(Encoder& encoder,
                                                                      String value) {
    if constexpr (std::same_as<String, std::string_view>)
        return encoder.text(value);
    else {
        auto length = document_text_size(value);
        if (!length)
            return failure<typename Encoder::traits_type>(errc::invalid_utf8,
                                                          error_stage::conversion);
        auto result = encoder.begin_text(*length);
        if (!result)
            return result.error();
        std::size_t at = 0;
        while (at < value.size()) {
            const auto cp = *document_codepoint(value, at);
            std::array<char, 4> output{};
            std::size_t count = 0;
            if (cp < 0x80)
                output[count++] = static_cast<char>(cp);
            else {
                const unsigned width = cp < 0x800 ? 2 : cp < 0x10000 ? 3 : 4;
                output[count++] = static_cast<char>((width == 2   ? 0xc0U
                                                     : width == 3 ? 0xe0U
                                                                  : 0xf0U) |
                                                    (cp >> (6U * (width - 1))));
                for (unsigned part = width - 1; part != 0; --part)
                    output[count++] =
                        static_cast<char>(0x80U | ((cp >> (6U * (part - 1))) & 0x3fU));
            }
            result = encoder.text_part(std::string_view(output.data(), count));
            if (!result)
                return result.error();
        }
        return encoder.end_text();
    }
}

/** Encodes a readable handle with fixed frames and caller-owned deterministic ordering records. */
template <class DocumentTraits, class Storage, class Encoder, class Context>
basic_result<void, typename Encoder::traits_type> write_document(
    Encoder& encoder, webcpp::document::basic_const_value<DocumentTraits, Storage> current,
    Context const& supplied) {
    namespace doc = webcpp::document;
    using traits = typename Encoder::traits_type;
    using handle = doc::basic_const_value<DocumentTraits, Storage>;
    using text_view = std::conditional_t<std::same_as<typename DocumentTraits::string, doc::utf16>,
                                         std::u16string_view, std::string_view>;
    using entry_iterator = decltype(current.entries().begin());
    using value_iterator = decltype(current.begin());

    struct frame {
        handle value{};
        entry_iterator entry{};
        value_iterator element{};
        std::size_t index{}, count{}, order_begin{};
        bool map{}, sorted{};
    };

    std::array<frame, traits::max_depth> stack{};
    std::size_t used = 0, order_used = 0;
    const auto context = document_settings<DocumentTraits, Storage>(supplied);
    const bool deterministic = encoder.profile() != encoding_profile::general;
    const auto failed = [&](errc code, bool key = false) {
        auto diagnostic = failure<traits>(code, error_stage::conversion);
        for (std::size_t i = 0; i < used; ++i)
            diagnostic.append(
                {stack[i].map ? (key && i + 1 == used ? path_kind::map_key : path_kind::map_value)
                              : path_kind::array_element,
                 stack[i].index});
        return diagnostic;
    };
    const auto child = [&](frame const& parent) {
        return parent.sorted ? context.map_order[parent.order_begin + parent.index] : *parent.entry;
    };
    for (;;) {
        basic_result<void, traits> result;
        switch (current.kind()) {
            case doc::kind::null: result = encoder.null(); break;
            case doc::kind::boolean: {
                auto value = current.template get<bool>();
                if (!value)
                    return failed(document_error(value.error()));
                result = encoder.boolean(*value);
                break;
            }
            case doc::kind::number: {
                if (context.numbers == adapters::document_number_mapping::prefer_integer) {
                    auto value = current.template get<std::int64_t>();
                    if (value) {
                        result = write_document_integer(encoder, *value);
                        break;
                    }
                    auto unsigned_value = current.template get<std::uint64_t>();
                    if (unsigned_value) {
                        result = encoder.unsigned_integer(*unsigned_value);
                        break;
                    }
                }
                using number = typename DocumentTraits::number;
                auto value = current.template get<number>();
                if (!value)
                    return failed(document_error(value.error()));
                if constexpr (std::same_as<number, double>)
                    result = encoder.floating_point(
                        {float_width::binary64, std::bit_cast<std::uint64_t>(*value)});
                else {
                    using codec = doc::number_codec<number>;
                    if (!codec::finite(*value))
                        return failed(errc::number_out_of_range);
                    result = write_document_decimal(
                        encoder, codec::digits(*value),
                        context.numbers == adapters::document_number_mapping::prefer_integer);
                }
                break;
            }
            case doc::kind::string: {
                auto value = current.template get<text_view>();
                if (!value)
                    return failed(document_error(value.error()));
                if (!document_text_size(*value))
                    return failed(errc::invalid_utf8);
                result = write_document_text(encoder, *value);
                break;
            }
            case doc::kind::bytes: {
                auto value = current.template get<std::span<const std::byte>>();
                if (!value)
                    return failed(document_error(value.error()));
                result = encoder.bytes(
                    {reinterpret_cast<std::uint8_t const*>(value->data()), value->size()});
                break;
            }
            case doc::kind::date: {
                auto value = current.template get<doc::date_ms>();
                if (!value)
                    return failed(document_error(value.error()));
                const auto milliseconds = value->time_since_epoch().count();
                if (context.dates == adapters::date_mapping::disabled)
                    return failed(errc::unsupported_representation);
                if (context.dates == adapters::date_mapping::utc_rfc3339) {
                    const auto text = document_date_text(milliseconds);
                    if (!text)
                        return failed(errc::number_out_of_range);
                    result = encoder.tag(0);
                    if (!result)
                        return result.error();
                    result = encoder.text(std::string_view(text->data(), text->size()));
                } else {
                    result = encoder.tag(1);
                    if (!result)
                        return result.error();
                    if (milliseconds % 1000 == 0)
                        result = write_document_integer(encoder, milliseconds / 1000);
                    else {
                        const auto bits = document_epoch_bits(milliseconds);
                        if (!bits)
                            return failed(errc::number_out_of_range);
                        result = encoder.floating_point(*bits);
                    }
                }
                break;
            }
            case doc::kind::array:
            case doc::kind::object: {
                const bool map = current.kind() == doc::kind::object;
                const auto count = current.size();
                result = map ? encoder.begin_map(count) : encoder.begin_array(count);
                if (!result)
                    return result.error();
                if (count == 0) {
                    result = map ? encoder.end_map() : encoder.end_array();
                    break;
                }
                if (used == stack.size())
                    return failed(errc::depth_limit);
                if (count > (std::numeric_limits<std::size_t>::max)())
                    return failed(errc::size_limit);
                frame next{current,
                           current.entries().begin(),
                           current.begin(),
                           0,
                           static_cast<std::size_t>(count),
                           order_used,
                           map,
                           map && deterministic};
                if (next.sorted) {
                    if (count > context.map_order.size() - order_used)
                        return failed(errc::workspace_too_small);
                    auto scratch = context.map_order.subspan(order_used, next.count);
                    std::size_t i = 0;
                    for (auto entry : current.entries()) {
                        if (!document_text_size(entry.first))
                            return failed(errc::invalid_utf8, true);
                        scratch[i++] = entry;
                    }
                    std::sort(scratch.begin(), scratch.end(), [](auto const& a, auto const& b) {
                        const auto left = *document_text_size(a.first),
                                   right = *document_text_size(b.first);
                        return left != right ? left < right : document_text_less(a.first, b.first);
                    });
                    order_used += next.count;
                }
                stack[used++] = next;
                if (map) {
                    auto entry = child(stack[used - 1]);
                    if (!document_text_size(entry.first))
                        return failed(errc::invalid_utf8, true);
                    result = write_document_text(encoder, entry.first);
                    if (!result)
                        return result.error();
                    current = entry.second;
                } else
                    current = *stack[used - 1].element;
                continue;
            }
            default: return failed(errc::unsupported_representation);
        }
        if (!result)
            return result.error();
        for (;;) {
            if (used == 0)
                return {};
            auto& parent = stack[used - 1];
            if (++parent.index < parent.count) {
                if (parent.map) {
                    if (!parent.sorted)
                        ++parent.entry;
                    const auto entry = child(parent);
                    if (!document_text_size(entry.first))
                        return failed(errc::invalid_utf8, true);
                    result = write_document_text(encoder, entry.first);
                    if (!result)
                        return result.error();
                    current = entry.second;
                } else {
                    ++parent.element;
                    current = *parent.element;
                }
                break;
            }
            result = parent.map ? encoder.end_map() : encoder.end_array();
            if (!result)
                return result.error();
            if (parent.sorted)
                order_used = parent.order_begin;
            --used;
        }
    }
}
}  // namespace webcpp::cbor::detail

namespace webcpp::cbor {
/** Direct mapping of an owned or externally backed document.
 @tparam DocumentTraits Document representation policy.
 @tparam Storage Document image ownership policy.
*/
template <class DocumentTraits, class Storage>
struct value_traits<webcpp::document::basic_document<DocumentTraits, Storage>> {
    /** Writes the immutable root directly.
     @tparam Encoder Bounded event encoder.
     @tparam Context Mapping and workspace settings.
     @param encoder Output event writer.
     @param value Source document, unchanged throughout sizing and writing.
     @param context Explicit mapping policy and scratch.
     @return Success or a native conversion/encoding diagnostic.
    */
    template <class Encoder, class Context>
    static basic_result<void, typename Encoder::traits_type> write(
        Encoder& encoder, webcpp::document::basic_document<DocumentTraits, Storage> const& value,
        Context const& context)
        requires(std::same_as<Context, empty_context> ||
                 std::same_as<Context, adapters::document_context<DocumentTraits, Storage>>)
    {
        return detail::write_document(encoder, value.root(), context);
    }

    /** Builds a complete document with exact configured representations.
     @tparam Reader Complete input's pull event reader.
     @tparam Context Matching construction and mapping settings.
     @param reader Source event stream.
     @param context Owned capacity or external image and scratch.
     @return A complete document or a native diagnostic; external failures publish no document.
    */
    template <class Reader, class Context>
    static basic_result<webcpp::document::basic_document<DocumentTraits, Storage>,
                        typename Reader::traits_type>
    read(Reader& reader, Context const& context)
        requires(std::same_as<Context, adapters::document_context<DocumentTraits, Storage>> ||
                 (std::same_as<Context, empty_context> &&
                  std::same_as<Storage, webcpp::document::owned>))
    {
        return detail::read_document<DocumentTraits, Storage>(reader, context);
    }
};

/** Encoding-only adaptation of an immutable readable document handle.
 @tparam DocumentTraits Document representation policy.
 @tparam Storage Document image ownership policy.
*/
template <class DocumentTraits, class Storage>
struct value_traits<webcpp::document::basic_const_value<DocumentTraits, Storage>> {
    /** Writes the borrowed subtree without cloning it.
     @tparam Encoder Bounded event encoder.
     @tparam Context Mapping and workspace settings.
     @param encoder Output event writer.
     @param value Readable source handle.
     @param context Explicit mapping policy and scratch.
     @return Success or a native diagnostic.
    */
    template <class Encoder, class Context>
    static basic_result<void, typename Encoder::traits_type> write(
        Encoder& encoder, webcpp::document::basic_const_value<DocumentTraits, Storage> value,
        Context const& context)
        requires(std::same_as<Context, empty_context> ||
                 std::same_as<Context, adapters::document_context<DocumentTraits, Storage>>)
    {
        return detail::write_document(encoder, value, context);
    }
};

/** Encoding-only adaptation of a mutable handle through its read-only public base.
 @tparam DocumentTraits Document representation policy.
 @tparam Storage Document image ownership policy.
*/
template <class DocumentTraits, class Storage>
struct value_traits<webcpp::document::basic_value<DocumentTraits, Storage>>
    : value_traits<webcpp::document::basic_const_value<DocumentTraits, Storage>> {};
}  // namespace webcpp::cbor
#endif  // WEBCPP_CBOR_ADAPTERS_DOCUMENT_HPP
