// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_CBOR_ADAPTERS_BOOST_JSON_HPP
#define WEBCPP_CBOR_ADAPTERS_BOOST_JSON_HPP
#include <webcpp/cbor/config.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <boost/json.hpp>
#include <optional>
#include <webcpp/cbor/adapters/context.hpp>
#include <webcpp/cbor/codecs.hpp>

namespace webcpp::cbor::adapters {
/** Explicit Boost.JSON DOM storage and deterministic map-order scratch.
 @note Storage must outlive decoded values unless storage_ptr shares ownership.
 The order span must accommodate the sum of entry counts of simultaneously open maps.
*/
struct boost_json_context {
    /** Selected DOM memory resource; default construction selects Boost.JSON's default resource. */
    boost::json::storage_ptr storage{};
    /** Exclusive caller-owned indices for deterministic map sorting, never allocated implicitly. */
    std::span<std::size_t> map_order{};
};
}  // namespace webcpp::cbor::adapters

namespace webcpp::cbor::detail {
/** Selects explicit JSON storage when the context provides it. */
template <class Context>
boost::json::storage_ptr json_storage(Context const& context) {
    if constexpr (requires {
                      { context.storage } -> std::convertible_to<boost::json::storage_ptr>;
                  })
        return context.storage;
    else
        return {};
}

/** Selects explicit sorting indices when the context provides them. */
template <class Context>
std::span<std::size_t> json_order(Context const& context) {
    if constexpr (requires {
                      { context.map_order } -> std::convertible_to<std::span<std::size_t>>;
                  })
        return context.map_order;
    else
        return {};
}

/** Borrows a JSON value or an object/array root without constructing an intermediate DOM. */
struct json_reference {
    /** Only one pointer is active; child values always use value. */
    boost::json::value const* value{};
    boost::json::object const* object{};
    boost::json::array const* array{};
    /** Constructs an empty descriptor for fixed frame storage. */
    json_reference() = default;

    /** Borrows a general JSON value. */
    explicit json_reference(boost::json::value const& v) : value(&v) {}

    /** Borrows an object root without copying its entries. */
    explicit json_reference(boost::json::object const& v) : object(&v) {}

    /** Borrows an array root without copying its elements. */
    explicit json_reference(boost::json::array const& v) : array(&v) {}

    /** Returns the active borrowed kind. */
    boost::json::kind type() const noexcept {
        return value    ? value->kind()
               : object ? boost::json::kind::object
                        : boost::json::kind::array;
    }

    /** Returns the active object at a checked object position. */
    boost::json::object const& as_object() const { return object ? *object : value->as_object(); }

    /** Returns the active array at a checked array position. */
    boost::json::array const& as_array() const { return array ? *array : value->as_array(); }
};

/** Writes a JSON tree using fixed frames and explicit simultaneous map-order workspace. */
template <class Encoder, class Context>
basic_result<void, typename Encoder::traits_type> write_json(Encoder& encoder,
                                                             json_reference current,
                                                             Context const& context) {
    using traits = typename Encoder::traits_type;

    struct frame {
        json_reference value{};
        std::size_t index{}, order_begin{}, count{};
        bool sorted{};
    };

    std::array<frame, traits::max_depth> stack{};
    std::size_t used = 0, order_used = 0;
    const auto order = json_order(context);
    const bool deterministic = encoder.profile() != encoding_profile::general;
    const auto failure_at = [&](errc code) {
        auto error = failure<traits>(code, error_stage::resource);
        for (std::size_t i = 0; i < used; ++i)
            error.append({stack[i].value.type() == boost::json::kind::array
                              ? path_kind::array_element
                              : path_kind::map_value,
                          stack[i].index});
        return error;
    };
    const auto member = [&](frame const& parent) -> boost::json::key_value_pair const& {
        const auto index = parent.sorted ? order[parent.order_begin + parent.index] : parent.index;
        return parent.value.as_object().begin()[index];
    };
    for (;;) {
        basic_result<void, traits> result;
        switch (current.type()) {
            case boost::json::kind::null: result = encoder.null(); break;
            case boost::json::kind::bool_:
                result = encoder.boolean(current.value->as_bool());
                break;
            case boost::json::kind::int64: {
                const auto value = current.value->as_int64();
                result = value < 0
                             ? encoder.negative_integer(static_cast<std::uint64_t>(-(value + 1)))
                             : encoder.unsigned_integer(static_cast<std::uint64_t>(value));
                break;
            }
            case boost::json::kind::uint64:
                result = encoder.unsigned_integer(current.value->as_uint64());
                break;
            case boost::json::kind::double_:
                result = encoder.floating_point(
                    {float_width::binary64,
                     std::bit_cast<std::uint64_t>(current.value->as_double())});
                break;
            case boost::json::kind::string: {
                auto const& string = current.value->as_string();
                result = encoder.text(std::string_view(string.data(), string.size()));
                break;
            }
            case boost::json::kind::array:
            case boost::json::kind::object: {
                const bool object = current.type() == boost::json::kind::object;
                const auto count = object ? current.as_object().size() : current.as_array().size();
                result = object ? encoder.begin_map(count) : encoder.begin_array(count);
                if (!result)
                    return result.error();
                if (count == 0) {
                    result = object ? encoder.end_map() : encoder.end_array();
                    break;
                }
                if (used == stack.size())
                    return failure_at(errc::depth_limit);
                frame next{current, 0, order_used, count, object && deterministic};
                if (next.sorted) {
                    if (count > order.size() - order_used)
                        return failure_at(errc::workspace_too_small);
                    for (std::size_t i = 0; i < count; ++i)
                        order[order_used + i] = i;
                    auto indices = order.subspan(order_used, count);
                    auto const& map = current.as_object();
                    // For preferred text-key headers, both RFC profiles order by byte length then
                    // bytes.
                    std::sort(indices.begin(), indices.end(), [&](std::size_t a, std::size_t b) {
                        const auto left = map.begin()[a].key(), right = map.begin()[b].key();
                        if (left.size() != right.size())
                            return left.size() < right.size();
                        return left < right;
                    });
                    order_used += count;
                }
                stack[used++] = next;
                if (object) {
                    auto const& pair = member(stack[used - 1]);
                    const auto key = pair.key();
                    result = encoder.text(std::string_view(key.data(), key.size()));
                    if (!result)
                        return result.error();
                    current = json_reference(pair.value());
                } else
                    current = json_reference(current.as_array()[0]);
                continue;
            }
        }
        if (!result)
            return result.error();
        for (;;) {
            if (used == 0)
                return {};
            auto& parent = stack[used - 1];
            if (++parent.index < parent.count) {
                if (parent.value.type() == boost::json::kind::object) {
                    auto const& pair = member(parent);
                    const auto key = pair.key();
                    result = encoder.text(std::string_view(key.data(), key.size()));
                    if (!result)
                        return result.error();
                    current = json_reference(pair.value());
                } else
                    current = json_reference(parent.value.as_array()[parent.index]);
                break;
            }
            result = parent.value.type() == boost::json::kind::object ? encoder.end_map()
                                                                      : encoder.end_array();
            if (!result)
                return result.error();
            if (parent.sorted)
                order_used = parent.order_begin;
            --used;
        }
    }
}

/** Materializes pull events directly into Boost.JSON using the selected resource for every node. */
template <class Reader, class Context>
basic_result<boost::json::value, typename Reader::traits_type> read_json(
    Reader& reader, Context const& context, std::optional<event_kind> requested = {}) {
    using traits = typename Reader::traits_type;
    namespace json = boost::json;

    struct frame {
        std::optional<json::value> container;
        std::optional<json::string> key;
    };

    const auto storage = json_storage(context);
    std::array<frame, traits::max_depth> stack{};
    std::size_t used = 0;
    std::optional<json::value> root;
    std::optional<json::string> text;
    bool started = false;
    const auto wants_key = [&] {
        return used != 0 && stack[used - 1].container->is_object() && !stack[used - 1].key;
    };
    const auto attach = [&](json::value value) -> basic_result<void, traits> {
        if (used == 0) {
            if (root)
                return reader.failure(errc::invalid_state);
            root.emplace(std::move(value));
        } else {
            auto& parent = stack[used - 1];
            if (parent.container->is_array())
                parent.container->as_array().push_back(std::move(value));
            else {
                if (!parent.key)
                    return reader.failure(errc::unsupported_representation);
                auto const key = json::string_view(parent.key->data(), parent.key->size());
                const auto inserted = parent.container->as_object().emplace(key, std::move(value));
                if (!inserted.second)
                    return reader.failure(errc::duplicate_key);
                parent.key.reset();
            }
        }
        return {};
    };
    for (;;) {
        const auto next = reader.next();
        if (!next)
            return next.error();
        if (!*next)
            return reader.failure(errc::unexpected_eof);
        auto const& event = **next;
        const auto kind = event.type();
        if (kind == event_kind::document_begin)
            continue;
        if (kind == event_kind::document_end) {
            if (!root || used != 0 || text)
                return reader.failure(errc::invalid_state);
            return std::move(*root);
        }
        if (kind == event_kind::tag || kind == event_kind::begin_bytes ||
            kind == event_kind::undefined || kind == event_kind::simple)
            return reader.failure(errc::unsupported_representation);
        if (!started) {
            if (requested && kind != *requested)
                return reader.failure(errc::type_mismatch);
            started = true;
        }
        const bool starting =
            kind == event_kind::begin_array || kind == event_kind::begin_map ||
            kind == event_kind::begin_text || kind == event_kind::unsigned_integer ||
            kind == event_kind::negative_integer || kind == event_kind::floating_point ||
            kind == event_kind::boolean || kind == event_kind::null;
        if (starting && wants_key() && kind != event_kind::begin_text)
            return reader.failure(errc::unsupported_representation);
        basic_result<void, traits> result;
        switch (kind) {
            case event_kind::begin_array:
            case event_kind::begin_map:
                if (used == stack.size())
                    return reader.failure(errc::depth_limit, error_stage::resource);
                stack[used].key.reset();
                if (kind == event_kind::begin_array)
                    stack[used].container.emplace(json::array(storage));
                else
                    stack[used].container.emplace(json::object(storage));
                ++used;
                break;
            case event_kind::end_array:
            case event_kind::end_map: {
                if (used == 0)
                    return reader.failure(errc::invalid_state);
                auto& parent = stack[--used];
                json::value value = std::move(*parent.container);
                parent.container.reset();
                parent.key.reset();
                result = attach(std::move(value));
                break;
            }
            case event_kind::begin_text: text.emplace(storage); break;
            case event_kind::text_part: {
                const auto part = event.as_text_part();
                if (!part)
                    return part.error();
                text->append(boost::json::string_view(part->data(), part->size()));
                break;
            }
            case event_kind::end_text:
                if (wants_key()) {
                    auto& parent = stack[used - 1];
                    const auto key = json::string_view(text->data(), text->size());
                    if (parent.container->as_object().contains(key))
                        return reader.failure(errc::duplicate_key);
                    parent.key.emplace(std::move(*text));
                } else
                    result = attach(json::value(std::move(*text)));
                text.reset();
                break;
            case event_kind::unsigned_integer: {
                const auto number = event.as_uint64();
                if (!number)
                    return number.error();
                result = attach(json::value(*number, storage));
                break;
            }
            case event_kind::negative_integer: {
                const auto number = event.as_uint64();
                if (!number)
                    return number.error();
                if (*number >
                    static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)()))
                    return reader.failure(errc::number_out_of_range);
                result = attach(json::value(-1 - static_cast<std::int64_t>(*number), storage));
                break;
            }
            case event_kind::floating_point: {
                const auto number = event.as_float_bits();
                if (!number)
                    return number.error();
                result = attach(json::value(as_double(*number), storage));
                break;
            }
            case event_kind::boolean: {
                const auto value = event.as_bool();
                if (!value)
                    return value.error();
                result = attach(json::value(*value, storage));
                break;
            }
            case event_kind::null: result = attach(json::value(nullptr, storage)); break;
            case event_kind::begin_text_chunk:
            case event_kind::end_text_chunk: break;
            default: return reader.failure(errc::unsupported_representation);
        }
        if (!result)
            return result.error();
    }
}
}  // namespace webcpp::cbor::detail

namespace webcpp::cbor {
/** Strict direct CBOR adaptation for a general Boost.JSON value. */
template <>
struct value_traits<boost::json::value> {
    /** Writes one JSON tree directly, using explicit map-order scratch in deterministic mode.
     @tparam Encoder The concrete bounded CBOR encoder.
     @tparam Context The explicit DOM/scratch context.
     @param encoder The output event writer.
     @param value The immutable JSON value.
     @param context Optional Boost.JSON storage/sort context.
     @return Success or a native mapping/output diagnostic.
    */
    template <class Encoder, class Context>
    static basic_result<void, typename Encoder::traits_type> write(Encoder& encoder,
                                                                   boost::json::value const& value,
                                                                   Context const& context) {
        return detail::write_json(encoder, detail::json_reference(value), context);
    }

    /** Reads one complete representable JSON value from pull events.
     @tparam Reader The concrete pull-event reader.
     @tparam Context The explicit JSON storage context.
     @param reader Complete-input event source.
     @param context The selected DOM memory resource.
     @return A complete value or a strict mapping diagnostic; allocator exceptions propagate.
    */
    template <class Reader, class Context>
    static basic_result<boost::json::value, typename Reader::traits_type> read(
        Reader& reader, Context const& context) {
        return detail::read_json(reader, context);
    }
};

/** Strict CBOR map adaptation for an object requested without a temporary JSON value on encode. */
template <>
struct value_traits<boost::json::object> {
    /** Writes a borrowed object directly.
     @tparam Encoder The output event writer.
     @tparam Context The explicit DOM/scratch context.
     @param encoder Bounded CBOR encoder.
     @param value Immutable JSON object.
     @param context Optional deterministic-order scratch.
     @return Success or a native diagnostic.
    */
    template <class Encoder, class Context>
    static basic_result<void, typename Encoder::traits_type> write(Encoder& encoder,
                                                                   boost::json::object const& value,
                                                                   Context const& context) {
        return detail::write_json(encoder, detail::json_reference(value), context);
    }

    /** Requires a representable map at the root.
     @tparam Reader The pull-event source.
     @tparam Context The explicit JSON storage context.
     @param reader Complete CBOR input.
     @param context Selected DOM memory resource.
     @return A complete object or root/mapping diagnostic.
    */
    template <class Reader, class Context>
    static basic_result<boost::json::object, typename Reader::traits_type> read(
        Reader& reader, Context const& context) {
        auto value = detail::read_json(reader, context, event_kind::begin_map);
        if (!value)
            return value.error();
        return std::move(value->as_object());
    }
};

/** Strict CBOR array adaptation for an array requested without a temporary JSON value on encode. */
template <>
struct value_traits<boost::json::array> {
    /** Writes a borrowed array directly.
     @tparam Encoder The output event writer.
     @tparam Context The explicit DOM/scratch context.
     @param encoder Bounded CBOR encoder.
     @param value Immutable JSON array.
     @param context Optional nested-map sorting scratch.
     @return Success or a native diagnostic.
    */
    template <class Encoder, class Context>
    static basic_result<void, typename Encoder::traits_type> write(Encoder& encoder,
                                                                   boost::json::array const& value,
                                                                   Context const& context) {
        return detail::write_json(encoder, detail::json_reference(value), context);
    }

    /** Requires a representable array at the root.
     @tparam Reader The pull-event source.
     @tparam Context The explicit JSON storage context.
     @param reader Complete CBOR input.
     @param context Selected DOM memory resource.
     @return A complete array or root/mapping diagnostic.
    */
    template <class Reader, class Context>
    static basic_result<boost::json::array, typename Reader::traits_type> read(
        Reader& reader, Context const& context) {
        auto value = detail::read_json(reader, context, event_kind::begin_array);
        if (!value)
            return value.error();
        return std::move(value->as_array());
    }
};
}  // namespace webcpp::cbor
#endif  // WEBCPP_CBOR_ADAPTERS_BOOST_JSON_HPP
