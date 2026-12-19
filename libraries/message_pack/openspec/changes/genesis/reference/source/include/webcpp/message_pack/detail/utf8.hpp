// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_MESSAGE_PACK_DETAIL_UTF8_HPP
#define WEBCPP_MESSAGE_PACK_DETAIL_UTF8_HPP

#include <webcpp/message_pack/config.hpp>

#include <webcpp/message_pack/types.hpp>

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace webcpp::message_pack::detail {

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
        std::size_t length = 0;
        std::uint8_t low = 0x80;
        std::uint8_t high = 0xbf;
        if (c >= 0xc2 && c <= 0xdf) {
            length = 2;
        } else if (c >= 0xe0 && c <= 0xef) {
            length = 3;
            if (c == 0xe0)
                low = 0xa0;
            else if (c == 0xed)
                high = 0x9f;
        } else if (c >= 0xf0 && c <= 0xf4) {
            length = 4;
            if (c == 0xf0)
                low = 0x90;
            else if (c == 0xf4)
                high = 0x8f;
        } else {
            return false;
        }
        if (n - i < length)
            return false;
        auto const second = at(i + 1);
        if (second < low || second > high)
            return false;
        for (std::size_t k = 2; k < length; ++k) {
            if ((at(i + k) & 0xc0) != 0x80)
                return false;
        }
        i += length;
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

public:
    /** Check the next fragment.
        @param part Bytes that follow the previous fragment.
        @return False at the first ill-formed byte.
    */
    constexpr bool feed(byte_view part) noexcept {
        for (auto b : part) {
            auto const c = std::to_integer<std::uint8_t>(b);
            if (need_) {
                if (c < low_ || c > high_)
                    return false;
                low_ = 0x80;
                high_ = 0xbf;
                --need_;
                continue;
            }
            if (c < 0x80)
                continue;
            if (c >= 0xc2 && c <= 0xdf) {
                need_ = 1;
            } else if (c >= 0xe0 && c <= 0xef) {
                need_ = 2;
                if (c == 0xe0)
                    low_ = 0xa0;
                else if (c == 0xed)
                    high_ = 0x9f;
            } else if (c >= 0xf0 && c <= 0xf4) {
                need_ = 3;
                if (c == 0xf0)
                    low_ = 0x90;
                else if (c == 0xf4)
                    high_ = 0x8f;
            } else {
                return false;
            }
        }
        return true;
    }

    /** Whether the text ended on a sequence boundary.
        @return True when no sequence is open.
    */
    [[nodiscard]] constexpr bool finish() const noexcept { return need_ == 0; }
};

}  // namespace webcpp::message_pack::detail

#endif  // WEBCPP_MESSAGE_PACK_DETAIL_UTF8_HPP
