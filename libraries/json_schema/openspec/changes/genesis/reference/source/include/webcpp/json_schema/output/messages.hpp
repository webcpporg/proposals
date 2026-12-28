// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The English messages: one template per error kind, in one table, and the filling of a template
 from an error.

 @see "Output", in the guide.
*/
#ifndef WEBCPP_JSON_SCHEMA_OUTPUT_MESSAGES_HPP
#define WEBCPP_JSON_SCHEMA_OUTPUT_MESSAGES_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/numbers/decompose.hpp>
#include <webcpp/json_schema/output/error.hpp>

#include <boost/json/object.hpp>
#include <boost/json/value.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <variant>

namespace webcpp::json_schema::detail {

/** The English template of one error kind, and the kind's name, the catalogue's context. */
struct message_template {
    /** The kind. */
    error_kind kind;
    /** Its name, as the catalogue's `msgctxt` writes it. */
    std::string_view name;
    /**
     The template, whose parameters are `{expected}`, `{received}`, `{count}`, `{names}`,
     `{indices}` and `{keyword}`.
    */
    std::string_view text;
};

/**
 The English templates, one per error kind, in the order of @ref error_kind's values.

 A count is phrased so that no number needs a plural. No template holds a quote or a backslash,
 so the catalogue writes each as it stands.

 @return The 45 templates; `table[i].kind` is the kind of value `i + 1`.
*/
inline std::span<const message_template> message_table() noexcept {
    using k = error_kind;
    static constexpr std::array<message_template, 45> table{
        message_template{
            .kind = k::false_schema,
            .name = "false_schema",
            .text = "No value is allowed here.",
        },
        message_template{
            .kind = k::type,
            .name = "type",
            .text = "Expected {expected} but found {received}.",
        },
        message_template{
            .kind = k::enum_value,
            .name = "enum_value",
            .text = "Expected one of {expected} but found {received}.",
        },
        message_template{
            .kind = k::const_value,
            .name = "const_value",
            .text = "Expected {expected} but found {received}.",
        },
        message_template{
            .kind = k::multiple_of,
            .name = "multiple_of",
            .text = "Expected a multiple of {expected} but found {received}.",
        },
        message_template{
            .kind = k::maximum,
            .name = "maximum",
            .text = "Expected at most {expected} but found {received}.",
        },
        message_template{
            .kind = k::exclusive_maximum,
            .name = "exclusive_maximum",
            .text = "Expected less than {expected} but found {received}.",
        },
        message_template{
            .kind = k::minimum,
            .name = "minimum",
            .text = "Expected at least {expected} but found {received}.",
        },
        message_template{
            .kind = k::exclusive_minimum,
            .name = "exclusive_minimum",
            .text = "Expected more than {expected} but found {received}.",
        },
        message_template{
            .kind = k::max_length,
            .name = "max_length",
            .text = "Expected at most {expected} characters but found {count}.",
        },
        message_template{
            .kind = k::min_length,
            .name = "min_length",
            .text = "Expected a length of at least {expected}, found {count}.",
        },
        message_template{
            .kind = k::pattern,
            .name = "pattern",
            .text = "Expected a string matching {expected} but found {received}.",
        },
        message_template{
            .kind = k::pattern_limit,
            .name = "pattern_limit",
            .text = "The pattern {expected} is too costly to match against {received}.",
        },
        message_template{
            .kind = k::format,
            .name = "format",
            .text = "Expected a string of format {expected} but found {received}.",
        },
        message_template{
            .kind = k::max_items,
            .name = "max_items",
            .text = "Expected an item count of at most {expected}, found {count}.",
        },
        message_template{
            .kind = k::min_items,
            .name = "min_items",
            .text = "Expected an item count of at least {expected}, found {count}.",
        },
        message_template{
            .kind = k::unique_items,
            .name = "unique_items",
            .text = "Expected unique items but items {indices} are equal.",
        },
        message_template{
            .kind = k::contains,
            .name = "contains",
            .text = "Expected an item matching the contains schema but found none.",
        },
        message_template{
            .kind = k::min_contains,
            .name = "min_contains",
            .text = "Expected a match count of at least {expected}, found {count}.",
        },
        message_template{
            .kind = k::max_contains,
            .name = "max_contains",
            .text = "Expected a match count of at most {expected}, found {count}.",
        },
        message_template{
            .kind = k::max_properties,
            .name = "max_properties",
            .text = "Expected a property count of at most {expected}, found {count}.",
        },
        message_template{
            .kind = k::min_properties,
            .name = "min_properties",
            .text = "Expected a property count of at least {expected}, found {count}.",
        },
        message_template{
            .kind = k::required,
            .name = "required",
            .text = "Required properties {names} are missing.",
        },
        message_template{
            .kind = k::dependent_required,
            .name = "dependent_required",
            .text = "Required properties {names} are missing.",
        },
        message_template{
            .kind = k::properties,
            .name = "properties",
            .text = "Properties {names} do not match their schemas.",
        },
        message_template{
            .kind = k::pattern_properties,
            .name = "pattern_properties",
            .text = "Properties {names} do not match the schemas of their patterns.",
        },
        message_template{
            .kind = k::additional_properties,
            .name = "additional_properties",
            .text = "Additional properties {names} are not allowed.",
        },
        message_template{
            .kind = k::property_names,
            .name = "property_names",
            .text = "Property names {names} do not match the propertyNames schema.",
        },
        message_template{
            .kind = k::dependent_schemas,
            .name = "dependent_schemas",
            .text = "The schemas required by properties {names} do not match.",
        },
        message_template{
            .kind = k::prefix_items,
            .name = "prefix_items",
            .text = "Expected the first items to match their schemas; failing: {count}.",
        },
        message_template{
            .kind = k::items,
            .name = "items",
            .text = "Expected every item to match the items schema; failing: {count}.",
        },
        message_template{
            .kind = k::unevaluated_items,
            .name = "unevaluated_items",
            .text = "Unevaluated items are not allowed; found: {count}.",
        },
        message_template{
            .kind = k::unevaluated_properties,
            .name = "unevaluated_properties",
            .text = "Unevaluated properties {names} are not allowed.",
        },
        message_template{
            .kind = k::all_of,
            .name = "all_of",
            .text = "Expected the value to match every allOf schema.",
        },
        message_template{
            .kind = k::any_of,
            .name = "any_of",
            .text = "Expected the value to match at least one anyOf schema.",
        },
        message_template{
            .kind = k::one_of,
            .name = "one_of",
            .text = "Expected the value to match exactly one oneOf schema; matching: {indices}.",
        },
        message_template{
            .kind = k::not_schema,
            .name = "not_schema",
            .text = "Expected the value not to match the not schema.",
        },
        message_template{
            .kind = k::if_then_else,
            .name = "if_then_else",
            .text = "Expected the value to match the schema its if selects.",
        },
        message_template{
            .kind = k::reference,
            .name = "reference",
            .text = "Expected the value to match the referenced schema {expected}.",
        },
        message_template{
            .kind = k::content,
            .name = "content",
            .text = "Expected content that decodes and matches its schema.",
        },
        message_template{
            .kind = k::schema,
            .name = "schema",
            .text = "Expected the value to match the schema.",
        },
        message_template{
            .kind = k::user,
            .name = "user",
            .text = "Expected the value to satisfy {keyword}.",
        },
        message_template{
            .kind = k::depth_limit,
            .name = "depth_limit",
            .text = "The value nests deeper than the limit of {count}.",
        },
        message_template{
            .kind = k::work_limit,
            .name = "work_limit",
            .text = "The validation needs more work than its limit of {count} steps.",
        },
        message_template{
            .kind = k::invalid_utf8,
            .name = "invalid_utf8",
            .text = "The value holds text that is not UTF-8, which no pattern can search.",
        },
    };
    return table;
}

/** The most bytes a value takes in a message, the ellipsis included. */
inline constexpr std::size_t message_value_bytes = 64;

/**
 The start of a value's compact JSON, up to one byte past @ref message_value_bytes, so that a
 longer text is known to be cut.

 It writes into a fixed buffer and stops once the buffer is full, so it allocates nothing and
 costs what the first bytes cost, however large the value: each level of nesting writes a byte at
 least, so the stack of open containers never outgrows the buffer. A double is written in its
 shortest text that reads back as it, as `std::to_chars` writes it.
*/
class json_prefix {
public:
    /** The prefix of `v`. */
    explicit json_prefix(const boost::json::value& v) noexcept { write(v); }

    /** The bytes written. */
    [[nodiscard]] std::string_view text() const noexcept { return {buffer_.data(), size_}; }

    /** Whether the value's text is longer than the bytes a message gives it. */
    [[nodiscard]] bool cut() const noexcept { return size_ > message_value_bytes; }

private:
    static constexpr std::size_t capacity = message_value_bytes + 1;

    /** An open array or object, and its next element. */
    struct open {
        const boost::json::value* container = nullptr;
        std::size_t next = 0;
    };

    [[nodiscard]] bool full() const noexcept { return size_ == capacity; }

    void put(char c) noexcept {
        if (!full()) {
            buffer_[size_++] = c;
        }
    }

    void put(std::string_view s) noexcept {
        for (const char c : s) {
            put(c);
        }
    }

    void put_string(std::string_view s) noexcept {
        static constexpr std::string_view hex = "0123456789abcdef";
        put('"');
        for (const char c : s) {
            const auto byte = static_cast<unsigned char>(c);
            switch (c) {
                case '"': put("\\\""); break;
                case '\\': put("\\\\"); break;
                case '\n': put("\\n"); break;
                case '\r': put("\\r"); break;
                case '\t': put("\\t"); break;
                case '\b': put("\\b"); break;
                case '\f': put("\\f"); break;
                default:
                    if (byte < 0x20) {
                        put("\\u00");
                        put(hex[byte >> 4U]);
                        put(hex[byte & 0xFU]);
                    } else {
                        put(c);
                    }
            }
            if (full()) {
                return;
            }
        }
        put('"');
    }

    template <class Number>
    void put_number(Number n) noexcept {
        std::array<char, 32> digits{};
        const auto written = std::to_chars(digits.data(), digits.data() + digits.size(), n);
        put(std::string_view(digits.data(), static_cast<std::size_t>(written.ptr - digits.data())));
    }

    /** Writes a scalar, or opens a container on the stack. */
    void value(const boost::json::value& v) noexcept {
        switch (v.kind()) {
            case boost::json::kind::null: put("null"); return;
            case boost::json::kind::bool_: put(v.get_bool() ? "true" : "false"); return;
            case boost::json::kind::int64: put_number(v.get_int64()); return;
            case boost::json::kind::uint64: put_number(v.get_uint64()); return;
            case boost::json::kind::double_: put_number(v.get_double()); return;
            case boost::json::kind::string: put_string(v.get_string()); return;
            case boost::json::kind::array: put('['); break;
            case boost::json::kind::object: put('{'); break;
        }
        if (!full()) {
            stack_[depth_++] = {.container = &v, .next = 0};
        }
    }

    void write(const boost::json::value& root) noexcept {
        value(root);
        while (depth_ != 0 && !full()) {
            open& top = stack_[depth_ - 1];
            if (const auto* array = top.container->if_array()) {
                if (top.next == array->size()) {
                    put(']');
                    --depth_;
                    continue;
                }
                if (top.next != 0) {
                    put(',');
                }
                value((*array)[top.next++]);
                continue;
            }
            const boost::json::object& object = top.container->get_object();
            if (top.next == object.size()) {
                put('}');
                --depth_;
                continue;
            }
            if (top.next != 0) {
                put(',');
            }
            const auto& member = *(object.begin() + static_cast<std::ptrdiff_t>(top.next++));
            put_string(member.key());
            put(':');
            value(member.value());
        }
    }

    std::array<char, capacity> buffer_{};
    std::size_t size_ = 0;
    /** One open container per byte at most: `[` or `{` is written before each is pushed. */
    std::array<open, capacity> stack_{};
    std::size_t depth_ = 0;
};

/**
 Appends `v`'s compact JSON to `out`, at most @ref message_value_bytes bytes: a longer text keeps
 its first bytes, backed off to the start of a code point, then `...`.
*/
template <class String>
void append_value(String& out, const boost::json::value& v) {
    const json_prefix prefix(v);
    if (!prefix.cut()) {
        out.append(prefix.text());
        return;
    }
    static constexpr std::string_view ellipsis = "...";
    std::size_t keep = message_value_bytes - ellipsis.size();
    while (keep != 0 && (static_cast<unsigned char>(prefix.text()[keep]) & 0xC0U) == 0x80U) {
        --keep;  // a continuation byte: the code point starts before it
    }
    out.append(prefix.text().substr(0, keep));
    out.append(ellipsis);
}

/** Whether `types`, the value of a `type`, holds `integer`. */
inline bool names_integer(const boost::json::value& types) noexcept {
    const auto is_integer = [](const boost::json::value& name) {
        const auto* text = name.if_string();
        return text != nullptr && *text == "integer";
    };
    const auto* many = types.if_array();
    return many == nullptr ? is_integer(types) : std::ranges::any_of(*many, is_integer);
}

/**
 The JSON type name of `v`, which a `type` of the value `types` refused: `integer` for an integral
 number, but `number` when that was asked for, as `1.0` is no integer in draft 4.
*/
inline std::string_view type_name(const boost::json::value& v,
                                  const boost::json::value& types) noexcept {
    switch (v.kind()) {
        case boost::json::kind::null: return "null";
        case boost::json::kind::bool_: return "boolean";
        case boost::json::kind::object: return "object";
        case boost::json::kind::array: return "array";
        case boost::json::kind::string: return "string";
        default: return is_integer_value(v, true) && !names_integer(types) ? "integer" : "number";
    }
}

/** Appends `type`'s value, the type names joined by " or ", unquoted. */
template <class String>
void append_types(String& out, const boost::json::value& types) {
    if (const auto* one = types.if_string()) {
        out.append(std::string_view(*one));
        return;
    }
    const auto* many = types.if_array();
    if (many == nullptr) {
        append_value(out, types);
        return;
    }
    for (std::size_t i = 0; i < many->size(); ++i) {
        if (i != 0) {
            out.append(" or ");
        }
        if (const auto* name = (*many)[i].if_string()) {
            out.append(std::string_view(*name));
        }
    }
}

/** Appends a count, in decimal. */
template <class String>
void append_count(String& out, std::uint64_t n) {
    std::array<char, 24> digits{};
    const auto written = std::to_chars(digits.data(), digits.data() + digits.size(), n);
    out.append(
        std::string_view(digits.data(), static_cast<std::size_t>(written.ptr - digits.data())));
}

/** Appends the details' names, each quoted, joined by ", ". */
template <class String>
void append_names(String& out, const decltype(error_details::value)& details) {
    if (const auto* names = std::get_if<std::span<const std::string_view>>(&details)) {
        for (std::size_t i = 0; i < names->size(); ++i) {
            out.append(i == 0 ? "\"" : ", \"");
            out.append((*names)[i]);
            out.append("\"");
        }
    }
}

/** Appends the details' indices joined by ", ". */
template <class String>
void append_indices(String& out, const decltype(error_details::value)& details) {
    if (const auto* indices = std::get_if<std::span<const std::size_t>>(&details)) {
        for (std::size_t i = 0; i < indices->size(); ++i) {
            if (i != 0) {
                out.append(", ");
            }
            append_count(out, (*indices)[i]);
        }
    }
}

/** Appends the value of the parameter `name` of `e`; false for a name no template knows. */
template <class String>
bool append_parameter(String& out, std::string_view name, const error& e) {
    const auto& details = e.details().value;
    if (name == "expected") {
        if (e.kind() == error_kind::type) {
            append_types(out, e.expected());
        } else {
            append_value(out, e.expected());
        }
    } else if (name == "received") {
        if (e.kind() == error_kind::type) {
            out.append(type_name(e.received(), e.expected()));
        } else {
            append_value(out, e.received());
        }
    } else if (name == "count") {
        if (const auto* n = std::get_if<std::uint64_t>(&details)) {
            append_count(out, *n);
        }
    } else if (name == "names") {
        append_names(out, details);
    } else if (name == "indices") {
        append_indices(out, details);
    } else if (name == "keyword") {
        out.append(e.keyword());
    } else {
        return false;
    }
    return true;
}

/**
 Appends to `out` the template `text` filled from `e`.

 The template is scanned once: its text is copied, and each `{name}` is replaced by that
 parameter's rendering; an unknown name, and a `{` without its `}`, is copied as written.

 @param text The template.
 @param e The error.
 @param out The string appended to; nothing else is allocated.
*/
template <class String>
void format_message(std::string_view text, const error& e, String& out) {
    std::size_t at = 0;
    while (at < text.size()) {
        const std::size_t open = text.find('{', at);
        const std::size_t close = open == std::string_view::npos ? open : text.find('}', open);
        if (close == std::string_view::npos) {
            out.append(text.substr(at));
            return;
        }
        out.append(text.substr(at, open - at));
        if (!append_parameter(out, text.substr(open + 1, close - open - 1), e)) {
            out.append(text.substr(open, close - open + 1));
        }
        at = close + 1;
    }
}

/**
 Appends the English message of `e`: the template of its kind, filled.

 @param e The error.
 @param out The string appended to.
*/
template <class String>
void append_message(const error& e, String& out) {
    const auto index = static_cast<std::size_t>(e.kind());
    const auto table = message_table();
    if (index == 0 || index > table.size()) {
        return;
    }
    format_message(table[index - 1].text, e, out);
}

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_OUTPUT_MESSAGES_HPP
