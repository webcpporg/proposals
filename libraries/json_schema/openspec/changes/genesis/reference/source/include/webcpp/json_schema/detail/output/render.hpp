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
#include <webcpp/json_schema/detail/output/record.hpp>
#include <webcpp/json_schema/detail/output/units.hpp>
#include <webcpp/json_schema/errors.hpp>
#include <webcpp/json_schema/output/error.hpp>
#include <webcpp/json_schema/output/messages.hpp>
#include <webcpp/json_schema/traits.hpp>

#include <boost/json/array.hpp>
#include <boost/json/object.hpp>
#include <boost/json/storage_ptr.hpp>
#include <boost/json/string.hpp>
#include <boost/json/value.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <memory_resource>
#include <span>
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
        written outputs(units.size(), storage_, scratch());
        for (std::size_t i = units.size(); i-- > 0;) {
            const auto u = static_cast<std::uint32_t>(i);
            if (!units[u].counts || units[u].valid) {
                continue;
            }
            boost::json::array items =
                items_of(u, tree, outputs, events_.errors(), events_.error_positions(), {}, {});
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
        written outputs(units.size(), storage_, scratch());
        for (std::size_t i = units.size(); i-- > 0;) {
            const auto u = static_cast<std::uint32_t>(i);
            boost::json::array items = items_of(
                u, tree, outputs, events_.recorded_errors(), events_.recorded_error_positions(),
                events_.recorded_annotations(), events_.recorded_annotation_positions());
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

    /**
     The items of `u` in evaluation order: its kept children, its errors and its annotations. An
     item's key is its position among the units times four, plus 0 for an error, 1 for an
     annotation and 2 for a child, so that a child comes after the items recorded before it was
     entered.
    */
    boost::json::array items_of(std::uint32_t u, const unit_tree& tree, written& outputs,
                                std::span<const error> errors,
                                std::span<const std::uint32_t> error_positions,
                                std::span<const annotation> annotations,
                                std::span<const std::uint32_t> annotation_positions) const {
        boost::json::array items(storage_);
        std::uint32_t c = tree.first_child(u);
        std::uint32_t e = errors.empty() ? no_item : tree.first_error(u);
        std::uint32_t a = annotations.empty() ? no_item : tree.first_annotation(u);
        constexpr std::uint64_t last = ~std::uint64_t{0};
        while (c != no_item || e != no_item || a != no_item) {
            const std::uint64_t child = c == no_item ? last : ((std::uint64_t{c} << 2U) | 2U);
            const std::uint64_t err =
                e == no_item ? last : (std::uint64_t{error_positions[e]} << 2U);
            const std::uint64_t ann =
                a == no_item ? last : ((std::uint64_t{annotation_positions[a]} << 2U) | 1U);
            if (err <= ann && err <= child) {
                items.push_back(error_leaf(errors[e]));
                e = tree.next_error(e);
            } else if (ann <= child) {
                items.push_back(annotation_leaf(annotations[a]));
                a = tree.next_annotation(a);
            } else {
                if (outputs.kept(c)) {
                    items.push_back(outputs.take(c));
                }
                c = tree.next_sibling(c);
            }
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
