// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The writer of the emitter: a graph of the IR, planned by @ref reach_plan, written as a JSON value
 in the forms of one dialect.

 The writer keeps its own stack of the nodes still to write, each with the slot of the output
 that is to hold it, so that a graph of any depth is written in the heap and not on the stack.
 A node's object is built whole, its subschemas left as placeholders; once the object is in its
 slot, the slots of those placeholders are found in it and queued.

 @see "The emitter", in the guide.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_EMITTER_WRITER_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_EMITTER_WRITER_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/emitter/forms.hpp>
#include <webcpp/json_schema/detail/emitter/reach.hpp>
#include <webcpp/json_schema/detail/json/deep_copy.hpp>
#include <webcpp/json_schema/detail/json/equal.hpp>
#include <webcpp/json_schema/detail/numbers/compare.hpp>
#include <webcpp/json_schema/detail/numbers/decompose.hpp>
#include <webcpp/json_schema/detail/user_keyword.hpp>
#include <webcpp/json_schema/dialects/dialect.hpp>
#include <webcpp/json_schema/errors.hpp>
#include <webcpp/json_schema/ir/document.hpp>
#include <webcpp/json_schema/ir/ids.hpp>
#include <webcpp/json_schema/ir/keyword.hpp>
#include <webcpp/json_schema/ir/node.hpp>
#include <webcpp/json_schema/numbers/number.hpp>
#include <webcpp/json_schema/traits.hpp>
#include <webcpp/json_schema/vocabulary/vocabulary.hpp>

#include <boost/json/array.hpp>
#include <boost/json/object.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/parse_options.hpp>
#include <boost/json/storage_ptr.hpp>
#include <boost/json/string.hpp>
#include <boost/json/value.hpp>
#include <boost/system/error_code.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory_resource>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace webcpp::json_schema::detail {

/** What the writer is asked: the part of the emit options it reads. */
struct writer_options {
    /** Whether a keyword the target cannot say is left out, and named, and not an error. */
    bool drop = false;

    /** Whether the root says which dialect it is in. */
    bool write_schema = true;

    /** The storage of the output. */
    boost::json::storage_ptr storage;
};

/** The value of a type's name, and the bit of the set it is. */
struct type_spelling {
    /** The bit. */
    std::uint8_t bit = 0;

    /** The name. */
    std::string_view name;
};

/** The seven types, in the order of their bits. */
inline constexpr auto type_names = std::to_array<type_spelling>({
    {.bit = ir::type_set::null, .name = "null"},
    {.bit = ir::type_set::boolean, .name = "boolean"},
    {.bit = ir::type_set::object, .name = "object"},
    {.bit = ir::type_set::array, .name = "array"},
    {.bit = ir::type_set::number, .name = "number"},
    {.bit = ir::type_set::string, .name = "string"},
    {.bit = ir::type_set::integer, .name = "integer"},
});

/**
 The bit of a type's name.

 @param name The name.
 @return The bit, or 0 for a name that is none of the seven.
*/
[[nodiscard]] constexpr std::uint8_t type_bit(std::string_view name) noexcept {
    for (const type_spelling& t : type_names) {
        if (t.name == name) {
            return t.bit;
        }
    }
    return 0;
}

/**
 The set of types a `type` value names.

 @param v The value.
 @return The bits, or nothing when it is neither a name nor an array of names of types.
*/
[[nodiscard]] inline std::optional<std::uint8_t> type_bits(const boost::json::value& v) noexcept {
    if (const auto* s = v.if_string()) {
        const std::uint8_t bit = type_bit(*s);
        return bit == 0 ? std::nullopt : std::optional(bit);
    }
    const auto* a = v.if_array();
    if (a == nullptr) {
        return std::nullopt;
    }
    std::uint8_t bits = 0;
    for (const boost::json::value& item : *a) {
        const auto* name = item.if_string();
        const std::uint8_t bit = name == nullptr ? 0 : type_bit(*name);
        if (bit == 0) {
            return std::nullopt;
        }
        bits = static_cast<std::uint8_t>(bits | bit);
    }
    return bits;
}

/**
 The writer of one graph.

 @tparam Traits The document's traits.
*/
template <traits Traits>
class writer {
public:
    /** The document written. */
    using document = ir::basic_document<Traits>;

    /**
     A writer of the graph `plan` describes.

     @param doc The document, which the writer does not outlive.
     @param plan The analysis of the graph, the same document's.
     @param target The forms of the dialect written, the plan's.
     @param options What is asked.
     @param vocabularies The user vocabularies the document was loaded with, or none.
     @param scratch The resource every table of the writer allocates through.
     @throws std::bad_alloc When `scratch` throws it; without exceptions, the program ends.
    */
    writer(const document& doc, const reach_plan<Traits>& plan, const forms& target,
           const writer_options& options, std::span<const basic_vocabulary<Traits>> vocabularies,
           std::pmr::memory_resource& scratch)
        : doc_(doc),
          plan_(plan),
          forms_(target),
          options_(options),
          vocabularies_(vocabularies),
          storage_(options.storage),
          scratch_(&scratch),
          placed_(doc.size(), 0, &scratch),
          anchors_(&scratch),
          stack_(&scratch),
          children_(&scratch),
          names_(&scratch),
          component_tasks_(&scratch),
          components_(options.storage),
          obj_(options.storage),
          dropped_(options.storage) {
        index_anchors();
    }

    /**
     Writes the graph.

     @return The schema, or `errc::unrepresentable` at the node and the keyword the target
     cannot say, when nothing may be dropped; or `errc::unknown_vocabulary` at a user keyword
     that the vocabularies, when there are some, do not have.
     @throws std::bad_alloc When an allocator throws it; without exceptions, the program ends.
    */
    [[nodiscard]] result<boost::json::value> run() {
        boost::json::value out(storage_);
        const ir::node_id root = plan_.root();
        placed_[static_cast<std::size_t>(root)] = 1;
        if (forms_.boolean_schemas() && bare_boolean(root)) {
            return boolean_value(doc_.at(root).kind == ir::node_kind::always_valid);
        }
        stack_.push_back({.slot = &out, .node = root});
        while (!stack_.empty()) {
            const task t = stack_.back();
            stack_.pop_back();
            if (const auto r = write(t); !r) {
                return r.error();
            }
        }
        if (!root_component_.empty()) {
            components_.find(root_component_)->value() = std::move(out);
            return reference_value(root);
        }
        return out;
    }

    /**
     The components of an OpenAPI 3.0 target, once the graph is written; empty for the others.

     @return The components, which the writer gives up.
    */
    [[nodiscard]] boost::json::object take_components() noexcept { return std::move(components_); }

private:
    // Where a node is to be written, and which node.
    struct task {
        boost::json::value* slot = nullptr;
        ir::node_id node{};
    };

    // A subschema of the object being built, to find again once the object is in its slot.
    struct child {
        std::string_view key;
        token_form form = token_form::none;
        std::string_view member;
        std::uint32_t index = 0;
        ir::node_id node{};
    };

    [[nodiscard]] static child child_of(std::string_view key, ir::node_id node) noexcept {
        return {
            .key = key,
            .form = token_form::none,
            .member = {},
            .index = 0,
            .node = node,
        };
    }

    [[nodiscard]] static child element_of(std::string_view key, std::uint32_t index,
                                          ir::node_id node) noexcept {
        return {
            .key = key,
            .form = token_form::element,
            .member = {},
            .index = index,
            .node = node,
        };
    }

    [[nodiscard]] static child member_of(std::string_view key, std::string_view member,
                                         ir::node_id node) noexcept {
        return {
            .key = key,
            .form = token_form::member,
            .member = member,
            .index = 0,
            .node = node,
        };
    }

    // A component to write: its name among the components, and the node.
    struct component {
        std::string_view name;
        ir::node_id node{};
    };

    // The edge a subschema is written for: whether it is an entry of `$defs`, and its name, and
    // whether a boolean may stand there though the target has no boolean schemas.
    struct arrival {
        bool in_defs = false;
        ir::string_id member{};
        bool boolean_too = false;
    };

    void index_anchors() {
        const std::span<const ir::anchor> all = doc_.anchors();
        anchors_.resize(all.size());
        for (std::size_t i = 0; i < all.size(); ++i) {
            anchors_[i] = static_cast<std::uint32_t>(i);
        }
        // By node, then in the document's order. Not `stable_sort`: its buffer comes from the
        // global operator new, outside the scratch.
        std::ranges::sort(anchors_, {},
                          [&all](std::uint32_t i) { return std::pair(all[i].target, i); });
    }

    [[nodiscard]] bool is_boolean(ir::node_id n) const noexcept {
        return doc_.at(n).kind != ir::node_kind::object;
    }

    [[nodiscard]] auto anchors_of(ir::node_id n) const {
        const std::span<const ir::anchor> all = doc_.anchors();
        return std::ranges::equal_range(anchors_, n, {},
                                        [&all](std::uint32_t i) { return all[i].target; });
    }

    // A boolean schema that needs no object to hold its metadata, keywords or definitions.
    [[nodiscard]] bool bare_boolean(ir::node_id n) const {
        return is_boolean(n) && doc_.keywords(n).empty() && plan_.declared_uri(n).empty() &&
               anchors_of(n).empty() && plan_.of(n).first_definition == ir::no_node &&
               (n != plan_.root() || plan_.embedded().empty());
    }

    [[nodiscard]] std::string_view name_of(const ir::keyword& kw) const {
        const std::string_view canonical = forms_.name(kw.kind, beside_prefix_items_);
        return canonical.empty() ? doc_.string(kw.name) : canonical;
    }

    // The name of a keyword as the schema it was read from spells it, which a refusal names.
    [[nodiscard]] std::string_view source_name(const ir::keyword& kw) const {
        if (const auto* ref = std::get_if<ir::dynamic_reference>(&kw.data)) {
            return ref->form == ir::dynamic_form::recursive ? "$recursiveRef" : "$dynamicRef";
        }
        const std::string_view canonical = keyword_name(kw.kind);
        return canonical.empty() ? doc_.string(kw.name) : canonical;
    }

    // `true` or `false`, or the schemas that say the same where the target has no boolean.
    [[nodiscard]] boost::json::value boolean_value(bool valid, bool boolean_too = false) const {
        if (boolean_too || forms_.boolean_schemas()) {
            boost::json::value literal(valid, storage_);
            return literal;
        }
        boost::json::object schema(storage_);
        if (!valid) {
            schema.emplace("not", boost::json::object(storage_));
        }
        return schema;
    }

    // The URI fragment, or the URI and fragment, that refers to `target` from the current node.
    [[nodiscard]] std::pmr::string address(ir::node_id target) const {
        std::pmr::string within(scratch_);
        plan_.write_pointer(target, false, true, within);
        std::pmr::string out(scratch_);
        if (forms_.components()) {
            out += '#';
            out += within;
            return out;
        }
        const ir::resource_id there = doc_.at(target).resource;
        if (there != doc_.at(node_).resource) {
            out += doc_.string(doc_.resources()[static_cast<std::size_t>(there)].uri);
        }
        if (there == doc_.at(node_).resource || !within.empty()) {
            out += '#';
            out += within;
        }
        return out;
    }

    [[nodiscard]] boost::json::value reference_value(ir::node_id target) const {
        boost::json::value v(storage_);
        v.emplace_object().emplace("$ref", boost::json::string(address(target), storage_));
        return v;
    }

    // The value of a subschema at one edge: whole when that edge is where it is written, else
    // the reference to where it is. `task` tells the caller the value is yet to be written.
    [[nodiscard]] boost::json::value child_value(ir::node_id target, const arrival& edge,
                                                 bool& task) {
        task = false;
        const node_plan& p = plan_.of(target);
        const bool home = p.defs_owner == ir::no_node ||
                          (edge.in_defs && p.defs_owner == node_ && p.defs_name == edge.member);
        if (p.extracted || !home) {
            return reference_value(target);
        }
        if (bare_boolean(target)) {
            return boolean_value(doc_.at(target).kind == ir::node_kind::always_valid,
                                 edge.boolean_too);
        }
        unsigned char& placed = placed_[static_cast<std::size_t>(target)];
        if (placed != 0) {
            return reference_value(target);
        }
        placed = 1;
        task = true;
        return boost::json::value(storage_);
    }

    [[nodiscard]] boost::json::value copy(const boost::json::value& v) const {
        return deep_copy(v, storage_, *scratch_);
    }

    static constexpr std::string_view drop_report_name = "x-webcpp-dropped";

    void write_raw_value(std::string_view name, const boost::json::value& value) {
        // Reserve the key's position. Its original value may be superseded by a new report.
        if (options_.drop && name == drop_report_name) {
            if (obj_.emplace(name, boost::json::value(storage_)).second) {
                source_drop_report_ = &value;
            }
            return;
        }
        obj_.emplace(name, copy(value));
    }

    void write_drop_report() {
        if (source_drop_report_ == nullptr) {
            if (!dropped_.empty()) {
                obj_.emplace(drop_report_name, std::move(dropped_));
            }
            return;
        }
        boost::json::value& report = obj_.find(drop_report_name)->value();
        if (dropped_.empty()) {
            report = copy(*source_drop_report_);
            return;
        }
        const auto* previous = source_drop_report_->if_array();
        if (previous == nullptr ||
            !std::ranges::all_of(*previous, &boost::json::value::is_string)) {
            dropped_.emplace_back(boost::json::string(drop_report_name, storage_));
            report = std::move(dropped_);
            return;
        }
        auto& names = report.emplace_array();
        names.reserve(previous->size() + dropped_.size());
        for (const boost::json::value& name : *previous) {
            names.push_back(copy(name));
        }
        for (boost::json::value& name : dropped_) {
            names.push_back(std::move(name));
        }
    }

    // The keyword the target cannot say: an error, or a name in `x-webcpp-dropped`.
    [[nodiscard]] result<void> refuse(std::string_view what) {
        if (options_.drop) {
            dropped_.emplace_back(boost::json::string(what, storage_));
            return {};
        }
        return fault_at_node(errc::unrepresentable, what);
    }

    // The refusal `code` of the current node's keyword `what`.
    [[nodiscard]] diagnostic fault_at_node(errc code, std::string_view what) const {
        std::pmr::string where(scratch_);
        plan_.write_pointer(node_, true, false, where);
        return make_diagnostic(code, where, what);
    }

    // One node: its object, then the slots of the subschemas it holds.
    [[nodiscard]] result<void> write(const task& t) {
        node_ = t.node;
        if (forms_.boolean_schemas() && bare_boolean(node_)) {
            *t.slot = boolean_value(doc_.at(node_).kind == ir::node_kind::always_valid);
            return {};
        }
        obj_ = boost::json::object(storage_);
        dropped_ = boost::json::array(storage_);
        source_drop_report_ = nullptr;
        children_.clear();
        defs_written_ = false;
        dependencies_written_ = false;
        const std::span<const ir::keyword> keywords = doc_.keywords(node_);
        beside_prefix_items_ = doc_.find(node_, ir::keyword_kind::prefix_items) != nullptr;
        const bool nonempty_enum = forms_.old_draft() || forms_.components();
        const auto* enumeration =
            nonempty_enum ? doc_.find(node_, ir::keyword_kind::enum_) : nullptr;
        empty_enum_as_false_ =
            enumeration != nullptr && std::get<ir::constants>(enumeration->data).values.count == 0;
        obj_.reserve(keywords.size() + 6);
        if (auto r = write_preamble(); !r) {
            return r;
        }
        if (is_boolean(node_)) {
            const bool valid = doc_.at(node_).kind == ir::node_kind::always_valid;
            // Keep the literal when an object is needed for the identifier or anchor.
            if (forms_.boolean_schemas() && doc_.find(node_, ir::keyword_kind::all_of) == nullptr) {
                boost::json::array clause(storage_);
                clause.emplace_back(valid);
                obj_.emplace("allOf", std::move(clause));
            } else if (!valid) {
                obj_.emplace("not", boost::json::object(storage_));
            }
        }
        for (const ir::keyword& kw : keywords) {
            if (auto r = write_keyword(kw); !r) {
                return r;
            }
        }
        if (forms_.components()) {
            const auto* type = obj_.if_contains("type");
            if (type != nullptr && type->get_string() == "array") {
                obj_.emplace("items", boost::json::object(storage_));
            }
        }
        if (auto r = write_empty_enum(); !r) {
            return r;
        }
        if (auto r = write_defs(); !r) {
            return r;
        }
        if (auto r = write_users_members(); !r) {
            return r;
        }
        write_drop_report();
        *t.slot = std::move(obj_);
        queue_children(*t.slot);
        queue_components();
        return {};
    }

    // The nodes written under the components, whose slots are found once all are in place.
    void queue_components() {
        for (const component& c : component_tasks_) {
            stack_.push_back({.slot = &components_.find(c.name)->value(), .node = c.node});
        }
        component_tasks_.clear();
    }

    void queue_children(boost::json::value& slot) {
        boost::json::object& obj = slot.get_object();
        for (const child& c : children_) {
            boost::json::value* v = &obj.find(c.key)->value();
            if (c.form == token_form::member) {
                v = &v->get_object().find(c.member)->value();
            } else if (c.form == token_form::element) {
                v = &v->get_array()[c.index];
            }
            stack_.push_back({.slot = v, .node = c.node});
        }
    }

    [[nodiscard]] result<void> write_preamble() {
        const std::string_view schema_uri = uri_of(forms_.target());
        if (node_ == plan_.root() && options_.write_schema && !schema_uri.empty()) {
            obj_.emplace("$schema", boost::json::string(schema_uri, storage_));
        }
        if (const std::string_view id = plan_.declared_uri(node_); !id.empty()) {
            if (auto r = write_id(id); !r) {
                return r;
            }
        }
        return write_anchors();
    }

    // The resource's URI: under `id` or `$id`; OpenAPI 3.0 has none, and a resource embedded as
    // a component loses it quietly, as does a root written in OpenAPI 3.0, whose URI is that of the
    // options it was loaded with.
    [[nodiscard]] result<void> write_id(std::string_view id) {
        const std::string_view key = forms_.id_name();
        if (key.empty()) {
            const auto resource = static_cast<std::size_t>(doc_.at(node_).resource);
            const bool given = doc_.resources()[resource].source_dialect == dialect::openapi3_0;
            return given || plan_.of(node_).resource_number != no_number ? result<void>()
                                                                         : refuse("$id");
        }
        obj_.emplace(key, boost::json::string(id, storage_));
        return {};
    }

    // The name of an anchor in its slot, once; a second, or one with no name, is refused.
    [[nodiscard]] result<void> note_anchor(std::optional<std::string_view>& slot,
                                           std::string_view name, std::string_view keyword,
                                           bool may_be_empty = false) {
        if (slot || (name.empty() && !may_be_empty)) {
            return refuse(keyword);
        }
        slot = name;
        return {};
    }

    // `$anchor`, then `$dynamicAnchor`: a node can say each once. A `$dynamicAnchor` is also
    // an anchor of its own name, which the document holds twice and the output says once.
    [[nodiscard]] result<void> write_anchors() {
        const std::span<const ir::anchor> all = doc_.anchors();
        const auto [first, last] = anchors_of(node_);
        std::optional<std::string_view> dynamic;
        std::optional<std::string_view> plain;
        for (const bool want_dynamic : {true, false}) {
            for (auto it = first; it != last; ++it) {
                const ir::anchor& a = all[*it];
                const std::string_view name = doc_.string(a.name);
                if (a.dynamic != want_dynamic || (!want_dynamic && dynamic == name)) {
                    continue;
                }
                const auto r = want_dynamic
                                   ? note_anchor(dynamic, name, "$dynamicAnchor", forms_.is_2019())
                                   : note_anchor(plain, name, "$anchor");
                if (!r) {
                    return r;
                }
            }
        }
        if (plain) {
            if (auto r = write_plain_anchor(*plain); !r) {
                return r;
            }
        }
        return dynamic ? write_dynamic_anchor(*dynamic) : result<void>();
    }

    // A plain anchor: `$anchor`, or in the drafts before 2019-09 a fragment as the node's id.
    [[nodiscard]] result<void> write_plain_anchor(std::string_view name) {
        if (!forms_.names_anchor(name)) {
            return refuse("$anchor");
        }
        if (forms_.has_anchor()) {
            obj_.emplace("$anchor", boost::json::string(name, storage_));
            return {};
        }
        const std::string_view key = forms_.id_name();
        if (key.empty() || obj_.contains(key)) {
            return refuse("$anchor");
        }
        std::pmr::string fragment(scratch_);
        fragment += '#';
        fragment += name;
        obj_.emplace(key, boost::json::string(fragment, storage_));
        return {};
    }

    // A dynamic anchor: `$dynamicAnchor` in 2020-12, 2019-09's `$recursiveAnchor` for the one
    // with no name, which says it only at the root of a resource, and nothing in a dialect before
    // them.
    [[nodiscard]] result<void> write_dynamic_anchor(std::string_view name) {
        if (forms_.is_2020()) {
            obj_.emplace("$dynamicAnchor", boost::json::string(name, storage_));
            return {};
        }
        if (forms_.is_2019() && name.empty()) {
            if (!plan_.is_pinned(node_)) {
                return refuse("$recursiveAnchor");
            }
            obj_.emplace("$recursiveAnchor", true);
            return {};
        }
        return refuse("$dynamicAnchor");
    }

    [[nodiscard]] result<void> write_keyword(const ir::keyword& kw) {
        if (kw.kind == ir::keyword_kind::defs) {
            return write_defs();
        }
        if (!plan_.supports(node_, kw.kind)) {
            return refuse(source_name(kw));
        }
        return std::visit([&](const auto& payload) { return write_payload(kw, payload); }, kw.data);
    }

    [[nodiscard]] static result<void> write_payload([[maybe_unused]] const ir::keyword& kw,
                                                    [[maybe_unused]] std::monostate payload) {
        return {};
    }

    [[nodiscard]] result<void> write_payload(const ir::keyword& kw, const ir::subschema& s) {
        add_single(name_of(kw), s.schema);
        return {};
    }

    // Whether the items `contains` matches are evaluated is the dialect's to say, 2020-12's alone.
    [[nodiscard]] result<void> write_payload(const ir::keyword& kw, const ir::contains_payload& c) {
        if (plan_.tells_evaluated_items() && forms_.supports(ir::keyword_kind::unevaluated_items) &&
            c.annotates_items != forms_.is_2020()) {
            return refuse(source_name(kw));
        }
        add_single(name_of(kw), c.schema);
        return {};
    }

    void add_single(std::string_view key, ir::node_id target) {
        bool task = false;
        boost::json::value v = child_value(target, {.boolean_too = forms_.boolean_in(key)}, task);
        obj_.emplace(key, std::move(v));
        if (task) {
            children_.push_back(child_of(key, target));
        }
    }

    [[nodiscard]] result<void> write_payload(const ir::keyword& kw, const ir::subschema_list& l) {
        if (plan_.of(node_).wraps_ref && kw.kind == ir::keyword_kind::all_of) {
            const ir::keyword* ref = doc_.find(node_, ir::keyword_kind::ref);
            return &kw < ref ? write_all_of(ref, &kw) : result<void>();
        }
        const std::string_view key = name_of(kw);
        boost::json::array items(storage_);
        add_elements(items, key, kw.kind, doc_.nodes(l.nodes));
        obj_.emplace(key, std::move(items));
        return {};
    }

    void add_elements(boost::json::array& items, std::string_view key, ir::keyword_kind kind,
                      std::span<const ir::node_id> nodes) {
        items.reserve(items.size() + nodes.size());
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            bool task = false;
            items.push_back(child_value(nodes[i], {}, task));
            if (task) {
                const auto index = plan_.output_index(node_, kind, static_cast<std::uint32_t>(i));
                children_.push_back(element_of(key, index, nodes[i]));
            }
        }
    }

    [[nodiscard]] result<void> write_payload(const ir::keyword& kw, const ir::named_subschemas& m) {
        if (forms_.merged_dependencies() && kw.kind == ir::keyword_kind::dependent_schemas) {
            return write_dependencies();
        }
        const std::string_view key = name_of(kw);
        boost::json::object members(storage_);
        for (const ir::named_subschema& e : doc_.entries(m.entries)) {
            add_member(members, key, e, false);
        }
        obj_.emplace(key, std::move(members));
        return {};
    }

    void add_member(boost::json::object& into, std::string_view key, const ir::named_subschema& e,
                    bool in_defs) {
        const std::string_view name = doc_.string(e.name);
        if (into.contains(name)) {
            return;
        }
        bool task = false;
        boost::json::value v = child_value(e.schema, {.in_defs = in_defs, .member = e.name}, task);
        into.emplace(name, std::move(v));
        if (task) {
            children_.push_back(member_of(key, name, e.schema));
        }
    }

    // The definitions: the entries of every `defs` keyword the node has, then the nodes extracted
    // into it, then, at the output's root, the resources embedded. OpenAPI 3.0 has them as the
    // components, which the root alone has, and which no keyword of the tree holds.
    [[nodiscard]] result<void> write_defs() {
        if (defs_written_) {
            return {};
        }
        defs_written_ = true;
        const bool components = forms_.components();
        if (components && node_ != plan_.root()) {
            return {};
        }
        const std::string_view key = forms_.defs_name();
        boost::json::object local(storage_);
        boost::json::object& defs = components ? components_ : local;
        for (const ir::keyword& kw : doc_.keywords(node_)) {
            const auto* m = std::get_if<ir::named_subschemas>(&kw.data);
            if (kw.kind != ir::keyword_kind::defs || m == nullptr) {
                continue;
            }
            for (const ir::named_subschema& e : doc_.entries(m->entries)) {
                add_entry(defs, key, e);
            }
        }
        for (ir::node_id n = plan_.of(node_).first_definition; n != ir::no_node;
             n = plan_.of(n).next_definition) {
            const node_plan& p = plan_.of(n);
            const std::string_view name = p.named
                                              ? doc_.string(p.component)
                                              : definition_name(schema_definition_prefix, p.number);
            if (auto r = add_definition(defs, key, name, n); !r) {
                return r;
            }
        }
        if (node_ == plan_.root()) {
            for (const ir::node_id n : plan_.embedded()) {
                const std::string_view name =
                    definition_name(resource_definition_prefix, plan_.of(n).resource_number);
                if (auto r = add_definition(defs, key, name, n); !r) {
                    return r;
                }
            }
        }
        if (!components && !local.empty()) {
            obj_.emplace(key, std::move(local));
        }
        return {};
    }

    // An entry of a `defs` keyword, into the definitions or the components.
    void add_entry(boost::json::object& defs, std::string_view key, const ir::named_subschema& e) {
        if (!forms_.components()) {
            add_member(defs, key, e, true);
            return;
        }
        const auto number = plan_.component_number(e.name);
        const std::string_view name = number == no_number
                                          ? doc_.string(e.name)
                                          : definition_name(schema_definition_prefix, number);
        if (defs.contains(name)) {
            return;
        }
        bool task = false;
        defs.emplace(name, child_value(e.schema, {.in_defs = true, .member = e.name}, task));
        if (task) {
            component_tasks_.push_back({.name = name, .node = e.schema});
        }
    }

    [[nodiscard]] std::string_view definition_name(std::string_view prefix, std::uint32_t number) {
        std::pmr::string& name = names_.emplace_back();
        append_definition_name(name, prefix, number);
        return name;
    }

    [[nodiscard]] result<void> add_definition(boost::json::object& defs, std::string_view key,
                                              std::string_view name, ir::node_id target) {
        if (!defs.emplace(name, boost::json::value(storage_)).second) {
            std::pmr::string where(scratch_);
            plan_.write_pointer(target, true, false, where);
            return make_diagnostic(errc::unrepresentable, where, name);
        }
        placed_[static_cast<std::size_t>(target)] = 1;
        if (forms_.components()) {
            if (target == plan_.root()) {
                // The writer fills the root's temporary slot before moving it here.
                root_component_ = name;
            } else {
                component_tasks_.push_back({.name = name, .node = target});
            }
        } else {
            children_.push_back(member_of(key, name, target));
        }
        return {};
    }

    [[nodiscard]] result<void> write_payload(const ir::keyword& kw, const ir::reference& r) {
        if (r.target == ir::no_node) {
            return refuse(source_name(kw));
        }
        if (plan_.of(node_).wraps_ref || (forms_.components() && !dropped_.empty())) {
            const ir::keyword* all_of = doc_.find(node_, ir::keyword_kind::all_of);
            return all_of == nullptr || &kw < all_of ? write_all_of(&kw, all_of) : result<void>();
        }
        obj_.emplace(name_of(kw), boost::json::string(address(r.target), storage_));
        return {};
    }

    // The `allOf` that a `$ref` and the node's own `allOf` become where the target ignores what
    // is beside a `$ref`: the reference first, then the schemas the node had. The keyword that
    // comes first in the node writes it, and the other is left out.
    [[nodiscard]] result<void> write_all_of(const ir::keyword* ref, const ir::keyword* all_of) {
        const auto* target = std::get_if<ir::reference>(&ref->data);
        boost::json::array items(storage_);
        items.push_back(reference_value(target->target));
        if (all_of != nullptr) {
            add_elements(items, "allOf", ir::keyword_kind::all_of,
                         doc_.nodes(std::get<ir::subschema_list>(all_of->data).nodes));
        }
        obj_.emplace("allOf", std::move(items));
        return {};
    }

    // The anchor `name` of `target`: `#name` from the current node's resource, the URI of the
    // target's resource first from any other.
    [[nodiscard]] std::pmr::string named_address(ir::node_id target, std::string_view name) const {
        std::pmr::string out(scratch_);
        const ir::resource_id there = doc_.at(target).resource;
        if (there != doc_.at(node_).resource) {
            out += doc_.string(doc_.resources()[static_cast<std::size_t>(there)].uri);
        }
        out += '#';
        out += name;
        return out;
    }

    // `$dynamicRef` is written from where its initial target now is: a JSON Pointer as a `$ref`
    // writes one, a name as the same name, which keeps the lookup in the dynamic scope. 2019-09's
    // `$recursiveRef` is written as a `$ref`, and is looked up only where that is a resource's
    // root.
    [[nodiscard]] result<void> write_payload([[maybe_unused]] const ir::keyword& kw,
                                             const ir::dynamic_reference& r) {
        const bool recursive = r.form == ir::dynamic_form::recursive;
        const std::string_view name = recursive ? "$recursiveRef" : "$dynamicRef";
        if (recursive ? !forms_.is_2019() : !forms_.is_2020()) {
            return refuse(name);
        }
        if (recursive && r.bookended && !plan_.is_pinned(r.initial_target)) {
            return refuse(name);
        }
        const std::string_view anchor = doc_.string(r.anchor);
        const std::pmr::string uri =
            anchor.empty() ? address(r.initial_target) : named_address(r.initial_target, anchor);
        obj_.emplace(name, boost::json::string(uri, storage_));
        return {};
    }

    [[nodiscard]] boost::json::value types_value(const ir::keyword& kw, ir::type_set set) const {
        if (kw.source != ir::no_value) {
            const boost::json::value& written = doc_.value(kw.source);
            if (type_bits(written) == set.bits) {
                return copy(written);
            }
        }
        const std::uint8_t bits = set.bits;
        if (std::popcount(static_cast<unsigned>(bits)) == 1) {
            for (const type_spelling& t : type_names) {
                if (t.bit == bits) {
                    return boost::json::string(t.name, storage_);
                }
            }
        }
        boost::json::array names(storage_);
        for (const type_spelling& t : type_names) {
            if ((bits & t.bit) != 0) {
                names.emplace_back(boost::json::string(t.name, storage_));
            }
        }
        return names;
    }

    // Draft 4's `integer` is not a number with no fraction, and no other dialect has that one.
    [[nodiscard]] static bool integer_meant_as_written(const forms& target, const ir::types& t) {
        const bool has_integer = (t.set.bits & ir::type_set::integer) != 0;
        return !has_integer || t.integer_by_value != (target.target() == dialect::draft4);
    }

    [[nodiscard]] result<void> write_payload(const ir::keyword& kw, const ir::types& t) {
        if (!integer_meant_as_written(forms_, t)) {
            return refuse(source_name(kw));
        }
        if (forms_.components()) {
            return write_openapi_type(kw, t.set);
        }
        obj_.emplace(name_of(kw), types_value(kw, t.set));
        return {};
    }

    // OpenAPI 3.0 has one type, and `nullable`: several types are an `anyOf` of single ones, and
    // a type that is only null, or several and null, has no form.
    [[nodiscard]] result<void> write_openapi_type(const ir::keyword& kw, ir::type_set set) {
        const bool nullable = (set.bits & ir::type_set::null) != 0;
        const auto others =
            static_cast<std::uint8_t>(nullable ? set.bits - ir::type_set::null : set.bits);
        const int count = std::popcount(static_cast<unsigned>(others));
        if (set.bits > ir::type_set::all().bits || count == 0 || (count > 1 && nullable) ||
            (count > 1 && doc_.find(node_, ir::keyword_kind::any_of) != nullptr)) {
            return refuse(source_name(kw));
        }
        if (count == 1) {
            const auto& type = *std::ranges::find(type_names, others, &type_spelling::bit);
            obj_.emplace("type", boost::json::string(type.name, storage_));
            if (nullable) {
                obj_.emplace("nullable", true);
            }
            return {};
        }
        boost::json::array options(storage_);
        for (const type_spelling& t : type_names) {
            if ((others & t.bit) != 0) {
                boost::json::object single(storage_);
                single.emplace("type", boost::json::string(t.name, storage_));
                if (t.bit == ir::type_set::array) {
                    single.emplace("items", boost::json::object(storage_));
                }
                options.push_back(std::move(single));
            }
        }
        obj_.emplace("anyOf", std::move(options));
        return {};
    }

    // `const`, where the dialect has none, is an `enum` of the one value.
    [[nodiscard]] result<void> write_const_as_enum(const ir::keyword& kw, const ir::constant& c) {
        if (!empty_enum_as_false_ && doc_.find(node_, ir::keyword_kind::enum_) != nullptr) {
            return refuse(source_name(kw));
        }
        boost::json::array one(storage_);
        one.push_back(copy(doc_.value(c.value)));
        obj_.emplace("enum", std::move(one));
        return {};
    }

    // A keyword nothing read in the dialect it was written in: an extension of OpenAPI 3.0 must be
    // named `x-`, one the target would read as its own (a vocabulary switched off in the source)
    // has no form. JSON Schema targets can copy ignored keywords from their own dialect.
    [[nodiscard]] result<void> write_unrecognized(const ir::keyword& kw, const ir::constant& c) {
        const std::string_view name = doc_.string(kw.name);
        if (kw.kind == ir::keyword_kind::ignored) {
            if (!stays_ignored(name, doc_.value(c.value))) {
                return {};
            }
        } else if (!forms_.allows_raw(name) || forms_.reserves(name)) {
            return refuse(name);
        }
        write_raw_value(name, doc_.value(c.value));
        return {};
    }

    // Whether the target reads the member `name` of the node, whose value is `value`, and which the
    // dialect it was written in did not, as nothing again: beside a `$ref` that hides it, or as a
    // name that means nothing, or nothing there. The definitions the output writes take their name.
    [[nodiscard]] bool stays_ignored(std::string_view name, const boost::json::value& value) const {
        const ir::resource& res =
            doc_.resources()[static_cast<std::size_t>(doc_.at(node_).resource)];
        if (forms_.components() || res.source_dialect != forms_.target()) {
            return false;
        }
        const node_plan& plan = plan_.of(node_);
        if (forms_.ref_hides_siblings() && !plan.wraps_ref &&
            doc_.find(node_, ir::keyword_kind::ref) != nullptr) {
            return name != forms_.defs_name() || !plan_.has_definitions(node_);
        }
        const auto* members = value.if_object();
        return !forms_.reserves(name) || (name == "additionalItems" && !beside_prefix_items_) ||
               (name == "dependencies" && members != nullptr && members->empty()) ||
               is_inert_flag(name, value);
    }

    // Whether the member `name` is a flag of draft 4 that says nothing: `false`, or `true` without
    // the bound it is about. One that says something is written with its bound.
    [[nodiscard]] bool is_inert_flag(std::string_view name, const boost::json::value& value) const {
        using k = ir::keyword_kind;
        const bool maximum = name == "exclusiveMaximum";
        if (forms_.numeric_exclusive() || !(maximum || name == "exclusiveMinimum") ||
            !value.is_bool() ||
            doc_.find(node_, maximum ? k::exclusive_maximum : k::exclusive_minimum) != nullptr) {
            return false;
        }
        return !value.get_bool() || doc_.find(node_, maximum ? k::maximum : k::minimum) == nullptr;
    }

    [[nodiscard]] result<void> write_payload(const ir::keyword& kw, const ir::constant& c) {
        if (kw.kind == ir::keyword_kind::const_ && !forms_.has_const()) {
            return write_const_as_enum(kw, c);
        }
        if (kw.kind == ir::keyword_kind::unknown || kw.kind == ir::keyword_kind::ignored) {
            return write_unrecognized(kw, c);
        }
        obj_.emplace(name_of(kw), copy(doc_.value(c.value)));
        return {};
    }

    [[nodiscard]] result<void> write_payload(const ir::keyword& kw, const ir::constants& c) {
        if (empty_enum_as_false_) {
            return {};
        }
        boost::json::array items(storage_);
        for (const ir::value_id v : doc_.values(c.values)) {
            const boost::json::value& value = doc_.value(v);
            if (forms_.old_draft() &&
                std::ranges::any_of(items, [&](const boost::json::value& old) {
                    return equal(old, value, *scratch_);
                })) {
                continue;
            }
            items.push_back(copy(value));
        }
        obj_.emplace(name_of(kw), std::move(items));
        return {};
    }

    // Append the failing clause after the children whose positions the reach plan recorded.
    [[nodiscard]] result<void> write_empty_enum() {
        if (!empty_enum_as_false_) {
            return {};
        }
        boost::json::value& all_of =
            obj_.emplace("allOf", boost::json::array(storage_)).first->value();
        if (!all_of.is_array()) {
            return refuse("enum");
        }
        all_of.get_array().push_back(boolean_value(false));
        return {};
    }

    // A number as JSON writes it: an integer as it is, anything else only when the double of its
    // shortest text is the number itself.
    [[nodiscard]] std::optional<boost::json::value> number_value(
        const ir::number<typename Traits::number_type>& n) const {
        if (const auto* i = std::get_if<0>(&n)) {
            return boost::json::value(*i, storage_);
        }
        if (const auto* u = std::get_if<1>(&n)) {
            return boost::json::value(*u, storage_);
        }
        const auto& number = std::get<2>(n);
        std::array<char, 128> text{};
        const std::size_t length =
            number_traits<typename Traits::number_type>::to_chars(text, number);
        if (length == 0) {
            return std::nullopt;
        }
        // Precisely: the default reading may be a unit off the nearest double, and a text that
        // prints as another number than the schema's is not the schema's.
        boost::json::parse_options precise;
        precise.numbers = boost::json::number_precision::precise;
        boost::system::error_code ec;
        boost::json::value parsed =
            boost::json::parse(std::string_view(text.data(), length), ec, storage_, precise);
        const std::optional<decomposed> back = ec ? std::nullopt : decompose_value(parsed);
        if (!back || compare(decompose(n), *back) != 0) {
            return std::nullopt;
        }
        return parsed;
    }

    [[nodiscard]] result<void> write_payload(const ir::keyword& kw, const ir::bound& b) {
        std::optional<boost::json::value> v = number_value(doc_.number(b.value));
        if (!v) {
            return refuse(source_name(kw));
        }
        const bool maximum = kw.kind == ir::keyword_kind::exclusive_maximum;
        if (forms_.numeric_exclusive() ||
            (!maximum && kw.kind != ir::keyword_kind::exclusive_minimum)) {
            obj_.emplace(name_of(kw), std::move(*v));
            return {};
        }
        // Draft 4's flag: the bound is the keyword's own, and the flag says it is not reached.
        const ir::keyword_kind inclusive =
            maximum ? ir::keyword_kind::maximum : ir::keyword_kind::minimum;
        if (doc_.find(node_, inclusive) != nullptr) {
            return refuse(source_name(kw));
        }
        obj_.emplace(keyword_name(inclusive), std::move(*v));
        obj_.emplace(name_of(kw), true);
        return {};
    }

    [[nodiscard]] result<void> write_payload(const ir::keyword& kw, const ir::count& c) {
        obj_.emplace(name_of(kw), boost::json::value(c.value, storage_));
        return {};
    }

    [[nodiscard]] result<void> write_payload(const ir::keyword& kw, const ir::text& t) {
        obj_.emplace(name_of(kw), boost::json::string(doc_.string(t.value), storage_));
        return {};
    }

    // A format that its vocabulary makes assert would only annotate under an official meta-schema.
    [[nodiscard]] result<void> write_payload(const ir::keyword& kw, const ir::format_payload& f) {
        if (f.assertion) {
            return refuse(source_name(kw));
        }
        obj_.emplace(name_of(kw), boost::json::string(doc_.string(f.name), storage_));
        return {};
    }

    [[nodiscard]] boost::json::array strings_value(ir::range r) const {
        boost::json::array items(storage_);
        for (const ir::string_id s : doc_.strings(r)) {
            items.emplace_back(boost::json::string(doc_.string(s), storage_));
        }
        return items;
    }

    [[nodiscard]] result<void> write_payload(const ir::keyword& kw, const ir::names& n) {
        if (forms_.draft4_forms() && n.strings.count == 0) {
            return {};
        }
        obj_.emplace(name_of(kw), strings_value(n.strings));
        return {};
    }

    // `dependencies`, which says both `dependentRequired` and `dependentSchemas`: the lists of
    // names first, then the schemas; a name in both has no form.
    [[nodiscard]] result<void> write_dependencies() {
        if (dependencies_written_) {
            return {};
        }
        dependencies_written_ = true;
        boost::json::object entries(storage_);
        bool clash = false;
        for (const ir::keyword& kw : doc_.keywords(node_)) {
            if (const auto* d = std::get_if<ir::dependencies>(&kw.data);
                d != nullptr && kw.kind == ir::keyword_kind::dependent_required) {
                for (const ir::dependency& e : doc_.dependencies(d->entries)) {
                    if (forms_.target() == dialect::draft4 && e.strings.count == 0) {
                        continue;
                    }
                    clash =
                        !entries.emplace(doc_.string(e.name), strings_value(e.strings)).second ||
                        clash;
                }
            }
        }
        for (const ir::keyword& kw : doc_.keywords(node_)) {
            if (const auto* m = std::get_if<ir::named_subschemas>(&kw.data);
                m != nullptr && kw.kind == ir::keyword_kind::dependent_schemas) {
                for (const ir::named_subschema& e : doc_.entries(m->entries)) {
                    clash = entries.contains(doc_.string(e.name)) || clash;
                    add_member(entries, "dependencies", e, false);
                }
            }
        }
        if (forms_.target() != dialect::draft4 || !entries.empty()) {
            obj_.emplace("dependencies", std::move(entries));
        }
        return clash ? refuse("dependentSchemas") : result<void>();
    }

    [[nodiscard]] result<void> write_payload(const ir::keyword& kw, const ir::dependencies& d) {
        if (forms_.merged_dependencies()) {
            return write_dependencies();
        }
        boost::json::object entries(storage_);
        for (const ir::dependency& e : doc_.dependencies(d.entries)) {
            entries.emplace(doc_.string(e.name), strings_value(e.strings));
        }
        obj_.emplace(name_of(kw), std::move(entries));
        return {};
    }

    // A keyword of a user vocabulary: copied, when its name is none of the target's, or left to
    // `write_users_members` when its vocabulary has a `write` for it.
    [[nodiscard]] result<void> write_payload(const ir::keyword& kw, const ir::user_payload& place) {
        const std::string_view name = name_of(kw);
        const auto* user = user_keyword_at(vocabularies_, place, name);
        if (user == nullptr && !vocabularies_.empty()) {
            return fault_at_node(errc::unknown_vocabulary, name);
        }
        if (user != nullptr && user->write && kw.source != ir::no_value) {
            return {};
        }
        if (kw.source == ir::no_value || !forms_.allows_raw(name) || forms_.reserves(name)) {
            return refuse(name);
        }
        write_raw_value(name, doc_.value(kw.source));
        return {};
    }

    // What the `write` of the node's user keywords gives in their place: the members of an object,
    // after every other of the node, since one of those has no second form.
    [[nodiscard]] result<void> write_users_members() {
        if (vocabularies_.empty()) {
            return {};
        }
        for (const ir::keyword& kw : doc_.keywords(node_)) {
            const auto* place = std::get_if<ir::user_payload>(&kw.data);
            if (place == nullptr || kw.source == ir::no_value) {
                continue;
            }
            const std::string_view name = name_of(kw);
            const auto* user = user_keyword_at(vocabularies_, *place, name);
            if (!user->write) {
                continue;
            }
            const auto members = (*user->write)(doc_.value(kw.source), forms_.target(), storage_);
            const auto* object = members ? members->if_object() : nullptr;
            if (object == nullptr || !std::ranges::all_of(*object, [this](const auto& member) {
                    return !obj_.contains(member.key()) && member.key() != drop_report_name;
                })) {
                if (auto r = refuse(name); !r) {
                    return r;
                }
                continue;
            }
            for (const auto& member : *object) {
                obj_.emplace(member.key(), copy(member.value()));
            }
        }
        return {};
    }

    const document& doc_;
    const reach_plan<Traits>& plan_;
    forms forms_;
    writer_options options_;
    std::span<const basic_vocabulary<Traits>> vocabularies_;
    boost::json::storage_ptr storage_;
    std::pmr::memory_resource* scratch_;
    std::pmr::vector<unsigned char> placed_;
    std::pmr::vector<std::uint32_t> anchors_;
    std::pmr::vector<task> stack_;
    std::pmr::vector<child> children_;
    std::pmr::deque<std::pmr::string> names_;
    std::pmr::vector<component> component_tasks_;
    boost::json::object components_;
    boost::json::object obj_;
    boost::json::array dropped_;
    const boost::json::value* source_drop_report_ = nullptr;
    std::string_view root_component_{};
    ir::node_id node_{};
    bool defs_written_ = false;
    bool dependencies_written_ = false;
    bool beside_prefix_items_ = false;
    bool empty_enum_as_false_ = false;
};

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_EMITTER_WRITER_HPP
