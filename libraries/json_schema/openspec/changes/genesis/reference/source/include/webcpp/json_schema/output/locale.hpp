// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 A ready message hook over Boost.Locale, outside the convenience header.

 A program that includes it links `/webcpp//boost_locale` and builds with exceptions.

 @see "Output", in the guide.
*/
#ifndef WEBCPP_JSON_SCHEMA_OUTPUT_LOCALE_HPP
#define WEBCPP_JSON_SCHEMA_OUTPUT_LOCALE_HPP

#include <webcpp/json_schema/config.hpp>

#ifdef WEBCPP_JSON_SCHEMA_NO_EXCEPTIONS
// clang-format off
#error "<webcpp/json_schema/output/locale.hpp> needs exceptions: Boost.Locale reports errors by throwing"
// clang-format on
#endif

#include <webcpp/json_schema/detail/json/utf8.hpp>
#include <webcpp/json_schema/output/error.hpp>
#include <webcpp/json_schema/output/messages.hpp>
#include <webcpp/json_schema/traits.hpp>

#include <boost/locale/format.hpp>
#include <boost/locale/message.hpp>

#include <array>
#include <cstddef>
#include <locale>
#include <string>
#include <string_view>

namespace webcpp::json_schema {

/**
 A message hook that translates each template through a locale's Boost.Locale catalogue.

 The template of an error's kind is translated in the domain `webcpp_json_schema`, its context
 the kind's name, as `i18n/webcpp_json_schema.pot` lists them. The locale's message facet should
 return UTF-8. Missing translations and templates with invalid UTF-8 use the English template.
 The named parameters of a translation are filled as the English messages fill them, through
 `boost::locale::format`. Boost.Locale allocates outside the validation's allocators and may throw.

 @tparam Traits The traits, whose allocator the message's string uses.
 @see "Output", in the guide.
*/
template <class Traits = default_traits>
class locale_messages {
public:
    /**
     Makes the hook for a locale.

     @param locale The locale whose `boost::locale::message_format` facet translates, copied.
    */
    explicit locale_messages(const std::locale& locale) : locale_(locale) {}

    /**
     Appends the translated message of an error.

     @param e The error.
     @param out The string appended to.
    */
    void operator()(const error& e, basic_string<Traits>& out) const {
        const auto index = static_cast<std::size_t>(e.kind());
        const auto table = detail::message_table();
        if (index == 0 || index > table.size()) {
            return;
        }
        const auto& entry = table[index - 1];
        const std::string translated =
            boost::locale::translate(std::string(entry.name), std::string(entry.text))
                .str(locale_, "webcpp_json_schema");
        if (!detail::is_valid_utf8(translated)) {
            detail::format_message(entry.text, e, out);
            return;
        }
        // format keeps a reference to each argument until it is written, so the six live here.
        std::array<std::string, parameters.size()> values;
        boost::locale::format format(positional(translated));
        for (std::size_t i = 0; i < parameters.size(); ++i) {
            detail::append_parameter(values[i], parameters[i], e);
            format % values[i];
        }
        const std::string message = format.str(locale_);
        out.append(message.data(), message.size());
    }

private:
    /** The template's parameters, in the order of Boost.Locale's positions 1 to 6. */
    static constexpr std::array<std::string_view, 6> parameters{
        "expected",  // {1}
        "received",  // {2}
        "count",     // {3}
        "names",     // {4}
        "indices",   // {5}
        "keyword",   // {6}
    };

    /** The text with each named parameter replaced by its position, `{expected}` by `{1}`. */
    [[nodiscard]] static std::string positional(std::string_view text) {
        std::string written;
        std::size_t at = 0;
        while (at < text.size()) {
            const std::size_t open = text.find('{', at);
            const std::size_t close = open == std::string_view::npos ? open : text.find('}', open);
            if (close == std::string_view::npos) {
                written.append(text.substr(at));
                break;
            }
            written.append(text.substr(at, open - at));
            const std::string_view name = text.substr(open + 1, close - open - 1);
            std::size_t position = 0;
            while (position < parameters.size() && parameters[position] != name) {
                ++position;
            }
            if (position < parameters.size()) {
                written.push_back('{');
                written.push_back(static_cast<char>('1' + position));
                written.push_back('}');
            } else {
                written.append(text.substr(open, close - open + 1));
            }
            at = close + 1;
        }
        return written;
    }

    std::locale locale_;
};

}  // namespace webcpp::json_schema

#endif  // WEBCPP_JSON_SCHEMA_OUTPUT_LOCALE_HPP
