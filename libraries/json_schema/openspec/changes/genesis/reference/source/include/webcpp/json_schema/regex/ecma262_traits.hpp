// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 Boost.Regex's traits class over code points with ECMA-262's classes and case folding, built on
 lexical's class queries: it reads no locale, and `imbue` and `getloc` do nothing.

 Included by `regex/boost_regex.hpp` alone.

 @see "Regular expressions", in the guide.
*/
#ifndef WEBCPP_JSON_SCHEMA_REGEX_ECMA262_TRAITS_HPP
#define WEBCPP_JSON_SCHEMA_REGEX_ECMA262_TRAITS_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/lexical/regex/classes.hpp>
#include <webcpp/lexical/regex/property.hpp>

#include <boost/regex.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace webcpp::json_schema {

namespace detail::regex {

/**
 The bits of the classes the emitter names, `[:#<bit>:]`: \\w, \\s, \\d, the three classes Boost
 asks for by name, any code point, then each kind of property at an offset of its own, with room
 for the values a later Unicode adds.
*/
struct class_bits {
    /** ECMA-262's word characters, `\\w`. */
    static constexpr unsigned word = 0;
    /** ECMA-262's white space and line terminators, `\\s`. */
    static constexpr unsigned space = 1;
    /** ASCII digits, `\\d`. */
    static constexpr unsigned digit = 2;
    /** Lowercase letters, which Boost asks for by name. */
    static constexpr unsigned lower = 3;
    /** Uppercase letters, which Boost asks for by name. */
    static constexpr unsigned upper = 4;
    /** Letters, which Boost asks for by name. */
    static constexpr unsigned alpha = 5;
    /** Every code point. */
    static constexpr unsigned any = 6;
    /** The first general category's bit, in lexical's order. */
    static constexpr unsigned general_category = 7;
    /** The first binary property's bit. */
    static constexpr unsigned binary = general_category + 48;
    /** The first script's bit. */
    static constexpr unsigned script = binary + 64;
    /** The first script's bit of `Script_Extensions`. */
    static constexpr unsigned script_extensions = script + 256;
    /** Past the last class bit; the closure flags follow. */
    static constexpr unsigned end = script_extensions + 256;
    /** Under i: some code point of the case orbit is in the class. */
    static constexpr unsigned closure_any = 637;
    /** Under i: some code point of the case orbit is outside it (`\\P{...}`). */
    static constexpr unsigned closure_not_all = 638;
    /** Under i: no code point of the case orbit is in it (`\\W`, `\\D`, `\\S`). */
    static constexpr unsigned closure_none = 639;

    /** The bit of a property. */
    static constexpr unsigned of(lexical::ecma262::property p) noexcept {
        using kind = lexical::ecma262::property::kind;
        switch (p.which()) {
            case kind::general_category: return general_category + p.index();
            case kind::binary: return binary + p.index();
            case kind::script: return script + p.index();
            case kind::script_extensions: return script_extensions + p.index();
        }
        return any;
    }
};

static_assert(class_bits::end <= class_bits::closure_any, "the classes' bits meet the flags");

/** A set of class bits: Boost ORs the classes of a set into one, and asks whether a code point is
    in any of them. */
class class_mask {
public:
    /** The empty mask. */
    constexpr class_mask() noexcept = default;

    /** Boost writes `m = 0` and compares a mask with 0. */
    // NOLINTNEXTLINE(google-explicit-constructor,hicpp-explicit-conversions,misc-explicit-constructor)
    constexpr class_mask(int /*zero*/) noexcept {}

    /** The mask of one bit. */
    [[nodiscard]] static constexpr class_mask bit(unsigned b) noexcept {
        class_mask m;
        m.words_[b / 64] = std::uint64_t{1} << (b % 64);
        return m;
    }

    /** Whether bit `b` is set. */
    [[nodiscard]] constexpr bool has(unsigned b) const noexcept {
        return ((words_[b / 64] >> (b % 64)) & 1U) != 0;
    }

    /** Adds the bits of `other`. */
    // lint-std: std::bitset::operator|=
    constexpr class_mask& operator|=(const class_mask& other) noexcept {
        for (std::size_t i = 0; i < words_.size(); ++i) {
            words_[i] |= other.words_[i];
        }
        return *this;
    }

    /** Keeps the bits `other` has too. */
    // lint-std: std::bitset::operator&=
    constexpr class_mask& operator&=(const class_mask& other) noexcept {
        for (std::size_t i = 0; i < words_.size(); ++i) {
            words_[i] &= other.words_[i];
        }
        return *this;
    }

    /** The bits of either. */
    [[nodiscard]] friend constexpr class_mask operator|(class_mask a,
                                                        const class_mask& b) noexcept {
        return a |= b;
    }

    /** The bits of both. */
    [[nodiscard]] friend constexpr class_mask operator&(class_mask a,
                                                        const class_mask& b) noexcept {
        return a &= b;
    }

    /** Whether two masks have the same bits. */
    [[nodiscard]] friend constexpr bool operator==(const class_mask&,
                                                   const class_mask&) noexcept = default;

    /** Calls `f` with each bit of a class set, the flags left out. */
    template <class F>
    [[nodiscard]] constexpr bool any_class(F f) const noexcept {
        for (std::size_t w = 0; w < words_.size(); ++w) {
            std::uint64_t bits = words_[w];
            if (w == words_.size() - 1) {
                bits &= ~(std::uint64_t{7} << (class_bits::closure_any % 64));
            }
            for (; bits != 0; bits &= bits - 1) {
                if (f(static_cast<unsigned>((w * 64) +
                                            static_cast<std::size_t>(std::countr_zero(bits))))) {
                    return true;
                }
            }
        }
        return false;
    }

private:
    std::array<std::uint64_t, 10> words_{};
};

/** The class of a binary property, by its name, resolved once, at compile time. */
consteval lexical::ecma262::char_class binary_class(std::string_view name) {
    const auto p = lexical::ecma262::lookup_property(name);
    // Evaluated at compile time: an unknown name does not compile.
    // NOLINTNEXTLINE(bugprone-unchecked-optional-access)
    return lexical::ecma262::char_class::of(p.value());
}

/** lexical's class of a bit, if the bit names a class. */
constexpr std::optional<lexical::ecma262::char_class> class_of_bit(unsigned b) noexcept {
    using lexical::ecma262::char_class;
    using lexical::ecma262::property;
    using kind = property::kind;
    switch (b) {
        case class_bits::word: return char_class::word();
        case class_bits::space: return char_class::space();
        case class_bits::digit: return char_class::digit();
        case class_bits::lower: return binary_class("Lowercase");
        case class_bits::upper: return binary_class("Uppercase");
        case class_bits::alpha: return binary_class("Alphabetic");
        case class_bits::any: return binary_class("Any");
        default: break;
    }
    const auto from_property = [](kind which, unsigned index) -> std::optional<char_class> {
        if (const auto p = property::from_index(which, index)) {
            return char_class::of(*p);
        }
        return std::nullopt;
    };
    if (b < class_bits::binary) {
        return from_property(kind::general_category, b - class_bits::general_category);
    }
    if (b < class_bits::script) {
        return from_property(kind::binary, b - class_bits::binary);
    }
    if (b < class_bits::script_extensions) {
        return from_property(kind::script, b - class_bits::script);
    }
    return from_property(kind::script_extensions, b - class_bits::script_extensions);
}

/** Whether `cp` is in one of the classes of `m`, case aside. */
constexpr bool in_any_class(char32_t cp, const class_mask& m) noexcept {
    return m.any_class([cp](unsigned b) noexcept {
        const auto c = class_of_bit(b);
        return c && lexical::ecma262::contains(*c, cp);
    });
}

}  // namespace detail::regex

/**
 Boost.Regex's traits class over `char32_t` with ECMA-262's classes, as the emitter of the Boost
 backend names them, and u mode's case folding: lexical's class queries, no locale.

 @see "Regular expressions", in the guide.
*/
class ecma262_traits {
public:
    /** A code point. */
    using char_type = char32_t;
    /** A length, in code points. */
    using size_type = std::size_t;
    /** A string of code points. */
    using string_type = std::u32string;
    /** No locale: an int nobody reads. */
    using locale_type = int;
    /** A set of character classes. */
    using char_class_type = detail::regex::class_mask;

    /** Boost's extensions of the traits are this class's. */
    struct boost_extensions_tag {};

    /**
     The length of a string that a zero ends.

     @param p The string.
     @return Its code points, the zero aside.
    */
    static size_type length(const char_type* p) noexcept {
        return std::char_traits<char32_t>::length(p);
    }

    /**
     What a character means in a pattern: Boost's default for ASCII, itself for any other.

     @param c The character.
     @return Its meaning.
    */
    [[nodiscard]] static boost::regex_constants::syntax_type syntax_type(char_type c) {
        return c > 0 && c < 0x7F
                   ? boost::BOOST_REGEX_DETAIL_NS::get_default_syntax_type(static_cast<char>(c))
                   : boost::regex_constants::syntax_char;
    }

    /**
     What a character means after a backslash: Boost's default for ASCII, itself for any other.

     @param c The character.
     @return Its meaning.
    */
    [[nodiscard]] static boost::regex_constants::escape_syntax_type escape_syntax_type(
        char_type c) {
        return c > 0 && c < 0x7F ? boost::BOOST_REGEX_DETAIL_NS::get_default_escape_syntax_type(
                                       static_cast<char>(c))
                                 : boost::regex_constants::syntax_char;
    }

    /**
     The character a search with case compares: itself.

     @param c The character.
     @return `c`.
    */
    [[nodiscard]] static char_type translate(char_type c) noexcept { return c; }

    /**
     u mode's Canonicalize: simple case folding.

     @param c The character.
     @return What it folds to.
    */
    [[nodiscard]] static char_type translate_nocase(char_type c) noexcept {
        return lexical::ecma262::canonicalize(c);
    }

    /**
     The character a search compares, folded when the case is ignored.

     @param c The character.
     @param icase Whether the case is ignored.
     @return What `c` folds to under `icase`, else `c`.
    */
    [[nodiscard]] static char_type translate(char_type c, bool icase) noexcept {
        return icase ? translate_nocase(c) : c;
    }

    /**
     The lower case Boost asks for: u mode's Canonicalize.

     @param c The character.
     @return What it folds to.
    */
    [[nodiscard]] static char_type tolower(char_type c) noexcept {
        return lexical::ecma262::canonicalize(c);
    }

    /**
     The upper case Boost asks for: the character itself, unchanged.

     @param c The character.
     @return `c`.
    */
    [[nodiscard]] static char_type toupper(char_type c) noexcept { return c; }

    /**
     The sort key of a string: the string, since no locale orders it.

     @param p1 The first code point.
     @param p2 One past the last.
     @return The string.
    */
    [[nodiscard]] static string_type transform(const char_type* p1, const char_type* p2) {
        return {p1, p2};
    }

    /**
     The primary sort key of a string: the string, since no locale orders it.

     @param p1 The first code point.
     @param p2 One past the last.
     @return The string.
    */
    [[nodiscard]] static string_type transform_primary(const char_type* p1, const char_type* p2) {
        return {p1, p2};
    }

    /**
     The collating element a name gives: a single character names itself, and there is no other.

     @param p1 The first code point.
     @param p2 One past the last.
     @return The character, or an empty string for any other name.
    */
    [[nodiscard]] static string_type lookup_collatename(const char_type* p1, const char_type* p2) {
        return p2 - p1 == 1 ? string_type(p1, p2) : string_type();
    }

    /**
     The class a name gives: those Boost asks for itself (`w`, `s`, `d`, `lower`, `upper`,
     `alpha`), and `#<bit>`, optionally followed by a closure flag (`i`, `n`, `x`), the only form
     the emitter writes.

     @param p1 The first code point of the name.
     @param p2 One past its last.
     @return The class, or none for a name that gives none.
    */
    [[nodiscard]] static char_class_type lookup_classname(const char_type* p1,
                                                          const char_type* p2) {
        using bits = detail::regex::class_bits;
        std::u32string_view n(p1, static_cast<std::size_t>(p2 - p1));
        if (n == U"w") {
            return char_class_type::bit(bits::word);
        }
        if (n == U"s") {
            return char_class_type::bit(bits::space);
        }
        if (n == U"d") {
            return char_class_type::bit(bits::digit);
        }
        if (n == U"lower") {
            return char_class_type::bit(bits::lower);
        }
        if (n == U"upper") {
            return char_class_type::bit(bits::upper);
        }
        if (n == U"alpha") {
            return char_class_type::bit(bits::alpha);
        }
        if (n.size() < 2 || n[0] != '#') {
            return 0;
        }
        char_class_type flag;
        switch (n.back()) {
            case 'i': flag = char_class_type::bit(bits::closure_any); break;
            case 'n': flag = char_class_type::bit(bits::closure_not_all); break;
            case 'x': flag = char_class_type::bit(bits::closure_none); break;
            default: break;
        }
        if (flag != char_class_type()) {
            n.remove_suffix(1);
        }
        unsigned b = 0;
        for (const char32_t c : n.substr(1)) {
            if (c < '0' || c > '9') {
                return 0;
            }
            b = (b * 10) + (c - '0');
            if (b >= bits::end) {
                return 0;
            }
        }
        if (!detail::regex::class_of_bit(b)) {
            return 0;
        }
        return char_class_type::bit(b) | flag;
    }

    /**
     Whether `c` is in a class of `m`; under i, with a closure flag, whether some code point of
     its case orbit is in one (`i`), some is outside every one (`n`), or none is in any (`x`).

     @param c The character.
     @param m The classes, and the closure flag.
     @return Whether it is.
    */
    [[nodiscard]] static bool isctype(char_type c, const char_class_type& m) noexcept {
        using bits = detail::regex::class_bits;
        const bool any = m.has(bits::closure_any);
        const bool not_all = m.has(bits::closure_not_all);
        const bool none = m.has(bits::closure_none);
        if (!any && !not_all && !none) {
            return detail::regex::in_any_class(c, m);
        }
        const lexical::ecma262::fold_orbit orbit = lexical::ecma262::case_orbit(c);
        if (none) {
            return std::ranges::none_of(
                orbit, [&](char32_t x) { return detail::regex::in_any_class(x, m); });
        }
        return std::ranges::any_of(
            orbit, [&](char32_t x) { return detail::regex::in_any_class(x, m) == any; });
    }

    /**
     Reads a number from the front of a string.

     @param p1 The first code point; moved past the digits read.
     @param p2 One past the last.
     @param radix The base.
     @return The number, or a negative one when no digit was read or it overflows.
    */
    std::intmax_t toi(const char_type*& p1, const char_type* p2, int radix) const {
        return boost::BOOST_REGEX_DETAIL_NS::global_toi(p1, p2, radix, *this);
    }

    /**
     The value of a digit in a base.

     @param c The digit, of either case.
     @param radix The base.
     @return Its value, or -1 when it is no digit of the base.
    */
    [[nodiscard]] static int value(char_type c, int radix) noexcept {
        int v = -1;
        if (c >= '0' && c <= '9') {
            v = static_cast<int>(c - '0');
        } else if (c >= 'a' && c <= 'z') {
            v = static_cast<int>(c - 'a' + 10);
        } else if (c >= 'A' && c <= 'Z') {
            v = static_cast<int>(c - 'A' + 10);
        }
        return v < radix ? v : -1;
    }

    /**
     Nothing: the traits read no locale.

     @param l The locale, which changes nothing.
     @return `l`.
    */
    static locale_type imbue(locale_type l) noexcept { return l; }

    /**
     Nothing: the traits read no locale.

     @return 0.
    */
    [[nodiscard]] static locale_type getloc() noexcept { return 0; }

    /**
     Boost's default text of an error.

     @param n The error.
     @return Its text.
    */
    [[nodiscard]] static std::string error_string(boost::regex_constants::error_type n) {
        return boost::BOOST_REGEX_DETAIL_NS::get_default_error_string(n);
    }
};

}  // namespace webcpp::json_schema

#endif  // WEBCPP_JSON_SCHEMA_REGEX_ECMA262_TRAITS_HPP
