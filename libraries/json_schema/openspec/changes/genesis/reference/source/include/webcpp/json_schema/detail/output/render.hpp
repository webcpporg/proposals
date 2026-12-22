// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The output formats of 2020-12 (core, section 12.4) written from an outcome's record: `flag`,
 `basic`, `detailed` and `verbose`, each iteratively, in the storage given.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_OUTPUT_RENDER_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_OUTPUT_RENDER_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/json/deep_copy.hpp>
#include <webcpp/json_schema/detail/json/pointer.hpp>
#include <webcpp/json_schema/detail/output/record.hpp>
#include <webcpp/json_schema/detail/output/units.hpp>
#include <webcpp/json_schema/errors.hpp>
#include <webcpp/json_schema/output/error.hpp>
#include <webcpp/json_schema/output/messages.hpp>
#include <webcpp/json_schema/traits.hpp>

#include <boost/assert.hpp>
#include <boost/json/array.hpp>
#include <boost/json/object.hpp>
#include <boost/json/storage_ptr.hpp>
#include <boost/json/string.hpp>
#include <boost/json/value.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <memory_resource>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace webcpp::json_schema::detail {

template <traits Traits>
struct outcome_state;

/**
 The message of `e`: the hook's when the validation was given one, else the English template of
 its kind, filled, in the validation's allocator.
*/
template <traits Traits>
basic_string<Traits> message_of(const outcome_state<Traits>& state, const error& e) {
    using char_allocator =
        std::allocator_traits<typename Traits::allocator_type>::template rebind_alloc<char>;
    basic_string<Traits> out{char_allocator(state.allocator)};
    if (state.messages) {
        (*state.messages)(e, out);
    } else {
        append_message(e, out);
    }
    return out;
}

/**
 Writes the reports of one outcome, in the storage given, its scratch in the validation's
 resource.

 A unit's items are its children, its errors and its annotations, merged in evaluation order: an
 error comes after the units entered before it was recorded (@ref record::error_positions) and
 before the others. Every format runs over the units from the last to the first, so each unit's
 children are written before it, without recursion.
*/
template <traits Traits>
class report_writer {
public:
    /** A writer of `state`'s reports into `storage`. */
    report_writer(const outcome_state<Traits>& state, boost::json::storage_ptr storage) noexcept
        : state_(state), events_(state.events), storage_(std::move(storage)) {}

    /** `flag`: the verdict alone. */
    [[nodiscard]] boost::json::value flag() const {
        boost::json::object report(storage_);
        report.emplace("valid", state_.valid);
        return report;
    }

    /**
     `basic`: the errors that count, as a flat list in evaluation order; when the instance is
     valid, the annotations, when some were collected.
    */
    [[nodiscard]] boost::json::value basic() const {
        boost::json::object report(storage_);
        report.emplace("valid", state_.valid);
        if (!state_.valid) {
            boost::json::array errors(storage_);
            for (const error& e : events_.errors()) {
                errors.push_back(error_leaf(e));
            }
            report.emplace("errors", std::move(errors));
            return report;
        }
        if (!events_.annotations().empty()) {
            boost::json::array annotations(storage_);
            for (const annotation& a : events_.annotations()) {
                annotations.push_back(annotation_leaf(a));
            }
            report.emplace("annotations", std::move(annotations));
        }
        return report;
    }

    /**
     `detailed`: the failing units that count, as the schema nests them; a unit with no item is
     removed and a unit with one is replaced by it, but the root, which is always written. A
     valid instance is written as `basic` writes it.
    */
    [[nodiscard]] boost::json::value detailed() const {
        if (state_.valid) {
            return basic();
        }
        const std::span<const unit> units = events_.units();
        const unit_tree tree(units, events_.error_units(), {}, scratch());
        const report_events leaves{
            .errors = events_.errors(),
            .error_positions = events_.error_positions(),
        };
        written outputs(units.size(), storage_, scratch());
        for (std::size_t i = units.size(); i-- > 0;) {
            const auto u = static_cast<std::uint32_t>(i);
            if (!units[u].counts || units[u].valid) {
                continue;
            }
            boost::json::array items = items_of(u, tree, outputs, leaves, false);
            if (units[u].parent == no_unit) {
                boost::json::object root = unit_object(units[u]);
                root.emplace("errors", std::move(items));
                return root;
            }
            if (items.size() == 1) {
                outputs.keep(u, std::move(items[0]));
            } else if (!items.empty()) {
                boost::json::object node = unit_object(units[u]);
                node.emplace("errors", std::move(items));
                outputs.keep(u, std::move(node));
            }
        }
        return flag();
    }

    /**
     `verbose`: every unit, those that no longer count included, each with its verdict, its
     errors and its annotations, a valid unit's items under `annotations` and a failed one's
     under `errors` (core, section 12.4.4).

     @return The report, or @ref errc::output_not_collected when the validation did not collect
     everything.
    */
    [[nodiscard]] result<boost::json::value> verbose() const {
        if (events_.collected() != collect::everything) {
            return make_diagnostic(errc::output_not_collected, {}, {});
        }
        const std::span<const unit> units = events_.units();
        const unit_tree tree(units, events_.recorded_error_units(),
                             events_.recorded_annotation_units(), scratch());
        const report_events leaves{
            .errors = events_.recorded_errors(),
            .error_positions = events_.recorded_error_positions(),
            .annotations = events_.recorded_annotations(),
            .annotation_positions = events_.recorded_annotation_positions(),
            .annotation_errors_before = events_.recorded_annotation_errors_before(),
        };
        written outputs(units.size(), storage_, scratch());
        for (std::size_t i = units.size(); i-- > 0;) {
            const auto u = static_cast<std::uint32_t>(i);
            boost::json::array items = items_of(u, tree, outputs, leaves, true);
            boost::json::object node = unit_object(units[u]);
            if (!items.empty()) {
                node.emplace(units[u].valid ? "annotations" : "errors", std::move(items));
            }
            if (units[u].parent == no_unit) {
                return boost::json::value(std::move(node));
            }
            outputs.keep(u, std::move(node));
        }
        return flag();
    }

private:
    /** The units written so far, in the report's storage, and which of them are kept. */
    class written {
    public:
        written(std::size_t count, const boost::json::storage_ptr& storage,
                std::pmr::memory_resource& scratch)
            : values_(&scratch), kept_(count, 0, &scratch) {
            values_.reserve(count);
            for (std::size_t i = 0; i < count; ++i) {
                values_.emplace_back(storage);
            }
        }

        void keep(std::uint32_t u, boost::json::value v) {
            values_[u] = std::move(v);
            kept_[u] = 1;
        }

        [[nodiscard]] bool kept(std::uint32_t u) const noexcept { return kept_[u] != 0; }

        boost::json::value take(std::uint32_t u) { return std::move(values_[u]); }

    private:
        std::pmr::vector<boost::json::value> values_;
        std::pmr::vector<std::uint8_t> kept_;
    };

    [[nodiscard]] std::pmr::memory_resource& scratch() const noexcept { return *state_.scratch; }

    struct report_events {
        std::span<const error> errors;
        std::span<const std::uint32_t> error_positions;
        std::span<const annotation> annotations{};
        std::span<const std::uint32_t> annotation_positions{};
        std::span<const std::uint32_t> annotation_errors_before{};
    };

    struct applicator_branch {
        std::string_view location;
        boost::json::array items;
        std::optional<std::size_t> slot{};
        std::optional<std::size_t> error{};
        std::optional<std::size_t> annotation{};
        bool failed = false;
    };

    using branches = std::pmr::vector<applicator_branch>;

    /**
     The applicator that called a child is the first token after the parent's evaluation path.
     A conditional's subschema already has the location and verdict of its own keyword.
    */
    [[nodiscard]] static std::string_view applicator_location(const unit& parent,
                                                              const unit& child) {
        if (child.keyword_result || !child.keyword_location.starts_with(parent.keyword_location)) {
            return {};
        }
        const auto suffix = child.keyword_location.substr(parent.keyword_location.size());
        if (!suffix.starts_with('/') || suffix == "/if" || suffix == "/then" || suffix == "/else") {
            return {};
        }
        const auto keyword = suffix.substr(0, suffix.find('/', 1));
        return child.keyword_location.substr(0, parent.keyword_location.size() + keyword.size());
    }

    [[nodiscard]] static applicator_branch* find_branch(branches& groups, std::string_view path) {
        const auto it = std::ranges::find(groups, path, &applicator_branch::location);
        return it == groups.end() ? nullptr : &*it;
    }

    /** Discover the branches before merging so an early error can also belong to its group. */
    [[nodiscard]] branches branches_of(std::uint32_t u, const unit_tree& tree,
                                       const written& outputs) const {
        const auto units = events_.units();
        branches groups(&scratch());
        for (auto c = tree.first_child(u); c != no_item; c = tree.next_sibling(c)) {
            if (outputs.kept(c)) {
                const auto path = applicator_location(units[u], units[c]);
                if (!path.empty() && find_branch(groups, path) == nullptr) {
                    groups.push_back({.location = path, .items = boost::json::array(storage_)});
                }
            }
        }
        return groups;
    }

    /** Places a group at the first result belonging to it. */
    void append_item(boost::json::array& items, applicator_branch* group,
                     boost::json::value value) const {
        if (group == nullptr) {
            items.push_back(std::move(value));
            return;
        }
        if (!group->slot) {
            group->slot = items.size();
            items.emplace_back(nullptr);
        }
        group->items.push_back(std::move(value));
    }

    void append_error(boost::json::array& items, branches& groups, const unit& parent,
                      const error& e) const {
        auto* group = find_branch(groups, e.keyword_location());
        if (group == nullptr &&
            (e.kind() == error_kind::min_contains || e.kind() == error_kind::max_contains)) {
            // A bounds failure belongs with the items evaluated by contains.
            const auto it = std::ranges::find_if(groups, [&](const applicator_branch& branch) {
                return branch.location.substr(parent.keyword_location.size()) == "/contains";
            });
            if (it != groups.end()) {
                group = &*it;
            }
        }
        if (group != nullptr) {
            group->failed = true;
            if (!group->error && e.keyword_location() == group->location &&
                e.instance_location() == parent.instance_location) {
                group->error = group->items.size();
            }
        }
        append_item(items, group, error_leaf(e));
    }

    void append_annotation(boost::json::array& items, branches& groups, const annotation& a) const {
        auto* group = find_branch(groups, a.keyword_location());
        if (group != nullptr && !group->annotation) {
            group->annotation = group->items.size();
        }
        append_item(items, group, annotation_leaf(a));
    }

    [[nodiscard]] boost::json::value branch_object(const unit& parent, applicator_branch& group,
                                                   bool verbose) const {
        const bool valid = verbose && !group.failed;
        const auto local = valid ? group.annotation : group.error;
        const auto child_count = group.items.size() - (local.has_value() ? 1U : 0U);
        if (!verbose && child_count == 1) {
            return std::move(group.items[local && *local == 0 ? 1 : 0]);
        }

        std::pmr::string absolute(parent.absolute_keyword_location, &scratch());
        append_fragment(absolute, group.location.substr(parent.keyword_location.size()));
        boost::json::object node = unit_object({
            .keyword_location = group.location,
            .absolute_keyword_location = absolute,
            .instance_location = parent.instance_location,
            .valid = valid,
        });
        if (local) {
            const auto* key = valid ? "annotation" : "error";
            auto it = group.items.begin() + static_cast<std::ptrdiff_t>(*local);
            node.emplace(key, std::move(it->at(key)));
            group.items.erase(it);
        }
        if (!group.items.empty()) {
            node.emplace(valid ? "annotations" : "errors", std::move(group.items));
        }
        return node;
    }

    /**
     Merges a unit's children, errors and annotations in evaluation order.

     A leaf at a child's index was recorded before that child opened. When both leaves
     share a position, the error comes first if its index is below the annotation's count.
    */
    boost::json::array items_of(std::uint32_t u, const unit_tree& tree, written& outputs,
                                const report_events& leaves, bool verbose) const {
        boost::json::array items(storage_);
        const auto units = events_.units();
        auto groups = branches_of(u, tree, outputs);
        std::uint32_t c = tree.first_child(u);
        std::uint32_t e = tree.first_error(u);
        std::uint32_t a = tree.first_annotation(u);
        while (c != no_item || e != no_item || a != no_item) {
            const auto err = e == no_item ? no_item : leaves.error_positions[e];
            const auto ann = a == no_item ? no_item : leaves.annotation_positions[a];
            const bool error_first =
                err < ann || (err == ann && a != no_item && e < leaves.annotation_errors_before[a]);
            if (error_first && err <= c) {
                append_error(items, groups, units[u], leaves.errors[e]);
                e = tree.next_error(e);
            } else if (ann <= c) {
                append_annotation(items, groups, leaves.annotations[a]);
                a = tree.next_annotation(a);
            } else {
                if (outputs.kept(c)) {
                    auto* group = find_branch(groups, applicator_location(units[u], units[c]));
                    append_item(items, group, outputs.take(c));
                }
                c = tree.next_sibling(c);
            }
        }
        for (auto& group : groups) {
            BOOST_ASSERT(group.slot.has_value());
            items[*group.slot] = branch_object(units[u], group, verbose);
        }
        return items;
    }

    /** A unit's verdict and its three locations. */
    [[nodiscard]] boost::json::object unit_object(const unit& u) const {
        boost::json::object node(storage_);
        node.emplace("valid", u.valid);
        node.emplace("keywordLocation", u.keyword_location);
        node.emplace("absoluteKeywordLocation", u.absolute_keyword_location);
        node.emplace("instanceLocation", u.instance_location);
        return node;
    }

    /** An error as an output unit: its locations and its message. */
    [[nodiscard]] boost::json::value error_leaf(const error& e) const {
        boost::json::object node(storage_);
        node.emplace("valid", false);
        node.emplace("keywordLocation", e.keyword_location());
        node.emplace("absoluteKeywordLocation", e.absolute_keyword_location());
        node.emplace("instanceLocation", e.instance_location());
        boost::json::string message(storage_);
        if (state_.messages) {
            message = std::string_view(message_of(state_, e));
        } else {
            append_message(e, message);
        }
        node.emplace("error", std::move(message));
        return node;
    }

    /** An annotation as an output unit: its locations and its value, copied iteratively. */
    [[nodiscard]] boost::json::value annotation_leaf(const annotation& a) const {
        boost::json::object node(storage_);
        node.emplace("valid", true);
        node.emplace("keywordLocation", a.keyword_location());
        node.emplace("absoluteKeywordLocation", a.absolute_keyword_location());
        node.emplace("instanceLocation", a.instance_location());
        node.emplace("annotation", deep_copy(a.value(), storage_, scratch()));
        return node;
    }

    const outcome_state<Traits>& state_;
    const record& events_;
    boost::json::storage_ptr storage_;
};

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_OUTPUT_RENDER_HPP
