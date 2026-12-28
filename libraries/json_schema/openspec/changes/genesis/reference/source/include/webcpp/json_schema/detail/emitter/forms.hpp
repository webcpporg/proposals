// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The forms each dialect writes: the names it spells keywords with, the keywords it has no form
 for, and the few rewrites that keep a schema's verdicts in a dialect that says it another way.

 The emitter reads this table and nothing else of a dialect, so that each row of the table of
 forms is one function here and one line of the writer.

 @see "The emitter", in the guide.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_EMITTER_FORMS_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_EMITTER_FORMS_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/dialects/dialect.hpp>
#include <webcpp/json_schema/ir/keyword.hpp>

#include <cstdint>
#include <string_view>

namespace webcpp::json_schema::detail {

/**
 The canonical name of a kind, including the additional annotations of OpenAPI 3.0.

 @param kind The kind.
 @return The keyword's name, or `""` for a kind that is named by its own keyword.
*/
[[nodiscard]] constexpr std::string_view keyword_name(ir::keyword_kind kind) noexcept {
    using k = ir::keyword_kind;
    switch (kind) {
        case k::ref: return "$ref";
        case k::dynamic_ref: return "$dynamicRef";
        case k::defs: return "$defs";
        case k::comment: return "$comment";
        case k::all_of: return "allOf";
        case k::any_of: return "anyOf";
        case k::one_of: return "oneOf";
        case k::not_: return "not";
        case k::if_: return "if";
        case k::then_: return "then";
        case k::else_: return "else";
        case k::dependent_schemas: return "dependentSchemas";
        case k::prefix_items: return "prefixItems";
        case k::items: return "items";
        case k::contains: return "contains";
        case k::properties: return "properties";
        case k::pattern_properties: return "patternProperties";
        case k::additional_properties: return "additionalProperties";
        case k::property_names: return "propertyNames";
        case k::unevaluated_items: return "unevaluatedItems";
        case k::unevaluated_properties: return "unevaluatedProperties";
        case k::type: return "type";
        case k::enum_: return "enum";
        case k::const_: return "const";
        case k::multiple_of: return "multipleOf";
        case k::maximum: return "maximum";
        case k::exclusive_maximum: return "exclusiveMaximum";
        case k::minimum: return "minimum";
        case k::exclusive_minimum: return "exclusiveMinimum";
        case k::max_length: return "maxLength";
        case k::min_length: return "minLength";
        case k::pattern: return "pattern";
        case k::max_items: return "maxItems";
        case k::min_items: return "minItems";
        case k::unique_items: return "uniqueItems";
        case k::max_contains: return "maxContains";
        case k::min_contains: return "minContains";
        case k::max_properties: return "maxProperties";
        case k::min_properties: return "minProperties";
        case k::required: return "required";
        case k::dependent_required: return "dependentRequired";
        case k::format: return "format";
        case k::content_encoding: return "contentEncoding";
        case k::content_media_type: return "contentMediaType";
        case k::content_schema: return "contentSchema";
        case k::title: return "title";
        case k::description: return "description";
        case k::default_: return "default";
        case k::deprecated: return "deprecated";
        case k::read_only: return "readOnly";
        case k::write_only: return "writeOnly";
        case k::examples: return "examples";
        case k::discriminator: return "discriminator";
        case k::example: return "example";
        case k::xml: return "xml";
        case k::external_docs: return "externalDocs";
        case k::unknown:
        case k::ignored:
        case k::user: return "";
    }
    return "";
}

/**
 Whether a keyword only annotates: it never changes a verdict, so a `$ref` that a dialect gives
 no siblings may keep it beside it.

 @param kind The kind.
 @return `true` for the annotations, and for the kinds that nothing evaluates.
*/
[[nodiscard]] constexpr bool is_annotation(ir::keyword_kind kind) noexcept {
    using k = ir::keyword_kind;
    switch (kind) {
        case k::comment:
        case k::title:
        case k::description:
        case k::default_:
        case k::deprecated:
        case k::read_only:
        case k::write_only:
        case k::examples:
        case k::discriminator:
        case k::example:
        case k::xml:
        case k::external_docs:
        case k::unknown:
        case k::ignored:
        case k::defs: return true;
        default: return false;
    }
}

/** The forms of one target dialect. */
class forms {
public:
    /**
     The forms of `target`.

     @param target The dialect written.
    */
    explicit constexpr forms(dialect target) noexcept : target_(target) {}

    /** The dialect. */
    [[nodiscard]] constexpr dialect target() const noexcept { return target_; }

    /** Whether the dialect is one of the six. */
    [[nodiscard]] constexpr bool valid() const noexcept {
        return target_ >= dialect::draft4 && target_ <= dialect::openapi3_0;
    }

    /** Whether the dialect is OpenAPI 3.0, whose definitions are the caller's components. */
    [[nodiscard]] constexpr bool components() const noexcept {
        return target_ == dialect::openapi3_0;
    }

    /** Whether the dialect is draft 4 or OpenAPI 3.0, which read draft 4's keywords. */
    [[nodiscard]] constexpr bool draft4_forms() const noexcept {
        return target_ == dialect::draft4 || components();
    }

    /** Whether the dialect is one of the drafts 4, 6 and 7. */
    [[nodiscard]] constexpr bool old_draft() const noexcept {
        return target_ == dialect::draft4 || target_ == dialect::draft6 ||
               target_ == dialect::draft7;
    }

    /** Whether the dialect ignores the keywords beside a `$ref`. */
    [[nodiscard]] constexpr bool ref_hides_siblings() const noexcept {
        return old_draft() || components();
    }

    /** Whether the dialect has `true` and `false` as schemas. */
    [[nodiscard]] constexpr bool boolean_schemas() const noexcept { return !draft4_forms(); }

    /**
     Whether the keyword `name`, which holds one schema, may hold a boolean: any where booleans are
     schemas, and these two in draft 4 and OpenAPI 3.0.
    */
    [[nodiscard]] constexpr bool boolean_in(std::string_view name) const noexcept {
        return boolean_schemas() || name == "additionalProperties" || name == "additionalItems";
    }

    /** Whether `exclusiveMaximum` and `exclusiveMinimum` are numbers, not draft 4's flags. */
    [[nodiscard]] constexpr bool numeric_exclusive() const noexcept { return !draft4_forms(); }

    /** Whether the dialect has `const`. */
    [[nodiscard]] constexpr bool has_const() const noexcept { return !draft4_forms(); }

    /** Whether `dependentRequired` and `dependentSchemas` are one keyword, `dependencies`. */
    [[nodiscard]] constexpr bool merged_dependencies() const noexcept { return old_draft(); }

    /** Whether the dialect is 2020-12, which alone has `prefixItems` and `$dynamicRef`. */
    [[nodiscard]] constexpr bool is_2020() const noexcept {
        return target_ == dialect::draft2020_12;
    }

    /** Whether the dialect is 2019-09, which alone has `$recursiveRef`. */
    [[nodiscard]] constexpr bool is_2019() const noexcept {
        return target_ == dialect::draft2019_09;
    }

    /** Whether a plain anchor is a `$anchor`, and not a fragment `$id`. */
    [[nodiscard]] constexpr bool has_anchor() const noexcept { return is_2019() || is_2020(); }

    /** Whether a plain anchor of the dialect may have the name, itself one of some dialect's. */
    [[nodiscard]] constexpr bool names_anchor(std::string_view name) const noexcept {
        return is_2020() ? name.find(':') == std::string_view::npos
                         : !is_2019() || !name.starts_with('_');
    }

    /** The keyword that holds the definitions, where the dialect has one. */
    [[nodiscard]] constexpr std::string_view defs_name() const noexcept {
        return old_draft() ? "definitions" : "$defs";
    }

    /** The keyword for a resource's URI; `""` where the dialect has none. */
    [[nodiscard]] constexpr std::string_view id_name() const noexcept {
        if (components()) {
            return "";
        }
        return target_ == dialect::draft4 ? "id" : "$id";
    }

    /**
     Whether the dialect has a form for a kind.

     @param kind The kind.
     @return Whether the kind has a writer for the target. OpenAPI 3.0 allows only kinds
     with a defined mapping to a Schema Object, Reference Object or component.
    */
    [[nodiscard]] constexpr bool supports(ir::keyword_kind kind) const noexcept {
        if (components()) {
            return openapi_supports(kind);
        }
        using k = ir::keyword_kind;
        switch (kind) {
            case k::contains:
            case k::property_names: return target_ != dialect::draft4;
            case k::if_:
            case k::then_:
            case k::else_: return target_ >= dialect::draft7;
            case k::max_contains:
            case k::min_contains:
            case k::unevaluated_items:
            case k::unevaluated_properties: return is_2019() || is_2020();
            default: return true;
        }
    }

    /**
     Whether an unknown or user keyword of this name can be copied.

     @param name The keyword's name.
     @return Whether the target admits raw names, or the name is an OpenAPI extension.
    */
    [[nodiscard]] constexpr bool allows_raw(std::string_view name) const noexcept {
        return !components() || name.starts_with("x-");
    }

    /**
     The name the dialect spells a kind with.

     @param kind The kind.
     @param beside_prefix_items Whether the node also has `prefixItems`, which turns `items` into
     `additionalItems` where the array form of `items` is the dialect's.
     @return The name, or `""` for a kind that is named by its own keyword.
    */
    [[nodiscard]] constexpr std::string_view name(ir::keyword_kind kind,
                                                  bool beside_prefix_items) const noexcept {
        using k = ir::keyword_kind;
        switch (kind) {
            case k::defs: return defs_name();
            case k::prefix_items: return is_2020() ? "prefixItems" : "items";
            case k::items: return beside_prefix_items && !is_2020() ? "additionalItems" : "items";
            case k::dependent_required:
            case k::dependent_schemas:
                return merged_dependencies() ? "dependencies" : keyword_name(kind);
            default: return keyword_name(kind);
        }
    }

    /**
     Whether the dialect reads a name as one of its own keywords, so that an unknown keyword of
     that name would not stay an annotation there.

     @param word A member name.
     @return `true` for the names the dialect gives the kinds it has, for its core and reference
     keywords, and in 2019-09 and 2020-12 for `definitions` and `dependencies`, which
     `compatibility_keywords` reads there by default.
    */
    [[nodiscard]] constexpr bool reserves(std::string_view word) const noexcept {
        if (word.empty()) {
            return false;
        }
        using k = ir::keyword_kind;
        constexpr std::uint8_t last_kind = 127;
        for (std::uint8_t i = 1; i <= last_kind; ++i) {
            const auto kind = static_cast<k>(i);
            if (supports(kind) && (name(kind, false) == word || name(kind, true) == word)) {
                switch (kind) {
                    case k::discriminator:
                    case k::example:
                    case k::xml:
                    case k::external_docs: return components();
                    default: return true;
                }
            }
        }
        return word == "$schema" || word == id_name() || (has_anchor() && word == "$anchor") ||
               (has_anchor() &&
                (word == "$vocabulary" || word == "definitions" || word == "dependencies")) ||
               (is_2020() && word == "$dynamicAnchor") ||
               (is_2019() && (word == "$recursiveRef" || word == "$recursiveAnchor"));
    }

private:
    [[nodiscard]] static constexpr bool openapi_supports(ir::keyword_kind kind) noexcept {
        using k = ir::keyword_kind;
        switch (kind) {
            case k::ref:
            case k::defs:
            case k::all_of:
            case k::any_of:
            case k::one_of:
            case k::not_:
            case k::items:
            case k::properties:
            case k::additional_properties:
            case k::type:
            case k::enum_:
            case k::const_:
            case k::multiple_of:
            case k::maximum:
            case k::exclusive_maximum:
            case k::minimum:
            case k::exclusive_minimum:
            case k::max_length:
            case k::min_length:
            case k::pattern:
            case k::max_items:
            case k::min_items:
            case k::unique_items:
            case k::max_properties:
            case k::min_properties:
            case k::required:
            case k::format:
            case k::title:
            case k::description:
            case k::default_:
            case k::deprecated:
            case k::read_only:
            case k::write_only:
            case k::discriminator:
            case k::example:
            case k::xml:
            case k::external_docs:
            case k::unknown:
            case k::ignored:
            case k::user: return true;
            default: return false;
        }
    }

    dialect target_;
};

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_EMITTER_FORMS_HPP
