// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 A record's units as a tree: each unit's children, errors and annotations, in evaluation order, so
 that a renderer walks them without recursion.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_OUTPUT_UNITS_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_OUTPUT_UNITS_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/output/record.hpp>

#include <cstddef>
#include <cstdint>
#include <memory_resource>
#include <span>
#include <vector>

namespace webcpp::json_schema::detail {

/** The end of a list of @ref unit_tree. */
inline constexpr std::uint32_t no_item = 0xFFFF'FFFFU;

/**
 One list per unit of its children, of its errors and of its annotations, each in ascending order,
 as singly linked lists over indices, in the given resource.

 A unit's children have greater indices than it, since a unit is entered before its children: a
 renderer that runs over the units from the last to the first sees every child before its parent,
 with no stack.
*/
class unit_tree {
public:
    /**
     The tree of `units`, whose errors and annotations belong to the units `error_units` and
     `annotation_units` give.

     @param units The units, a parent before its children.
     @param error_units The unit of each error.
     @param annotation_units The unit of each annotation.
     @param scratch The resource of the lists.
    */
    unit_tree(std::span<const unit> units, std::span<const std::uint32_t> error_units,
              std::span<const std::uint32_t> annotation_units, std::pmr::memory_resource& scratch)
        : first_child_(units.size(), no_item, &scratch),
          next_sibling_(units.size(), no_item, &scratch),
          first_error_(units.size(), no_item, &scratch),
          next_error_(error_units.size(), no_item, &scratch),
          first_annotation_(units.size(), no_item, &scratch),
          next_annotation_(annotation_units.size(), no_item, &scratch) {
        // From the last to the first, each prepended: every list ends in ascending order.
        for (std::size_t i = units.size(); i-- > 0;) {
            const std::uint32_t parent = units[i].parent;
            if (parent != no_unit && parent < units.size()) {
                next_sibling_[i] = first_child_[parent];
                first_child_[parent] = static_cast<std::uint32_t>(i);
            }
        }
        link(error_units, first_error_, next_error_);
        link(annotation_units, first_annotation_, next_annotation_);
    }

    /** The first child of `u`, or @ref no_item. */
    [[nodiscard]] std::uint32_t first_child(std::uint32_t u) const noexcept {
        return first_child_[u];
    }

    /** The child after `c` of its parent, or @ref no_item. */
    [[nodiscard]] std::uint32_t next_sibling(std::uint32_t c) const noexcept {
        return next_sibling_[c];
    }

    /** The first error of `u`, or @ref no_item. */
    [[nodiscard]] std::uint32_t first_error(std::uint32_t u) const noexcept {
        return first_error_[u];
    }

    /** The error after `e` in its unit, or @ref no_item. */
    [[nodiscard]] std::uint32_t next_error(std::uint32_t e) const noexcept {
        return next_error_[e];
    }

    /** The first annotation of `u`, or @ref no_item. */
    [[nodiscard]] std::uint32_t first_annotation(std::uint32_t u) const noexcept {
        return first_annotation_[u];
    }

    /** The annotation after `a` in its unit, or @ref no_item. */
    [[nodiscard]] std::uint32_t next_annotation(std::uint32_t a) const noexcept {
        return next_annotation_[a];
    }

private:
    static void link(std::span<const std::uint32_t> owners, std::pmr::vector<std::uint32_t>& first,
                     std::pmr::vector<std::uint32_t>& next) {
        for (std::size_t i = owners.size(); i-- > 0;) {
            const std::uint32_t u = owners[i];
            if (u < first.size()) {
                next[i] = first[u];
                first[u] = static_cast<std::uint32_t>(i);
            }
        }
    }

    std::pmr::vector<std::uint32_t> first_child_;
    std::pmr::vector<std::uint32_t> next_sibling_;
    std::pmr::vector<std::uint32_t> first_error_;
    std::pmr::vector<std::uint32_t> next_error_;
    std::pmr::vector<std::uint32_t> first_annotation_;
    std::pmr::vector<std::uint32_t> next_annotation_;
};

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_OUTPUT_UNITS_HPP
