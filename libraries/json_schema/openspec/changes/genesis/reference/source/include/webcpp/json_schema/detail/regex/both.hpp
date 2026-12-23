// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 json_schema's adaptor of two visitors of lexical's walk: one walk of a pattern feeds both, the
 backend's emitter and lexical's feature report, each event to each visitor that handles it.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_REGEX_BOTH_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_REGEX_BOTH_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/lexical/regex/events.hpp>
#include <webcpp/lexical/regex/walk.hpp>

#include <type_traits>

namespace webcpp::json_schema::detail::regex {

/**
 Two visitors as one: every event goes to `first`, then to `second`, each when it handles it.
 Both answer every member with `void`, so neither stops the walk and each sees every event; a
 visitor that refuses keeps its refusal for its caller to read after the walk.

 @tparam A The first visitor.
 @tparam B The second.
*/
template <class A, class B>
struct both {
    static_assert((A::handles | B::handles) == lexical::ecma262::event_set::all(),
                  "both declares every event: the two visitors handle them all together");

    /** Every event. */
    static constexpr lexical::ecma262::event_set handles = lexical::ecma262::event_set::all();

    /** The first visitor. */
    A* first;
    /** The second. */
    B* second;

    /** Gives the `pattern_begin` event to each visitor that handles it, the first first. */
    void on_pattern_begin(const lexical::ecma262::event::pattern_begin& e) {
        if constexpr (A::handles.has(lexical::ecma262::event_kind::pattern_begin)) {
            first->on_pattern_begin(e);
        }
        if constexpr (B::handles.has(lexical::ecma262::event_kind::pattern_begin)) {
            second->on_pattern_begin(e);
        }
    }

    /** Gives the `pattern_end` event to each visitor that handles it, the first first. */
    void on_pattern_end(const lexical::ecma262::event::pattern_end& e) {
        if constexpr (A::handles.has(lexical::ecma262::event_kind::pattern_end)) {
            first->on_pattern_end(e);
        }
        if constexpr (B::handles.has(lexical::ecma262::event_kind::pattern_end)) {
            second->on_pattern_end(e);
        }
    }

    /** Gives the `alternative` event to each visitor that handles it, the first first. */
    void on_alternative(const lexical::ecma262::event::alternative& e) {
        if constexpr (A::handles.has(lexical::ecma262::event_kind::alternative)) {
            first->on_alternative(e);
        }
        if constexpr (B::handles.has(lexical::ecma262::event_kind::alternative)) {
            second->on_alternative(e);
        }
    }

    /** Gives the `literal` event to each visitor that handles it, the first first. */
    void on_literal(const lexical::ecma262::event::literal& e) {
        if constexpr (A::handles.has(lexical::ecma262::event_kind::literal)) {
            first->on_literal(e);
        }
        if constexpr (B::handles.has(lexical::ecma262::event_kind::literal)) {
            second->on_literal(e);
        }
    }

    /** Gives the `dot` event to each visitor that handles it, the first first. */
    void on_dot(const lexical::ecma262::event::dot& e) {
        if constexpr (A::handles.has(lexical::ecma262::event_kind::dot)) {
            first->on_dot(e);
        }
        if constexpr (B::handles.has(lexical::ecma262::event_kind::dot)) {
            second->on_dot(e);
        }
    }

    /** Gives the `assertion` event to each visitor that handles it, the first first. */
    void on_assertion(const lexical::ecma262::event::assertion& e) {
        if constexpr (A::handles.has(lexical::ecma262::event_kind::assertion)) {
            first->on_assertion(e);
        }
        if constexpr (B::handles.has(lexical::ecma262::event_kind::assertion)) {
            second->on_assertion(e);
        }
    }

    /** Gives the `class_escape` event to each visitor that handles it, the first first. */
    void on_class_escape(const lexical::ecma262::event::class_escape& e) {
        if constexpr (A::handles.has(lexical::ecma262::event_kind::class_escape)) {
            first->on_class_escape(e);
        }
        if constexpr (B::handles.has(lexical::ecma262::event_kind::class_escape)) {
            second->on_class_escape(e);
        }
    }

    /** Gives the `property` event to each visitor that handles it, the first first. */
    void on_property(const lexical::ecma262::event::property& e) {
        if constexpr (A::handles.has(lexical::ecma262::event_kind::property)) {
            first->on_property(e);
        }
        if constexpr (B::handles.has(lexical::ecma262::event_kind::property)) {
            second->on_property(e);
        }
    }

    /** Gives the `class_begin` event to each visitor that handles it, the first first. */
    void on_class_begin(const lexical::ecma262::event::class_begin& e) {
        if constexpr (A::handles.has(lexical::ecma262::event_kind::class_begin)) {
            first->on_class_begin(e);
        }
        if constexpr (B::handles.has(lexical::ecma262::event_kind::class_begin)) {
            second->on_class_begin(e);
        }
    }

    /** Gives the `class_range` event to each visitor that handles it, the first first. */
    void on_class_range(const lexical::ecma262::event::class_range& e) {
        if constexpr (A::handles.has(lexical::ecma262::event_kind::class_range)) {
            first->on_class_range(e);
        }
        if constexpr (B::handles.has(lexical::ecma262::event_kind::class_range)) {
            second->on_class_range(e);
        }
    }

    /** Gives the `class_end` event to each visitor that handles it, the first first. */
    void on_class_end(const lexical::ecma262::event::class_end& e) {
        if constexpr (A::handles.has(lexical::ecma262::event_kind::class_end)) {
            first->on_class_end(e);
        }
        if constexpr (B::handles.has(lexical::ecma262::event_kind::class_end)) {
            second->on_class_end(e);
        }
    }

    /** Gives the `group_begin` event to each visitor that handles it, the first first. */
    void on_group_begin(const lexical::ecma262::event::group_begin& e) {
        if constexpr (A::handles.has(lexical::ecma262::event_kind::group_begin)) {
            first->on_group_begin(e);
        }
        if constexpr (B::handles.has(lexical::ecma262::event_kind::group_begin)) {
            second->on_group_begin(e);
        }
    }

    /** Gives the `group_end` event to each visitor that handles it, the first first. */
    void on_group_end(const lexical::ecma262::event::group_end& e) {
        if constexpr (A::handles.has(lexical::ecma262::event_kind::group_end)) {
            first->on_group_end(e);
        }
        if constexpr (B::handles.has(lexical::ecma262::event_kind::group_end)) {
            second->on_group_end(e);
        }
    }

    /** Gives the `lookaround_begin` event to each visitor that handles it, the first first. */
    void on_lookaround_begin(const lexical::ecma262::event::lookaround_begin& e) {
        if constexpr (A::handles.has(lexical::ecma262::event_kind::lookaround_begin)) {
            first->on_lookaround_begin(e);
        }
        if constexpr (B::handles.has(lexical::ecma262::event_kind::lookaround_begin)) {
            second->on_lookaround_begin(e);
        }
    }

    /** Gives the `lookaround_end` event to each visitor that handles it, the first first. */
    void on_lookaround_end(const lexical::ecma262::event::lookaround_end& e) {
        if constexpr (A::handles.has(lexical::ecma262::event_kind::lookaround_end)) {
            first->on_lookaround_end(e);
        }
        if constexpr (B::handles.has(lexical::ecma262::event_kind::lookaround_end)) {
            second->on_lookaround_end(e);
        }
    }

    /** Gives the `backreference` event to each visitor that handles it, the first first. */
    void on_backreference(const lexical::ecma262::event::backreference& e) {
        if constexpr (A::handles.has(lexical::ecma262::event_kind::backreference)) {
            first->on_backreference(e);
        }
        if constexpr (B::handles.has(lexical::ecma262::event_kind::backreference)) {
            second->on_backreference(e);
        }
    }

    /** Gives the `quantifier` event to each visitor that handles it, the first first. */
    void on_quantifier(const lexical::ecma262::event::quantifier& e) {
        if constexpr (A::handles.has(lexical::ecma262::event_kind::quantifier)) {
            first->on_quantifier(e);
        }
        if constexpr (B::handles.has(lexical::ecma262::event_kind::quantifier)) {
            second->on_quantifier(e);
        }
    }
};

}  // namespace webcpp::json_schema::detail::regex

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_REGEX_BOTH_HPP
