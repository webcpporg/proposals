// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_MESSAGE_PACK_DETAIL_UTF8_HPP
#define WEBCPP_MESSAGE_PACK_DETAIL_UTF8_HPP

#include <webcpp/message_pack/config.hpp>

#include <webcpp/message_pack/types.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace webcpp::message_pack::detail {

/** What the lead byte of a multi-byte sequence says of it. */
struct utf8_lead {
    /** Bytes in the sequence; zero when the byte starts none. */
    std::uint8_t length{};
    /** Least second byte. */
    std::uint8_t low = 0x80;
    /** Greatest second byte. */
    std::uint8_t high = 0xbf;
};

/** Classify the lead byte of a multi-byte sequence.

    The range of the second byte excludes overlong forms (after E0 and F0),
    surrogates (after ED) and code points above U+10FFFF (after F4).
    @param c A byte from 0x80 up.
    @return The sequence it starts, of length zero for a byte that starts none.
*/
[[nodiscard]] constexpr utf8_lead lead_of(std::uint8_t c) noexcept {
    if (c >= 0xc2 && c <= 0xdf) {
        return {.length = 2};
    }
    if (c == 0xe0) {
        return {.length = 3, .low = 0xa0};
    }
    if (c == 0xed) {
        return {.length = 3, .high = 0x9f};
    }
    if (c >= 0xe1 && c <= 0xef) {
        return {.length = 3};
    }
    if (c == 0xf0) {
        return {.length = 4, .low = 0x90};
    }
    if (c == 0xf4) {
        return {.length = 4, .high = 0x8f};
    }
    if (c >= 0xf1 && c <= 0xf3) {
        return {.length = 4};
    }
    return {};
}

/** Check well-formed UTF-8 in code units of one byte each.

    Overlong forms, surrogates (U+D800 to U+DFFF), code points above
    U+10FFFF, stray continuation bytes and truncated sequences are rejected.
    Embedded zeroes are valid.
    @tparam Unit std::byte or char.
    @param text First code unit.
    @param n Number of code units.
    @return True when every sequence is well formed.
*/
template <class Unit>
[[nodiscard]] constexpr bool valid_utf8_units(Unit const* text, std::size_t n) noexcept {
    auto const at = [text](std::size_t i) { return static_cast<std::uint8_t>(text[i]); };
    std::size_t i = 0;
    while (i < n) {
        auto const c = at(i);
        if (c < 0x80) {
            ++i;
            continue;
        }
        auto const lead = lead_of(c);
        if (lead.length == 0 || n - i < lead.length) {
            return false;
        }
        auto const second = at(i + 1);
        if (second < lead.low || second > lead.high) {
            return false;
        }
        for (std::size_t k = 2; k < lead.length; ++k) {
            if ((at(i + k) & 0xc0u) != 0x80) {
                return false;
            }
        }
        i += lead.length;
    }
    return true;
}

/** Check well-formed UTF-8 as RFC 3629 and Unicode 15 define it.
    @param text Bytes to check.
    @return True when every sequence is well formed.
*/
[[nodiscard]] constexpr bool valid_utf8(byte_view text) noexcept {
    return valid_utf8_units(text.data(), text.size());
}

/** Check characters as valid_utf8 checks bytes; usable in constant expressions.
    @param text Characters to check.
    @return True when every sequence is well formed.
*/
[[nodiscard]] constexpr bool valid_utf8_text(std::string_view text) noexcept {
    return valid_utf8_units(text.data(), text.size());
}

/** An incremental UTF-8 checker for text that arrives in fragments.

    It accepts exactly the sequences valid_utf8 accepts, whatever the split
    points; finish() rejects a sequence cut at the end.
*/
class utf8_stream {
    std::uint8_t need_{};
    std::uint8_t low_ = 0x80;
    std::uint8_t high_ = 0xbf;

    // Check one byte against the sequence open before it.
    constexpr bool accept(std::uint8_t c) noexcept {
        if (need_ != 0u) {
            if (c < low_ || c > high_) {
                return false;
            }
            low_ = 0x80;
            high_ = 0xbf;
            --need_;
            return true;
        }
        if (c < 0x80) {
            return true;
        }
        auto const lead = lead_of(c);
        if (lead.length == 0) {
            return false;
        }
        need_ = static_cast<std::uint8_t>(lead.length - 1);
        low_ = lead.low;
        high_ = lead.high;
        return true;
    }

public:
    /** Check the next fragment.
        @param part Bytes that follow the previous fragment.
        @return False at the first ill-formed byte.
    */
    constexpr bool feed(byte_view part) noexcept {
        return std::ranges::all_of(
            part, [this](std::byte b) { return accept(std::to_integer<std::uint8_t>(b)); });
    }

    /** Whether the text ended on a sequence boundary.
        @return True when no sequence is open.
    */
    [[nodiscard]] constexpr bool finish() const noexcept { return need_ == 0; }
};

}  // namespace webcpp::message_pack::detail

#endif  // WEBCPP_MESSAGE_PACK_DETAIL_UTF8_HPP
