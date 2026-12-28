// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** The sink of a validation that asks only for the first error that counts. */
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_VM_FIRST_ERROR_SINK_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_VM_FIRST_ERROR_SINK_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/vm/event.hpp>
#include <webcpp/json_schema/detail/vm/sink.hpp>
#include <webcpp/json_schema/output/error.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory_resource>
#include <string>

namespace webcpp::json_schema::detail {

/**
 A sink that keeps one error of those a @ref collecting_sink would hold at the end, its kind, its
 keyword and its instance location, and nothing else: the first; but where the alternatives of an
 `anyOf` or a `oneOf` all failed, the first error of the one whose is about the deepest part of the
 instance, which the instance comes closest to.

 Tip: an instance nested deep fails once for each level above a fault, each error with its whole
 path, so keeping them all costs the square of the depth. The machine asks @ref wants_errors, and
 spells no path while this holds an error.
*/
class first_error_sink {
public:
    /** The machine evaluates every branch in full and calls every member. */
    static constexpr bool records = true;

    /** What the sink held, and when. */
    struct mark {
        /** Whether it held an error: one it held then came before what a discard drops. */
        bool held = false;
        /** The marks given before it. */
        std::uint64_t at = 0;
    };

    /** An empty sink, whose texts live in `resource`. */
    explicit first_error_sink(std::pmr::memory_resource& resource)
        : keyword_(&resource), instance_location_(&resource) {}

    /** Does nothing. */
    void enter(const event_context& /*at*/) noexcept {}

    /** Does nothing. */
    void leave(const event_context& /*at*/, bool /*valid*/) noexcept {}

    /** Keeps `e`, copied, when the sink holds none. */
    void fail(const error& e) {
        if (held_) {
            return;
        }
        held_ = true;
        since_ = marks_;
        depth_ = static_cast<std::size_t>(std::ranges::count(e.instance_location(), '/'));
        kind_ = e.kind();
        keyword_.assign(e.keyword());
        instance_location_.assign(e.instance_location());
    }

    /** Does nothing. */
    void annotate(const annotation& /*a*/) noexcept {}

    /** Whether the sink holds an error now, and a time after every one before. */
    [[nodiscard]] mark checkpoint() noexcept { return {.held = held_, .at = ++marks_}; }

    /** Drops the error unless the sink held it at `m` (P3). */
    void discard(mark m) noexcept { held_ = held_ && m.held; }

    /**
     Whether an error `depth` tokens deep in the instance is deeper than the one held, which is not
     a limit's: past a limit nothing is known.
    */
    [[nodiscard]] bool is_deeper(std::size_t depth) const noexcept {
        return depth > depth_ && kind_ != error_kind::depth_limit &&
               kind_ != error_kind::pattern_limit && kind_ != error_kind::invalid_utf8;
    }

    /** Whether the error held came after the mark at `first`, and before the one at `last`. */
    [[nodiscard]] bool holds_since(std::uint64_t first, std::uint64_t last) const noexcept {
        return first <= since_ && since_ < last;
    }

    /** Drops the error held, for one that takes its place. */
    void make_room() noexcept { held_ = false; }

    /** None: the error held is texts alone, and points to no value. */
    [[nodiscard]] static constexpr std::size_t pointing_errors() noexcept { return 0; }

    /** Whether an error would be kept: none is held. */
    [[nodiscard]] bool wants_errors() const noexcept { return !held_; }

    /** Whether an annotation would be kept: none is. */
    [[nodiscard]] static constexpr bool wants_annotations(bool /*valid*/) noexcept { return false; }

    /** The kind of the error held. */
    [[nodiscard]] error_kind kind() const noexcept { return kind_; }

    /** The keyword of the error held. */
    [[nodiscard]] const std::pmr::string& keyword() const noexcept { return keyword_; }

    /** The instance location of the error held. */
    [[nodiscard]] const std::pmr::string& instance_location() const noexcept {
        return instance_location_;
    }

private:
    bool held_ = false;
    /** The marks given. */
    std::uint64_t marks_ = 0;
    /** The marks given before the error held. */
    std::uint64_t since_ = 0;
    /** The tokens of the instance location of the error held. */
    std::size_t depth_ = 0;
    error_kind kind_ = error_kind::false_schema;
    std::pmr::string keyword_;
    std::pmr::string instance_location_;
};

static_assert(evaluation_sink<first_error_sink>);

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_VM_FIRST_ERROR_SINK_HPP
