// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The properties `\\p{...}` names in an ECMA-262 pattern: a value of General_Category, a script as
 Script or as Script_Extensions, or one of the binary properties ECMA-262 lists, resolved once by
 name. The walk resolves every `\\p{...}` through `lookup_property`, so a pattern names a property
 exactly when this lookup finds it.

 @see "Regular expressions for engines", in the guide.
*/
#ifndef WEBCPP_LEXICAL_REGEX_PROPERTY_HPP
#define WEBCPP_LEXICAL_REGEX_PROPERTY_HPP

#include <webcpp/lexical/config.hpp>

#include <webcpp/lexical/detail/regex_unicode.hpp>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>

namespace webcpp::lexical::ecma262 {

/**
 A property `\\p{...}` names, resolved: its kind and the index of its value.

 Two spellings of one value (`\\p{Lu}` and `\\p{Uppercase_Letter}`, `\\p{sc=Grek}` and
 `\\p{Script=Greek}`) resolve to equal properties. A property is trivially copyable and compares by
 value.

 @see lookup_property
*/
class property {
public:
    /** What a property is a value of. */
    enum class kind : std::uint8_t {
        /** A value of General_Category: `\\p{Lu}`, `\\p{gc=L}`. */
        general_category,
        /** A script, as Script: `\\p{sc=Greek}`. */
        script,
        /** A script, as Script_Extensions: `\\p{scx=Greek}`. */
        script_extensions,
        /** A binary property ECMA-262 lists: `\\p{Alphabetic}`, `\\p{ASCII}`. */
        binary,
    };

    /**
     Restores a property from its kind and table index, as returned by `which()` and `index()`.
     Use indices from the same Unicode tables.

     @param which The kind of property.
     @param index An index in that kind's table.
     @return The property, or nothing when the kind or index is invalid.
    */
    [[nodiscard]] static constexpr std::optional<property> from_index(kind which,
                                                                      std::size_t index) noexcept;

    /** What the property is a value of. */
    [[nodiscard]] constexpr kind which() const noexcept { return kind_; }

    /** The index of its value in its kind's table, from 0. */
    [[nodiscard]] constexpr std::uint16_t index() const noexcept { return index_; }

    /** Its short name, as Unicode's alias files give it (`Nd`, `Grek`, `Alpha`): a name every
        engine that knows the property accepts. */
    [[nodiscard]] constexpr std::string_view short_name() const noexcept {
        return lexical::detail::regex_values(detail_kind())[index_].short_name;
    }

    /** Its long name (`Decimal_Number`, `Greek`, `Alphabetic`). */
    [[nodiscard]] constexpr std::string_view long_name() const noexcept {
        return lexical::detail::regex_values(detail_kind())[index_].long_name;
    }

    /** Whether two properties are one. */
    friend constexpr bool operator==(property, property) noexcept = default;

private:
    friend constexpr std::optional<property> lookup_property(std::string_view body) noexcept;
    friend constexpr std::optional<property> lookup_property(std::string_view name,
                                                             std::string_view value) noexcept;

    constexpr property(kind which, std::uint16_t index) noexcept : kind_(which), index_(index) {}

    /** Resolves a value in one property's alias table. */
    static constexpr std::optional<property> find_value(kind which,
                                                        std::string_view value) noexcept;

    [[nodiscard]] constexpr lexical::detail::regex_value_kind detail_kind() const noexcept {
        return static_cast<lexical::detail::regex_value_kind>(kind_);
    }

    kind kind_;
    std::uint16_t index_;
};

constexpr std::optional<property> property::from_index(kind which, std::size_t index) noexcept {
    const auto table =
        lexical::detail::regex_values(static_cast<lexical::detail::regex_value_kind>(which));
    if (index >= table.size() || index > std::numeric_limits<std::uint16_t>::max()) {
        return std::nullopt;
    }
    return property(which, static_cast<std::uint16_t>(index));
}

constexpr std::optional<property> property::find_value(kind which,
                                                       std::string_view value) noexcept {
    const auto table =
        lexical::detail::regex_names(static_cast<lexical::detail::regex_value_kind>(which));
    const std::size_t index = lexical::detail::value_index(table, value);
    if (index == std::string_view::npos) {
        return std::nullopt;
    }
    return property(which, static_cast<std::uint16_t>(index));
}

/**
 The property named by the two parts of `name=value` in an ECMA-262 property escape.
 The name and value use exact, case-sensitive aliases.

 @param name `General_Category` or `gc`, `Script` or `sc`, `Script_Extensions` or `scx`.
 @param value A value of the named property, such as `Nd` or `Greek`.
 @return The property, or nothing when the name or value is unknown.
*/
[[nodiscard]] constexpr std::optional<property> lookup_property(std::string_view name,
                                                                std::string_view value) noexcept {
    using kind = property::kind;
    if (name == "General_Category" || name == "gc") {
        return property::find_value(kind::general_category, value);
    }
    if (name == "Script" || name == "sc") {
        return property::find_value(kind::script, value);
    }
    if (name == "Script_Extensions" || name == "scx") {
        return property::find_value(kind::script_extensions, value);
    }
    return std::nullopt;
}

/**
 The property the body of `\\p{...}` names, or nothing: `Lu`, `Letter` or `Alphabetic` alone, or
 `name=value` with the name `General_Category` or `gc`, `Script` or `sc`, `Script_Extensions` or
 `scx`.

 The match is exact and case-sensitive, with the aliases ECMA-262's tables allow, as
 `new RegExp("\\p{" + body + "}", "u")` reads them: `\\p{digit}` is General_Category's `Nd`,
 `\\p{letter}` is nothing.

 @param body What stands between `\\p{` and `}`.
 @return The property, or nothing for a body that names none.
*/
[[nodiscard]] constexpr std::optional<property> lookup_property(std::string_view body) noexcept {
    using kind = property::kind;
    const std::size_t equals = body.find('=');
    if (equals != std::string_view::npos) {
        std::string_view name = body;
        name.remove_suffix(body.size() - equals);
        body.remove_prefix(equals + 1);
        return lookup_property(name, body);
    }
    if (const auto found = property::find_value(kind::general_category, body)) {
        return found;
    }
    return property::find_value(kind::binary, body);
}

namespace detail {

/** The ASCII property used to initialize property fields. */
inline constexpr property ascii_property = *lookup_property("ASCII");

}  // namespace detail

}  // namespace webcpp::lexical::ecma262

#endif  // WEBCPP_LEXICAL_REGEX_PROPERTY_HPP
