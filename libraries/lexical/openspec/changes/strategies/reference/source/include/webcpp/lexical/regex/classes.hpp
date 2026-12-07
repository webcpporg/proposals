// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 ECMA-262's character classes over lexical's Unicode tables, for a regex engine's traits or
 emitter: `\\d`, `\\w`, `\\s` and every property `\\p{...}` names, their members and ranges, and u
 mode's case folding. Nothing reads a locale, and nothing is allocated.

 @see "Regular expressions for engines", in the guide.
*/
#ifndef WEBCPP_LEXICAL_REGEX_CLASSES_HPP
#define WEBCPP_LEXICAL_REGEX_CLASSES_HPP

#include <webcpp/lexical/config.hpp>

#include <webcpp/lexical/detail/regex_class_tables.hpp>
#include <webcpp/lexical/detail/regex_tables.hpp>
#include <webcpp/lexical/regex/property.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <span>
#include <string_view>

namespace webcpp::lexical::ecma262 {

/** The version of Unicode the classes and the names were generated from. */
inline constexpr std::string_view unicode_version = lexical::detail::regex_tables::unicode_version;

/** The code points from `first` to `last`, both included. */
struct code_point_range {
    /** The first. */
    char32_t first = 0;
    /** The last. */
    char32_t last = 0;

    /** Whether two ranges are one. */
    friend constexpr bool operator==(code_point_range, code_point_range) noexcept = default;
};

/**
 A class of code points: `\\d`, `\\w`, `\\s`, or a property; always the positive set, a negation
 being its user's. A surrogate or a value above U+10FFFF is in no class.
*/
class char_class {
public:
    /** What the class is. */
    enum class kind : std::uint8_t {
        /** `\\d`: 0 to 9. */
        digit,
        /** `\\w`: ASCII letters, digits and `_`. */
        word,
        /** `\\w` under u and i: with U+017F and U+212A, which fold into it. */
        word_unicode_ignore_case,
        /** `\\s`: WhiteSpace and LineTerminator. */
        space,
        /** A property. */
        property,
    };

    /** `\\d`. */
    [[nodiscard]] static constexpr char_class digit() noexcept { return char_class(kind::digit); }

    /**
     `\\w`; under u and i, with U+017F and U+212A, whose foldings are `s` and `k`.

     @param unicode_ignore_case Whether the pattern is in u mode under i.
    */
    [[nodiscard]] static constexpr char_class word(bool unicode_ignore_case = false) noexcept {
        return char_class(unicode_ignore_case ? kind::word_unicode_ignore_case : kind::word);
    }

    /** `\\s`: ECMA-262's WhiteSpace and LineTerminator. */
    [[nodiscard]] static constexpr char_class space() noexcept { return char_class(kind::space); }

    /** The code points of `p`. */
    [[nodiscard]] static constexpr char_class of(property p) noexcept { return char_class(p); }

    /** What the class is. */
    [[nodiscard]] constexpr kind which() const noexcept { return kind_; }

    /** The property, for a class of `kind::property`. */
    [[nodiscard]] constexpr property value() const noexcept { return property_; }

    /** Whether two classes are one. */
    friend constexpr bool operator==(char_class, char_class) noexcept = default;

private:
    constexpr explicit char_class(kind k) noexcept : kind_(k) {}

    constexpr explicit char_class(property p) noexcept : kind_(kind::property), property_(p) {}

    kind kind_;
    property property_{property::kind::binary, 0};
};

namespace detail {

namespace tables = lexical::detail::regex_class_tables;

/** The code points no class holds: the surrogates, and past U+10FFFF. */
constexpr bool outside_every_class(char32_t cp) noexcept {
    return cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF);
}

/** The value of the run that holds `cp`, runs packed with `bits` bits of value. */
template <std::size_t N>
constexpr std::uint32_t run_value(const std::array<std::uint32_t, N>& runs, unsigned bits,
                                  char32_t cp) noexcept {
    const std::uint32_t mask = (std::uint32_t{1} << bits) - 1;
    const std::uint32_t key = (static_cast<std::uint32_t>(cp) << bits) | mask;
    // The first run that starts after cp; the one before it holds cp.
    const auto after = std::ranges::upper_bound(runs, key);
    return *std::prev(after) & mask;
}

/** The bits of the packing of each kind of runs, as the generator writes them. */
inline constexpr unsigned category_bits = 6;
inline constexpr unsigned script_bits = 9;
inline constexpr unsigned extension_bits = 11;
inline constexpr unsigned code_point_bits = 21;
inline constexpr std::uint64_t code_point_mask = (std::uint64_t{1} << code_point_bits) - 1;

/** The ranges of the binary property of index `b`. */
constexpr std::span<const std::uint64_t> binary_ranges(std::size_t b) noexcept {
    return std::span<const std::uint64_t>(tables::binary_ranges)
        .subspan(tables::binary_offsets[b],
                 tables::binary_offsets[b + 1] - tables::binary_offsets[b]);
}

/** Whether `cp` is in one of the packed `ranges`. */
constexpr bool in_packed(std::span<const std::uint64_t> ranges, char32_t cp) noexcept {
    const std::uint64_t key = (static_cast<std::uint64_t>(cp) << code_point_bits) | code_point_mask;
    const auto after =
        static_cast<std::size_t>(std::ranges::upper_bound(ranges, key) - ranges.begin());
    return after != 0 && cp <= (ranges[after - 1] & code_point_mask);
}

/** Whether the set of Script_Extensions `set` holds the script `script`. */
constexpr bool set_holds(std::uint32_t set, std::uint16_t script) noexcept {
    for (std::size_t i = tables::extension_offsets[set]; i < tables::extension_offsets[set + 1];
         ++i) {
        if (tables::extension_scripts[i] == script) {
            return true;
        }
    }
    return false;
}

/** Whether the property `p` holds the ASCII code point `cp`: one lookup in the ASCII tables. */
constexpr bool ascii_holds(property p, char32_t cp) noexcept {
    switch (p.which()) {
        case property::kind::general_category:
            return ((tables::category_members[p.index()] >> tables::ascii_categories[cp]) & 1U) !=
                   0;
        case property::kind::script: return tables::ascii_scripts[cp] == p.index();
        case property::kind::script_extensions:
            return set_holds(tables::ascii_extensions[cp], p.index());
        case property::kind::binary:
            return ((tables::ascii_binary[(2 * p.index()) + (cp / 64)] >> (cp % 64)) & 1U) != 0;
    }
    return false;
}

/** `\\s`, as sorted ranges: WhiteSpace (with every Zs) and LineTerminator. */
inline constexpr std::array<code_point_range, 10> space_ranges{
    code_point_range{.first = 0x09, .last = 0x0D},
    code_point_range{.first = 0x20, .last = 0x20},
    code_point_range{.first = 0xA0, .last = 0xA0},
    code_point_range{.first = 0x1680, .last = 0x1680},
    code_point_range{.first = 0x2000, .last = 0x200A},
    code_point_range{.first = 0x2028, .last = 0x2029},
    code_point_range{.first = 0x202F, .last = 0x202F},
    code_point_range{.first = 0x205F, .last = 0x205F},
    code_point_range{.first = 0x3000, .last = 0x3000},
    code_point_range{.first = 0xFEFF, .last = 0xFEFF},
};

/** `\\d`, its one range. */
inline constexpr code_point_range digit_range{.first = '0', .last = '9'};

/** `\\w`, as sorted ranges. */
inline constexpr std::array<code_point_range, 4> word_ranges{
    code_point_range{.first = '0', .last = '9'},
    code_point_range{.first = 'A', .last = 'Z'},
    code_point_range{.first = '_', .last = '_'},
    code_point_range{.first = 'a', .last = 'z'},
};

/** `\\w` under u and i, as sorted ranges. */
inline constexpr std::array<code_point_range, 6> word_ignore_case_ranges{
    code_point_range{.first = '0', .last = '9'},
    code_point_range{.first = 'A', .last = 'Z'},
    code_point_range{.first = '_', .last = '_'},
    code_point_range{.first = 'a', .last = 'z'},
    code_point_range{.first = 0x17F, .last = 0x17F},
    code_point_range{.first = 0x212A, .last = 0x212A},
};

/** Whether one of the sorted `ranges` holds `cp`. */
constexpr bool in_list(std::span<const code_point_range> ranges, char32_t cp) noexcept {
    return std::ranges::any_of(ranges,
                               [cp](code_point_range r) { return r.first <= cp && cp <= r.last; });
}

}  // namespace detail

/**
 Whether `c` holds `cp`.

 @param c The class.
 @param cp Any value: a surrogate or a value above U+10FFFF is in no class.
*/
[[nodiscard]] constexpr bool contains(char_class c, char32_t cp) noexcept {
    using kind = char_class::kind;
    if (detail::outside_every_class(cp)) {
        return false;
    }
    switch (c.which()) {
        case kind::digit: return cp >= '0' && cp <= '9';
        case kind::word: return detail::in_list(detail::word_ranges, cp);
        case kind::word_unicode_ignore_case:
            return detail::in_list(detail::word_ignore_case_ranges, cp);
        case kind::space: return detail::in_list(detail::space_ranges, cp);
        case kind::property: break;
    }
    const property p = c.value();
    if (cp < 0x80) {
        return detail::ascii_holds(p, cp);
    }
    switch (p.which()) {
        case property::kind::general_category: {
            const std::uint32_t leaf =
                detail::run_value(detail::tables::category_runs, detail::category_bits, cp);
            return ((detail::tables::category_members[p.index()] >> leaf) & 1U) != 0;
        }
        case property::kind::script:
            return detail::run_value(detail::tables::script_runs, detail::script_bits, cp) ==
                   p.index();
        case property::kind::script_extensions:
            return detail::set_holds(
                detail::run_value(detail::tables::extension_runs, detail::extension_bits, cp),
                p.index());
        case property::kind::binary: return detail::in_packed(detail::binary_ranges(p.index()), cp);
    }
    return false;
}

/**
 The code point u mode's Canonicalize gives `cp`: its simple case folding (statuses C and S of
 CaseFolding.txt), or `cp` itself; a surrogate or a value above U+10FFFF folds to itself.
*/
[[nodiscard]] constexpr char32_t canonicalize(char32_t cp) noexcept {
    if (detail::outside_every_class(cp)) {
        return cp;
    }
    const std::uint64_t key = static_cast<std::uint64_t>(cp) << detail::code_point_bits;
    const auto& folding = detail::tables::folding;
    const auto at =
        static_cast<std::size_t>(std::ranges::lower_bound(folding, key) - folding.begin());
    if (at == folding.size() || (folding[at] >> detail::code_point_bits) != cp) {
        return cp;
    }
    return static_cast<char32_t>(folding[at] & detail::code_point_mask);
}

/** The code points one simple case folding gathers: at most four in Unicode 17. */
class fold_orbit {
public:
    /** The most an orbit holds. */
    static constexpr std::size_t capacity = 4;

    /** The code points, the folding first, then those that fold to it, ascending. */
    [[nodiscard]] constexpr const char32_t* begin() const noexcept { return items_.data(); }

    /** Past the last. */
    [[nodiscard]] constexpr const char32_t* end() const noexcept { return items_.data() + size_; }

    /** How many. */
    [[nodiscard]] constexpr std::size_t size() const noexcept { return size_; }

    /** Whether the orbit holds `cp`. */
    [[nodiscard]] constexpr bool has(char32_t cp) const noexcept {
        return std::ranges::find(begin(), end(), cp) != end();
    }

private:
    friend constexpr fold_orbit case_orbit(char32_t cp) noexcept;

    constexpr void add(char32_t cp) noexcept {
        if (size_ < capacity && !has(cp)) {
            items_[size_++] = cp;
        }
    }

    std::array<char32_t, capacity> items_{};
    std::size_t size_ = 0;
};

/**
 Every code point whose u-mode Canonicalize is `cp`'s, `cp` among them: what matches `cp` under
 u and i.
*/
[[nodiscard]] constexpr fold_orbit case_orbit(char32_t cp) noexcept {
    fold_orbit orbit;
    const char32_t folded = canonicalize(cp);
    orbit.add(folded);
    if (!detail::outside_every_class(folded)) {
        const std::uint64_t key = static_cast<std::uint64_t>(folded) << detail::code_point_bits;
        const auto& sources = detail::tables::folding_sources;
        for (auto at =
                 static_cast<std::size_t>(std::ranges::lower_bound(sources, key) - sources.begin());
             at < sources.size() && (sources[at] >> detail::code_point_bits) == folded; ++at) {
            orbit.add(static_cast<char32_t>(sources[at] & detail::code_point_mask));
        }
    }
    orbit.add(cp);
    return orbit;
}

/**
 Whether `cp` matches `c` under u and i, as ECMA-262 matches a class escape: some code point of
 its case orbit is in `c`, or, for a negated escape (`\\W`, `\\D`, `\\S`, `\\P{...}`), outside
 it: the complement is taken first, then matched ignoring case.

 @param c The class.
 @param complement Whether the escape is negated.
 @param cp The code point.
*/
[[nodiscard]] constexpr bool contains_ignoring_case(char_class c, bool complement,
                                                    char32_t cp) noexcept {
    return std::ranges::any_of(case_orbit(cp),
                               [&](char32_t x) { return contains(c, x) != complement; });
}

/**
 The ranges of a class, sorted and merged, read as they are iterated: nothing is allocated. A
 range never holds a surrogate.
*/
class range_view {
public:
    /** Reads one range per step. */
    class iterator {
    public:
        using value_type = code_point_range;
        using difference_type = std::ptrdiff_t;

        constexpr iterator() noexcept = default;

        [[nodiscard]] constexpr code_point_range operator*() const noexcept { return current_; }

        constexpr iterator& operator++() noexcept {
            next();
            return *this;
        }

        constexpr iterator operator++(int) noexcept {
            iterator before = *this;
            next();
            return before;
        }

        [[nodiscard]] friend constexpr bool operator==(const iterator& i,
                                                       std::default_sentinel_t /*end*/) noexcept {
            return i.done_;
        }

    private:
        friend class range_view;

        constexpr explicit iterator(char_class c) noexcept : class_(c), done_(false) { next(); }

        /** The next range of the class before the surrogates are taken out. */
        constexpr bool raw(code_point_range& out) noexcept {
            using kind = char_class::kind;
            switch (class_.which()) {
                case kind::digit: return from_list(std::span(&detail::digit_range, 1), out);
                case kind::word: return from_list(detail::word_ranges, out);
                case kind::word_unicode_ignore_case:
                    return from_list(detail::word_ignore_case_ranges, out);
                case kind::space: return from_list(detail::space_ranges, out);
                case kind::property: break;
            }
            const property p = class_.value();
            switch (p.which()) {
                case property::kind::binary: {
                    const std::span<const std::uint64_t> ranges = detail::binary_ranges(p.index());
                    if (index_ >= ranges.size()) {
                        return false;
                    }
                    const std::uint64_t packed = ranges[index_++];
                    out = {
                        .first = static_cast<char32_t>(packed >> detail::code_point_bits),
                        .last = static_cast<char32_t>(packed & detail::code_point_mask),
                    };
                    return true;
                }
                case property::kind::general_category:
                    return from_runs(detail::tables::category_runs, detail::category_bits, out);
                case property::kind::script:
                    return from_runs(detail::tables::script_runs, detail::script_bits, out);
                case property::kind::script_extensions:
                    return from_runs(detail::tables::extension_runs, detail::extension_bits, out);
            }
            return false;
        }

        constexpr bool from_list(std::span<const code_point_range> list,
                                 code_point_range& out) noexcept {
            if (index_ >= list.size()) {
                return false;
            }
            out = list[index_++];
            return true;
        }

        /** Whether the run's value puts its code points in the class. */
        [[nodiscard]] constexpr bool holds(std::uint32_t value) const noexcept {
            const property p = class_.value();
            switch (p.which()) {
                case property::kind::general_category:
                    return ((detail::tables::category_members[p.index()] >> value) & 1U) != 0;
                case property::kind::script: return value == p.index();
                case property::kind::script_extensions: return detail::set_holds(value, p.index());
                case property::kind::binary: break;
            }
            return false;
        }

        /** The next maximal range of consecutive runs the class holds. */
        template <std::size_t N>
        constexpr bool from_runs(const std::array<std::uint32_t, N>& runs, unsigned bits,
                                 code_point_range& out) noexcept {
            const std::uint32_t mask = (std::uint32_t{1} << bits) - 1;
            const auto start = [&](std::size_t i) noexcept -> char32_t {
                return i < runs.size() ? static_cast<char32_t>(runs[i] >> bits) : 0x110000;
            };
            while (index_ < runs.size() && !holds(runs[index_] & mask)) {
                ++index_;
            }
            if (index_ >= runs.size()) {
                return false;
            }
            out.first = start(index_);
            while (index_ < runs.size() && holds(runs[index_] & mask)) {
                ++index_;
            }
            out.last = start(index_) - 1;
            return true;
        }

        /** The next range, the surrogates taken out: a range across them is split in two. */
        constexpr void next() noexcept {
            if (pending_) {
                current_ = rest_;
                pending_ = false;
                return;
            }
            code_point_range r;
            while (raw(r)) {
                if (r.last < 0xD800 || r.first > 0xDFFF) {
                    current_ = r;
                    return;
                }
                const bool before = r.first < 0xD800;
                const bool after = r.last > 0xDFFF;
                if (before && after) {
                    current_ = {.first = r.first, .last = 0xD7FF};
                    rest_ = {.first = 0xE000, .last = r.last};
                    pending_ = true;
                    return;
                }
                if (before) {
                    current_ = {.first = r.first, .last = 0xD7FF};
                    return;
                }
                if (after) {
                    current_ = {.first = 0xE000, .last = r.last};
                    return;
                }
            }
            done_ = true;
        }

        char_class class_ = char_class::digit();
        std::size_t index_ = 0;
        code_point_range current_;
        code_point_range rest_;
        bool pending_ = false;
        bool done_ = true;
    };

    /** The ranges of `c`. */
    constexpr explicit range_view(char_class c) noexcept : class_(c) {}

    [[nodiscard]] constexpr iterator begin() const noexcept { return iterator(class_); }

    [[nodiscard]] static constexpr std::default_sentinel_t end() noexcept { return {}; }

private:
    char_class class_;
};

/** The ranges of `c`, sorted and merged, read as they are iterated. */
[[nodiscard]] constexpr range_view ranges(char_class c) noexcept {
    return range_view(c);
}

}  // namespace webcpp::lexical::ecma262

#endif  // WEBCPP_LEXICAL_REGEX_CLASSES_HPP
