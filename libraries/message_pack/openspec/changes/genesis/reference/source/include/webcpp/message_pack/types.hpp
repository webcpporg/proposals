// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_MESSAGE_PACK_TYPES_HPP
#define WEBCPP_MESSAGE_PACK_TYPES_HPP

#include <webcpp/message_pack/config.hpp>

#include <webcpp/wire/bytes.hpp>

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <span>
#include <string_view>
#include <type_traits>

namespace webcpp::message_pack {

/** Borrowed read-only octets, the same type as webcpp::wire::byte_view. */
using byte_view = wire::byte_view;

/** Writable caller storage. */
using buffer = std::span<std::byte>;

/** Borrow the characters of a string as octets without copying.
    @param text Characters kept alive by the caller, including embedded zeroes.
    @return The same storage as bytes.
*/
[[nodiscard]] inline byte_view as_bytes(std::string_view text) noexcept {
    return wire::as_bytes(text);
}

/** Borrow a character array as octets, excluding only a final terminator.
    @tparam N Array extent, including any terminator.
    @param text Characters whose embedded zeroes are kept.
    @return The same storage as bytes.
*/
template <std::size_t N>
[[nodiscard]] byte_view as_bytes(char const (&text)[N]) noexcept {
    return wire::as_bytes(std::string_view(text, N - (text[N - 1] == '\0' ? 1 : 0)));
}

/** Borrow octets as characters without decoding or validating them.
    @param bytes Octets kept alive by the caller.
    @return The same storage as characters.
*/
[[nodiscard]] inline std::string_view as_text(byte_view bytes) noexcept {
    return wire::as_text(bytes);
}

/** A contiguous, sized range of bytes that a view or cursor may borrow.

    Owning temporaries are rejected: the caller keeps the storage alive and
    unchanged for as long as any view, cursor or event refers to it.
    @tparam R Candidate range type.
*/
template <class R>
concept stable_byte_range =
    std::ranges::contiguous_range<R> && std::ranges::sized_range<R> &&
    std::ranges::borrowed_range<R> &&
    std::same_as<std::remove_cv_t<std::ranges::range_value_t<R>>, std::byte>;

/** The types of the MessagePack type system. */
enum class kind : std::uint8_t {
    /** Nil. */
    nil,
    /** True or false. */
    boolean,
    /** An integer from -(2^63) to 2^64-1. */
    integer,
    /** An IEEE 754 binary32 or binary64 value. */
    floating,
    /** A string of bytes meant as UTF-8 text. */
    str,
    /** A string of bytes. */
    bin,
    /** An extension: a signed 8-bit type and opaque bytes. */
    ext,
    /** A sequence of values. */
    array,
    /** A sequence of key and value pairs; keys are values of any kind. */
    map,
};

/** Every wire format of the specification, one per marker family member.

    The format names the exact encoding of a token, so a consumer can see a
    non-minimal width and an encoder can reproduce it.
*/
enum class format : std::uint8_t {
    /** 0x00 to 0x7f: an integer from 0 to 127 in the marker. */
    positive_fixint,
    /** 0xe0 to 0xff: an integer from -32 to -1 in the marker. */
    negative_fixint,
    /** 0xcc: an unsigned 8-bit integer. */
    uint8,
    /** 0xcd: an unsigned 16-bit integer. */
    uint16,
    /** 0xce: an unsigned 32-bit integer. */
    uint32,
    /** 0xcf: an unsigned 64-bit integer. */
    uint64,
    /** 0xd0: a signed 8-bit integer. */
    int8,
    /** 0xd1: a signed 16-bit integer. */
    int16,
    /** 0xd2: a signed 32-bit integer. */
    int32,
    /** 0xd3: a signed 64-bit integer. */
    int64,
    /** 0xc0: nil. */
    nil,
    /** 0xc2: false. */
    bool_false,
    /** 0xc3: true. */
    bool_true,
    /** 0xca: IEEE 754 binary32. */
    float32,
    /** 0xcb: IEEE 754 binary64. */
    float64,
    /** 0xa0 to 0xbf: up to 31 bytes of text, length in the marker. */
    fixstr,
    /** 0xd9: text with an 8-bit length. */
    str8,
    /** 0xda: text with a 16-bit length. */
    str16,
    /** 0xdb: text with a 32-bit length. */
    str32,
    /** 0xc4: bytes with an 8-bit length. */
    bin8,
    /** 0xc5: bytes with a 16-bit length. */
    bin16,
    /** 0xc6: bytes with a 32-bit length. */
    bin32,
    /** 0x90 to 0x9f: up to 15 elements, count in the marker. */
    fixarray,
    /** 0xdc: an array with a 16-bit count. */
    array16,
    /** 0xdd: an array with a 32-bit count. */
    array32,
    /** 0x80 to 0x8f: up to 15 pairs, count in the marker. */
    fixmap,
    /** 0xde: a map with a 16-bit pair count. */
    map16,
    /** 0xdf: a map with a 32-bit pair count. */
    map32,
    /** 0xd4: an extension with 1 byte of data. */
    fixext1,
    /** 0xd5: an extension with 2 bytes of data. */
    fixext2,
    /** 0xd6: an extension with 4 bytes of data. */
    fixext4,
    /** 0xd7: an extension with 8 bytes of data. */
    fixext8,
    /** 0xd8: an extension with 16 bytes of data. */
    fixext16,
    /** 0xc7: an extension with an 8-bit length. */
    ext8,
    /** 0xc8: an extension with a 16-bit length. */
    ext16,
    /** 0xc9: an extension with a 32-bit length. */
    ext32,
};

/** The marker that is never used by the specification. */
inline constexpr std::uint8_t reserved_marker = 0xc1;

/** The extension type of the predefined timestamp. */
inline constexpr std::int8_t timestamp_type = -1;

namespace detail {

/** Static facts about one wire format. */
struct format_traits {
    /** The type the format encodes. */
    message_pack::kind kind;
    /** Bytes before any payload or child, including the marker and fixed data. */
    std::uint8_t head;
    /** Width in bytes of an explicit length or count field, zero if none. */
    std::uint8_t length_bytes;
    /** The first marker of the format. */
    std::uint8_t marker;
    /** Largest length, count or fixed payload the format can declare. */
    std::uint32_t capacity;
};

// clang-format off
/** Facts indexed by format, in enumeration order. */
inline constexpr std::array<format_traits, 36> format_table{{
    {kind::integer, 1, 0, 0x00, 0},           // positive_fixint
    {kind::integer, 1, 0, 0xe0, 0},           // negative_fixint
    {kind::integer, 2, 0, 0xcc, 0},           // uint8
    {kind::integer, 3, 0, 0xcd, 0},           // uint16
    {kind::integer, 5, 0, 0xce, 0},           // uint32
    {kind::integer, 9, 0, 0xcf, 0},           // uint64
    {kind::integer, 2, 0, 0xd0, 0},           // int8
    {kind::integer, 3, 0, 0xd1, 0},           // int16
    {kind::integer, 5, 0, 0xd2, 0},           // int32
    {kind::integer, 9, 0, 0xd3, 0},           // int64
    {kind::nil, 1, 0, 0xc0, 0},               // nil
    {kind::boolean, 1, 0, 0xc2, 0},           // bool_false
    {kind::boolean, 1, 0, 0xc3, 0},           // bool_true
    {kind::floating, 5, 0, 0xca, 0},          // float32
    {kind::floating, 9, 0, 0xcb, 0},          // float64
    {kind::str, 1, 0, 0xa0, 31},              // fixstr
    {kind::str, 2, 1, 0xd9, 0xff},            // str8
    {kind::str, 3, 2, 0xda, 0xffff},          // str16
    {kind::str, 5, 4, 0xdb, 0xffffffff},      // str32
    {kind::bin, 2, 1, 0xc4, 0xff},            // bin8
    {kind::bin, 3, 2, 0xc5, 0xffff},          // bin16
    {kind::bin, 5, 4, 0xc6, 0xffffffff},      // bin32
    {kind::array, 1, 0, 0x90, 15},            // fixarray
    {kind::array, 3, 2, 0xdc, 0xffff},        // array16
    {kind::array, 5, 4, 0xdd, 0xffffffff},    // array32
    {kind::map, 1, 0, 0x80, 15},              // fixmap
    {kind::map, 3, 2, 0xde, 0xffff},          // map16
    {kind::map, 5, 4, 0xdf, 0xffffffff},      // map32
    {kind::ext, 2, 0, 0xd4, 1},               // fixext1
    {kind::ext, 2, 0, 0xd5, 2},               // fixext2
    {kind::ext, 2, 0, 0xd6, 4},               // fixext4
    {kind::ext, 2, 0, 0xd7, 8},               // fixext8
    {kind::ext, 2, 0, 0xd8, 16},              // fixext16
    {kind::ext, 3, 1, 0xc7, 0xff},            // ext8
    {kind::ext, 4, 2, 0xc8, 0xffff},          // ext16
    {kind::ext, 6, 4, 0xc9, 0xffffffff},      // ext32
}};
// clang-format on

/** Facts about a format.
    @param f Wire format.
    @return Its row of the table.
*/
[[nodiscard]] constexpr format_traits const& traits(format f) noexcept {
    return format_table[static_cast<std::size_t>(f)];
}

/** Marker to format, with 0xff for the never-used marker. */
inline constexpr std::array<std::uint8_t, 256> marker_table = [] {
    std::array<std::uint8_t, 256> t{};
    auto set = [&](unsigned first, unsigned last, format f) {
        for (unsigned m = first; m <= last; ++m)
            t[m] = static_cast<std::uint8_t>(f);
    };
    set(0x00, 0x7f, format::positive_fixint);
    set(0x80, 0x8f, format::fixmap);
    set(0x90, 0x9f, format::fixarray);
    set(0xa0, 0xbf, format::fixstr);
    set(0xe0, 0xff, format::negative_fixint);
    constexpr std::array<format, 31> named{
        format::nil,     format::fixstr,  format::bool_false, format::bool_true, format::bin8,
        format::bin16,   format::bin32,   format::ext8,       format::ext16,     format::ext32,
        format::float32, format::float64, format::uint8,      format::uint16,    format::uint32,
        format::uint64,  format::int8,    format::int16,      format::int32,     format::int64,
        format::fixext1, format::fixext2, format::fixext4,    format::fixext8,   format::fixext16,
        format::str8,    format::str16,   format::str32,      format::array16,   format::array32,
        format::map16};
    for (unsigned i = 0; i < named.size(); ++i)
        t[0xc0 + i] = static_cast<std::uint8_t>(named[i]);
    t[0xdf] = static_cast<std::uint8_t>(format::map32);
    t[reserved_marker] = 0xff;
    return t;
}();

/** Read an unsigned big-endian field.
    @param p First byte.
    @param n Width in bytes, at most 8.
    @return The value.
*/
[[nodiscard]] constexpr std::uint64_t load_be(std::byte const* p, std::size_t n) noexcept {
    std::uint64_t v = 0;
    for (std::size_t i = 0; i < n; ++i)
        v = (v << 8) | std::to_integer<std::uint64_t>(p[i]);
    return v;
}

/** Write an unsigned big-endian field.
    @param p First byte of the destination.
    @param v Value.
    @param n Width in bytes, at most 8.
*/
constexpr void store_be(std::byte* p, std::uint64_t v, std::size_t n) noexcept {
    for (std::size_t i = 0; i < n; ++i)
        p[i] = static_cast<std::byte>(v >> (8 * (n - 1 - i)));
}

/** An integer as sign and 64 bits. */
struct integer_parts {
    /** The value is negative and bits hold its two's complement. */
    bool negative{};
    /** Unsigned value, or two's complement when negative. */
    std::uint64_t bits{};
};

/** Decode the complete head of an integer token.
    @param f An integer format.
    @param head Marker and fixed data, exactly head_size(f) bytes.
    @return Sign and bits.
*/
[[nodiscard]] constexpr integer_parts decode_integer(format f, byte_view head) noexcept {
    auto const marker = std::to_integer<std::uint8_t>(head[0]);
    switch (f) {
        case format::positive_fixint: return {false, marker};
        case format::negative_fixint:
            return {true, static_cast<std::uint64_t>(
                              static_cast<std::int64_t>(static_cast<std::int8_t>(marker)))};
        case format::uint8:
        case format::uint16:
        case format::uint32:
        case format::uint64: return {false, load_be(head.data() + 1, head.size() - 1)};
        default: break;
    }
    // int8 to int64: sign-extend the field to 64 bits.
    auto const width = 8 * (head.size() - 1);
    auto const raw = load_be(head.data() + 1, head.size() - 1);
    auto const value = static_cast<std::int64_t>(raw << (64 - width)) >> (64 - width);
    return {value < 0, static_cast<std::uint64_t>(value)};
}

}  // namespace detail

/** An extension value: a signed type and opaque data. */
struct extension {
    /** Type from -128 to 127; negative types are reserved by the specification. */
    std::int8_t type{};
    /** Data bytes, borrowed. */
    byte_view data{};
};

/** The raw bits of an IEEE value and their width. */
struct float_bits {
    /** 32 for binary32, 64 for binary64. */
    std::uint8_t width{};
    /** The bit pattern in the low `width` bits. */
    std::uint64_t bits{};
};

/** The wire format a marker byte announces.
    @param marker First byte of a token.
    @return The format, or nullopt for the never-used marker 0xc1.
*/
[[nodiscard]] constexpr std::optional<format> format_of(std::uint8_t marker) noexcept {
    auto const f = detail::marker_table[marker];
    if (f == 0xff)
        return std::nullopt;
    return static_cast<format>(f);
}

/** The type a wire format encodes.
    @param f Wire format.
    @return Its kind.
*/
[[nodiscard]] constexpr kind kind_of(format f) noexcept {
    return detail::traits(f).kind;
}

/** Bytes before the payload or the first child, including the marker.

    For integers, floats, nil and booleans this is the whole token. For an
    extension it includes the type byte.
    @param f Wire format.
    @return The head size in bytes.
*/
[[nodiscard]] constexpr std::size_t head_size(format f) noexcept {
    return detail::traits(f).head;
}

}  // namespace webcpp::message_pack

#endif  // WEBCPP_MESSAGE_PACK_TYPES_HPP
