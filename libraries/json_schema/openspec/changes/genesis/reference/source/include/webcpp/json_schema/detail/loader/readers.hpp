// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 What the loader builds a document with: the document, the values waiting to be walked, and the
 readers that turn a keyword's value into its payload, refusing a value of the wrong shape.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_LOADER_READERS_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_LOADER_READERS_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/dialects/keyword_table.hpp>
#include <webcpp/json_schema/detail/json/exact_handler.hpp>
#include <webcpp/json_schema/detail/json/pointer.hpp>
#include <webcpp/json_schema/detail/json/utf8.hpp>
#include <webcpp/json_schema/detail/loader/resources.hpp>
#include <webcpp/json_schema/detail/numbers/arithmetic.hpp>
#include <webcpp/json_schema/detail/numbers/compare.hpp>
#include <webcpp/json_schema/detail/numbers/decompose.hpp>
#include <webcpp/json_schema/detail/uri/rfc3986.hpp>
#include <webcpp/json_schema/errors.hpp>
#include <webcpp/json_schema/ir/document.hpp>
#include <webcpp/json_schema/ir/ids.hpp>
#include <webcpp/json_schema/ir/keyword.hpp>
#include <webcpp/json_schema/ir/node.hpp>
#include <webcpp/json_schema/ir/number.hpp>
#include <webcpp/json_schema/numbers/number.hpp>
#include <webcpp/json_schema/traits.hpp>

#include <boost/container/map.hpp>
#include <boost/json/object.hpp>
#include <boost/json/value.hpp>
#include <boost/system/error_code.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace webcpp::json_schema::detail {

/** A value in a schema position, its node reserved, waiting to be walked. */
struct pending {
    /** The value, inside the document's copy of the schema it is in. */
    const boost::json::value* value = nullptr;

    /** Its node. */
    ir::node_id node{};

    /** The resource its node belongs to. */
    ir::resource_id resource{};

    /** How many schemas enclose it: 0 for the root. */
    std::uint32_t depth = 0;

    /** Its JSON Pointer from its resource's root. */
    ir::pointer_id pointer = ir::empty_pointer;

    /** The document's view of the value, or @ref ir::no_value until the walk makes it. */
    ir::value_id view = ir::no_value;

    /** The view of the value it lies in, one step above it: its keyword's, or its own. */
    ir::value_id parent_view = ir::no_value;

    /**
     Whether a reference reached it, or a schema it lies in, through a keyword no dialect knows:
     its `$id` then opens no resource and its anchors name nothing, so that what a name means
     never depends on which references a schema holds.
    */
    bool hidden = false;

    /** Whether it may be a boolean though its dialect has no boolean schemas. */
    bool boolean_too = false;
};

/** Whether the member `name` of the schema `object` is `true`. */
inline bool is_true(const boost::json::object& object, std::string_view name) noexcept {
    const boost::json::value* flag = object.if_contains(name);
    const bool* on = flag == nullptr ? nullptr : flag->if_bool();
    return on != nullptr && *on;
}

/**
 The rule `rule`, of a keyword of the schema `object` whose value is `v`, as one whose kind and
 reader are those the value loads with: a keyword that means one thing or another by its value, or
 by a keyword beside it, is the row of the one it means.
*/
inline keyword_rule meant_by(keyword_rule rule, const boost::json::object& object,
                             const boost::json::value& v) {
    if (rule.read == reader::items_or_prefix_items) {
        rule.read = v.is_array() ? reader::nonempty_schema_list : reader::schema;
        rule.kind = v.is_array() ? ir::keyword_kind::prefix_items : ir::keyword_kind::items;
    } else if (rule.read == reader::additional_items) {
        const boost::json::value* items = object.if_contains("items");
        const bool beside_array = items != nullptr && items->is_array();
        rule.read = beside_array ? reader::schema_or_boolean : reader::constant;
        rule.kind = beside_array ? ir::keyword_kind::items : ir::keyword_kind::ignored;
    } else if (rule.read == reader::flagged_bound) {
        const bool maximum = rule.kind == ir::keyword_kind::maximum;
        rule.read = reader::bound;
        if (is_true(object, maximum ? "exclusiveMaximum" : "exclusiveMinimum")) {
            rule.kind =
                maximum ? ir::keyword_kind::exclusive_maximum : ir::keyword_kind::exclusive_minimum;
        }
    }
    return rule;
}

/** What `dependencies` holds: the payloads of the two keywords its members are entries of. */
struct split_dependencies {
    /** Its arrays, when it has any that is read. */
    std::optional<ir::payload> required{};

    /** Its schemas, when it has any that is read. */
    std::optional<ir::payload> schemas{};
};

/**
 The document a load builds, the values it has still to walk, and the readers of keyword values.

 Every reader takes a keyword's rule, the node it is in, its value, its pointer and the view of its
 value, and returns its payload or the diagnostic of its refusal: @ref errc::invalid_keyword_value
 for a value of the wrong shape, `where` the keyword's pointer and `what` its name. A reader that
 meets a subschema reserves its node and queues it, so that nothing recurses on the schema's depth.

 A pointer is one step added to its parent's, and a view one step inside its parent's view, so a
 load holds memory linear in its schema however long its keys and however deep its nesting; a
 pointer is spelled only where a refusal reports it: in the root's resource as it is, in another
 one after the resource's URI and a `#`.

 A subschema with an id, as the dialect around it reads one, roots a resource of its own: its
 node's pointer is empty, and those below it start there. The builder reserves the resource with the
 node; the walk opens it.

 Tip: every scratch table lives in the document's allocator, and is cleared, not freed, between
 two keywords, so it grows to what the largest keyword needs and is allocated no more after.
*/
template <class Traits>
class builder {
    template <class T>
    using rebind = std::allocator_traits<typename Traits::allocator_type>::template rebind_alloc<T>;

    template <class T>
    using table = std::vector<T, rebind<T>>;

public:
    /** The document built. */
    using document_type = ir::basic_document<Traits>;

    /** The allocator of the document and of every scratch table. */
    using allocator_type = Traits::allocator_type;

    /** The schema's number type. */
    using number_type = Traits::number_type;

    /** An empty document, and empty tables, in `allocator`. */
    explicit builder(allocator_type allocator)
        : doc(allocator),
          work(rebound<pending>(allocator)),
          resources(allocator),
          allocator_(allocator),
          node_values_(rebound<const boost::json::value*>(allocator)),
          node_of_value_(
              std::less<>(),
              rebound<std::pair<const boost::json::value* const, ir::node_id>>(allocator)),
          nodes_(rebound<ir::node_id>(allocator)),
          entries_(rebound<ir::named_subschema>(allocator)),
          strings_(rebound<ir::string_id>(allocator)),
          sorted_(rebound<ir::string_id>(allocator)),
          dependencies_(rebound<ir::dependency>(allocator)),
          values_(rebound<ir::value_id>(allocator)),
          member_steps_(std::less<>(),
                        rebound<std::pair<const ir::string_id, ir::pointer_id>>(allocator)),
          element_steps_(rebound<ir::pointer_id>(allocator)),
          exact_nodes_(rebound<std::size_t>(allocator)),
          chain_(rebound<ir::pointer_id>(allocator)),
          path_(rebound<char>(allocator)),
          token_(rebound<char>(allocator)) {}

    /** The allocator of the document and of every scratch table. */
    [[nodiscard]] allocator_type get_allocator() const noexcept { return allocator_; }

    /** An empty string in the document's allocator. */
    [[nodiscard]] basic_string<Traits> empty_string() const {
        return basic_string<Traits>(rebound<char>(allocator_));
    }

    /**
     Copies `root`, the root of a JSON document, into the document, once: every value the walk reads
     is inside such a copy.

     @return The copy's id.
    */
    ir::value_id copy(const boost::json::value& root) { return doc.add_value(root); }

    /**
     Makes `id` the current resource: the one whose pointers the refusals spell and the readers of
     numbers look up.
    */
    void enter(ir::resource_id id) noexcept { current_ = id; }

    /** Reserves a node for the value `v`, at `pointer` in `resource`. */
    ir::node_id reserve(const boost::json::value& v, ir::resource_id resource,
                        ir::pointer_id pointer) {
        node_values_.push_back(&v);
        return doc.reserve(resource, pointer);
    }

    /** Reserves the node of `p` and queues `p`, whose `node` it sets. */
    ir::node_id queue(pending p) {
        p.node = reserve(*p.value, p.resource, p.pointer);
        work.push_back(p);
        return p.node;
    }

    /** The value of the node `id`. */
    [[nodiscard]] const boost::json::value& value_of(ir::node_id id) const noexcept {
        return *node_values_[static_cast<std::size_t>(id)];
    }

    /**
     The node made for the value `v`, or nothing.

     Tip: the index by address is brought up to date here, so that a schema without a pointer to
     look up never pays for it.
    */
    std::optional<ir::node_id> node_of(const boost::json::value& v) {
        for (; indexed_ < node_values_.size(); ++indexed_) {
            node_of_value_.try_emplace(node_values_[indexed_],
                                       ir::node_id{static_cast<std::uint32_t>(indexed_)});
        }
        const auto found = node_of_value_.find(&v);
        return found == node_of_value_.end() ? std::nullopt : std::optional(found->second);
    }

    /**
     Reserves and queues a node for the value `beyond` names from the value of `known`, the nearest
     node above it, in the resource of `known`.

     Tip: its depth starts at 0, as a document's root does: what lies above it is not schemas.
    */
    ir::node_id hidden_node(ir::node_id known, std::string_view beyond) {
        const ir::resource_id resource = doc.at(known).resource;
        ir::pointer_id at = doc.at(known).pointer;
        const boost::json::value* v = &value_of(known);
        while (!beyond.empty()) {
            const std::string_view token = take_token(beyond);
            const auto* array = v->if_array();
            v = child_at(*v, token, token_);
            if (array != nullptr) {
                at = doc.add_pointer(at, static_cast<std::uint32_t>(v - array->data()));
                continue;
            }
            // A token without `~` is its key; child_at left the key of any other in `token_`.
            const bool escaped = token.find('~') != std::string_view::npos;
            at = doc.add_pointer(at, doc.intern(escaped ? std::string_view(token_) : token));
        }
        return queue({
            .value = v,
            .resource = resource,
            .depth = 0,
            .pointer = at,
            .view = doc.add_value_at(resources[resource].view, at),
            .hidden = true,
        });
    }

    /** The pointer `parent`, then the member `name`. */
    ir::pointer_id member_pointer(ir::pointer_id parent, ir::string_id name) {
        return doc.add_pointer(parent, name);
    }

    /**
     The node of the table of exact numbers the pointer `at` of the current resource names, where
     what lies there starts; one the table lacks when no number does, and the table's root when
     the resource has no such table.
    */
    std::size_t exact_place(ir::pointer_id at) {
        const loading_resource<Traits>& resource = resources[current_];
        return has_exact(resource) ? exact_node(resource, at) : exact_table<Traits>::root;
    }

    /** The view of the member `name` of the value `base` views. */
    ir::value_id view_of_member(ir::value_id base, ir::string_id name) {
        auto [step, added] = member_steps_.try_emplace(name, ir::empty_pointer);
        if (added) {
            step->second = doc.add_pointer(ir::empty_pointer, name);
        }
        return doc.add_value_at(base, step->second);
    }

    /** The view of the element `index` of the value `base` views. */
    ir::value_id view_of_element(ir::value_id base, std::uint32_t index) {
        while (element_steps_.size() <= index) {
            element_steps_.push_back(doc.add_pointer(
                ir::empty_pointer, static_cast<std::uint32_t>(element_steps_.size())));
        }
        return doc.add_value_at(base, element_steps_[index]);
    }

    /**
     The view of the value of `p`: the one it was queued with, else one step inside its parent's
     view, by the last step of its pointer.
    */
    ir::value_id view_of(const pending& p) {
        return p.view != ir::no_value ? p.view : view_inside(p.parent_view, p.pointer);
    }

    /**
     The diagnostic of `code` at the member `name` of the value at `parent`, `what` as given.

     Tip: the member's pointer is spelled in scratch and never added: a refusal adds no pointer to
     the document.
    */
    diagnostic refusal_at_member(boost::system::error_code code, ir::pointer_id parent,
                                 std::string_view name, std::string_view what) {
        path_.clear();
        doc.write_pointer(parent, path_);
        append_token(path_, name);
        return refusal_at_path(code, what);
    }

    /** The diagnostic of `code` at the pointer `at`, spelled, `what` as given. */
    diagnostic refusal(errc code, ir::pointer_id at, std::string_view what) {
        path_.clear();
        doc.write_pointer(at, path_);
        return refusal_at_path(code, what);
    }

    /**
     The payload of the keyword of `rule` whose value `v` is at `at`, in the node of `p`.

     @return The payload, or the diagnostic of its refusal.
    */
    result<ir::payload> read_payload(const keyword_rule& rule, const pending& p,
                                     const boost::json::value& v, ir::pointer_id at,
                                     ir::value_id source) {
        switch (rule.read) {
            case reader::schema:
            case reader::schema_or_boolean:
                return ir::payload(ir::subschema{
                    .schema =
                        child(p, v, at, source, source, rule.read == reader::schema_or_boolean),
                });
            case reader::schema_list:
            case reader::nonempty_schema_list: return read_schema_list(rule, p, v, at, source);
            case reader::schema_map:
            case reader::pattern_map: return read_schema_map(rule, p, v, at, source);
            case reader::types:
            case reader::single_type: return read_types(rule, p, v, at);
            case reader::constant:
            case reader::flag: return read_constant(rule, v, at, source);
            case reader::constants: return read_constants(rule, v, at, source);
            case reader::bound:
            case reader::positive_bound: return read_bound(rule, v, at);
            case reader::count:
            case reader::literal_count: return read_count(rule, v, at);
            case reader::text:
            case reader::pattern: return read_text(rule, v, at);
            case reader::names: return read_names(rule, v, at);
            case reader::dependent_required: return read_dependent_required(rule, v, at);
            case reader::dependencies:  // two payloads: read_dependencies
            case reader::items_or_prefix_items:
            case reader::additional_items:
            case reader::flagged_bound: break;  // another reader's: meant_by
            case reader::format: return read_format(rule, v, at);
            case reader::contains:
                return ir::payload(ir::contains_payload{
                    .schema = child(p, v, at, source, source),
                    .annotates_items = rules().contains_annotates_items,
                });
            case reader::ref:
            case reader::dynamic_ref:
            case reader::recursive_ref: return read_reference(rule, v, at);
            case reader::annotation: return read_annotation(rule, v, at, source);
        }
        return invalid(rule, at);
    }

    /**
     The payloads of `dependencies`, whose value `v` is at `at`, in the node of `p`: an array is
     an entry of `dependentRequired`, read with the validation vocabulary, and any other value a
     subschema, an entry of `dependentSchemas`, read with the applicator one.

     @return The payloads, neither for an object without a member that is read, or the diagnostic
     of the refusal.
    */
    result<split_dependencies> read_dependencies(const keyword_rule& rule, const pending& p,
                                                 const boost::json::value& v, ir::pointer_id at,
                                                 ir::value_id source) {
        const auto* object = v.if_object();
        if (object == nullptr) {
            return invalid(rule, at);
        }
        const std::uint16_t vocabularies = resources[current_].entry->vocabularies;
        const bool arrays = (vocabularies & ir::vocabulary_bit::validation) != 0;
        const bool schemas = (vocabularies & ir::vocabulary_bit::applicator) != 0;
        dependencies_.clear();
        entries_.clear();
        for (const auto& member : *object) {
            const bool is_array = member.value().is_array();
            if (is_array ? !arrays : !schemas) {
                continue;
            }
            const auto r = is_array ? add_dependency(rule, member, at)
                                    : add_entry(rule, p, member, at, source);
            if (!r) {
                return r.error();
            }
        }
        split_dependencies split;
        if (!dependencies_.empty()) {
            split.required = ir::dependencies{.entries = doc.add_dependencies(dependencies_)};
        }
        if (!entries_.empty()) {
            split.schemas = ir::named_subschemas{.entries = doc.add_entries(entries_)};
        }
        return split;
    }

    /**
     A text of the schema as a string of the document, or the refusal of text that is not UTF-8,
     which no string of the document may hold (invariant 8).
    */
    result<ir::string_id> intern(const keyword_rule& rule, std::string_view text,
                                 ir::pointer_id at) {
        if (!is_valid_utf8(text)) {
            return invalid(rule, at);
        }
        return doc.intern(text);
    }

    /** The document built. */
    document_type doc;

    /** The values still to walk, the next one last. */
    table<pending> work;

    /** The resources, reserved and open. */
    resource_table<Traits> resources;

private:
    template <class T>
    static rebind<T> rebound(const allocator_type& allocator) noexcept {
        return rebind<T>(allocator);
    }

    /** What the dialect of the current resource says that its table does not. */
    [[nodiscard]] const dialect_rules& rules() const noexcept {
        return resources[current_].entry->dialect->rules;
    }

    /** The refusal of `rule`'s value: invalid_keyword_value, at its pointer, naming it. */
    diagnostic invalid(const keyword_rule& rule, ir::pointer_id at) {
        return refusal(errc::invalid_keyword_value, at, rule.name);
    }

    /** The diagnostic of `code` at `path_`, a pointer in the current resource. */
    diagnostic refusal_at_path(boost::system::error_code code, std::string_view what) {
        if (current_ != ir::resource_id{0}) {
            make_absolute(path_, doc.string(resources[current_].uris.canonical));
        }
        return make_diagnostic(code, path_, what);
    }

    /** The view of the value one step, the last of `at`, inside the value `base` views. */
    ir::value_id view_inside(ir::value_id base, ir::pointer_id at) {
        const ir::pointer_step last = doc.step(at);
        return last.element ? view_of_element(base, last.index) : view_of_member(base, last.name);
    }

    /**
     Reserves the node of the subschema `v` at `at`, inside the node of `p`, and queues it with its
     view, when it is known, else the view one step above it.

     One with an id roots a resource, which is reserved too, its view made here, since the node's
     pointer, now empty, no longer says the last step to it. Below a hidden node no id does, and a
     value a reference reached first keeps its node.
    */
    ir::node_id child(const pending& p, const boost::json::value& v, ir::pointer_id at,
                      ir::value_id view, ir::value_id parent_view, bool boolean_too = false) {
        pending next{
            .value = &v,
            .resource = p.resource,
            .depth = p.depth + 1,
            .pointer = at,
            .view = view,
            .parent_view = parent_view,
            .hidden = p.hidden,
            .boolean_too = boolean_too,
        };
        if (p.hidden) {
            const auto known = node_of(v);
            return known ? *known : queue(next);
        }
        const auto* object = v.if_object();
        if (object == nullptr ||
            !opens_resource(*object, resources[p.resource].entry->dialect->rules)) {
            return queue(next);
        }
        if (next.view == ir::no_value) {
            next.view = view_inside(parent_view, at);
        }
        next.resource = resources.reserve({
            .parent = p.resource,
            .place = at,
            .view = next.view,
            .exact = resources[p.resource].exact,
            .exact_root = exact_place(at),
        });
        next.pointer = ir::empty_pointer;
        const ir::node_id node = queue(next);
        resources[next.resource].root = node;
        return node;
    }

    /** Whether an array's indices fit a pointer's step, as every array the document holds does. */
    static bool indexable(const boost::json::array& array) noexcept {
        return array.size() <= std::numeric_limits<std::uint32_t>::max();
    }

    /** `allOf`, `anyOf`, `oneOf`, `prefixItems`: an array of subschemas, non-empty if asked. */
    result<ir::payload> read_schema_list(const keyword_rule& rule, const pending& p,
                                         const boost::json::value& v, ir::pointer_id at,
                                         ir::value_id source) {
        const auto* array = v.if_array();
        if (array == nullptr || !indexable(*array) ||
            (rule.read == reader::nonempty_schema_list && array->empty())) {
            return invalid(rule, at);
        }
        nodes_.clear();
        for (std::uint32_t i = 0; i < array->size(); ++i) {
            nodes_.push_back(child(p, (*array)[i], doc.add_pointer(at, i), ir::no_value, source));
        }
        return ir::payload(ir::subschema_list{.nodes = doc.add_nodes(nodes_)});
    }

    /**
     `$defs`, `properties`, `patternProperties`, `dependentSchemas`: an object of subschemas, in
     source order; a pattern is compiled by the compiler, not here.
    */
    result<ir::payload> read_schema_map(const keyword_rule& rule, const pending& p,
                                        const boost::json::value& v, ir::pointer_id at,
                                        ir::value_id source) {
        const auto* object = v.if_object();
        if (object == nullptr) {
            return invalid(rule, at);
        }
        entries_.clear();
        for (const auto& member : *object) {
            if (const auto r = add_entry(rule, p, member, at, source); !r) {
                return r.error();
            }
        }
        return ir::payload(ir::named_subschemas{.entries = doc.add_entries(entries_)});
    }

    /** Adds to `entries_` the subschema `member` of the value at `at`, its node queued. */
    result<void> add_entry(const keyword_rule& rule, const pending& p,
                           const boost::json::key_value_pair& member, ir::pointer_id at,
                           ir::value_id source) {
        const auto name = intern(rule, member.key(), at);
        if (!name) {
            return name.error();
        }
        const ir::node_id schema =
            child(p, member.value(), member_pointer(at, *name), ir::no_value, source);
        entries_.push_back({.name = *name, .schema = schema});
        return {};
    }

    /** The bit of the type `name`, or nothing for a name that is no type. */
    static std::optional<ir::type_set::bit> type_named(std::string_view name) noexcept {
        using b = ir::type_set;
        if (name == "null") {
            return b::null;
        }
        if (name == "boolean") {
            return b::boolean;
        }
        if (name == "object") {
            return b::object;
        }
        if (name == "array") {
            return b::array;
        }
        if (name == "number") {
            return b::number;
        }
        if (name == "string") {
            return b::string;
        }
        if (name == "integer") {
            return b::integer;
        }
        return std::nullopt;
    }

    /**
     `type`: a type name, or a non-empty array of distinct ones; in OpenAPI 3.0 one name, not
     null's, which `"nullable": true` beside it in the schema of `p` adds.
    */
    [[nodiscard]] result<ir::payload> read_types(const keyword_rule& rule, const pending& p,
                                                 const boost::json::value& v, ir::pointer_id at) {
        const bool single = rule.read == reader::single_type;
        ir::type_set set{};
        const auto add = [&](const boost::json::value& name) {
            const auto* text = name.if_string();
            const auto bit = text == nullptr ? std::nullopt : type_named(*text);
            if (!bit || set.contains(*bit)) {
                return false;
            }
            set.bits = static_cast<std::uint8_t>(set.bits | *bit);
            return true;
        };
        const auto* array = single ? nullptr : v.if_array();
        const bool read =
            array == nullptr ? add(v) : !array->empty() && std::ranges::all_of(*array, add);
        if (!read || (single && set.contains(ir::type_set::null))) {
            return invalid(rule, at);
        }
        if (single && is_true(p.value->get_object(), "nullable")) {
            set.bits = static_cast<std::uint8_t>(set.bits | ir::type_set::null);
        }
        return ir::payload(ir::types{
            .set = set,
            .integer_by_value = rules().integer_by_value || !set.contains(ir::type_set::integer),
        });
    }

    /** `const`, any value, and `uniqueItems` and the flags, a boolean: a view of it. */
    result<ir::payload> read_constant(const keyword_rule& rule, const boost::json::value& v,
                                      ir::pointer_id at, ir::value_id source) {
        const bool boolean =
            rule.kind == ir::keyword_kind::unique_items || rule.read == reader::flag;
        if (boolean && !v.is_bool()) {
            return invalid(rule, at);
        }
        return ir::payload(ir::constant{.value = source});
    }

    /** `enum`: an array, a view of each element. */
    result<ir::payload> read_constants(const keyword_rule& rule, const boost::json::value& v,
                                       ir::pointer_id at, ir::value_id source) {
        const auto* array = v.if_array();
        if (array == nullptr || !indexable(*array)) {
            return invalid(rule, at);
        }
        values_.clear();
        for (std::uint32_t i = 0; i < array->size(); ++i) {
            values_.push_back(view_of_element(source, i));
        }
        return ir::payload(ir::constants{.values = doc.add_values(values_)});
    }

    /** No node of the table of exact numbers: a step not looked up yet, and one the table lacks. */
    static constexpr std::size_t unknown_node = std::numeric_limits<std::size_t>::max();
    static constexpr std::size_t absent_node = unknown_node - 1;

    /** Spells into `token_` the token of the step `s`, escaped as the table of exact numbers holds
     * it. */
    void spell_token(const ir::pointer_step& s) {
        token_.clear();
        if (s.element) {
            std::array<char, 16> digits{};
            const auto written =
                std::to_chars(digits.data(), digits.data() + digits.size(), s.index);
            token_.append(digits.data(), written.ptr);
            return;
        }
        append_token(token_, doc.string(s.name));
        token_.erase(token_.begin());  // its slash
    }

    /** Whether `resource` was parsed from a text with a number its double does not hold. */
    static bool has_exact(const loading_resource<Traits>& resource) noexcept {
        return resource.exact != nullptr && !resource.exact->empty();
    }

    /**
     The node of the table of exact numbers the pointer `at` of `resource` names, or
     @ref absent_node.

     Tip: each step's node is looked up once and kept, from the nearest step whose node is known,
     so the lookups of a load cost each step's token once, however long the pointers.
    */
    std::size_t exact_node(const loading_resource<Traits>& resource, ir::pointer_id at) {
        if (at == ir::empty_pointer) {
            return resource.exact_root;
        }
        const auto index = [](ir::pointer_id id) { return static_cast<std::size_t>(id); };
        if (exact_nodes_.size() <= index(at)) {
            exact_nodes_.resize(index(at) + 1, unknown_node);
        }
        chain_.clear();
        ir::pointer_id up = at;
        while (up != ir::empty_pointer && exact_nodes_[index(up)] == unknown_node) {
            chain_.push_back(up);
            up = doc.step(up).parent;
        }
        std::size_t node = up == ir::empty_pointer ? resource.exact_root : exact_nodes_[index(up)];
        for (auto step = chain_.rbegin(); step != chain_.rend(); ++step) {
            if (node != absent_node) {
                spell_token(doc.step(*step));
                node = resource.exact->child_of(node, token_).value_or(absent_node);
            }
            exact_nodes_[index(*step)] = node;
        }
        return node;
    }

    /**
     What the table of exact numbers holds for the text at `at`, or null when it has nothing that
     still counts: the double there must be `d`, the one it was recorded with.
    */
    [[nodiscard]] const exact_table<Traits>::entry* exact_entry(double d, ir::pointer_id at) {
        const loading_resource<Traits>& resource = resources[current_];
        if (!has_exact(resource)) {
            return nullptr;
        }
        const auto* const entry = resource.exact->entry_at(exact_node(resource, at));
        return entry == nullptr || entry->read_as != d ? nullptr : entry;
    }

    /** Whether the double `d` at `at` was written as an integer, as draft 4 asks. */
    [[nodiscard]] bool written_as_integer(double d, ir::pointer_id at) {
        const auto* const entry = exact_entry(d, at);
        return entry == nullptr ? is_integer_value(d, false) : entry->integer_literal;
    }

    /**
     The exact `Number` the text at `at` was read as, when there is an @ref exact_entry for it.

     @return Nothing when no entry counts; an entry whose text no `Number` holds is
     `errc::invalid_number`.
    */
    [[nodiscard]] result<std::optional<number_type>> exact_number(const keyword_rule& rule,
                                                                  double d, ir::pointer_id at) {
        const auto* const entry = exact_entry(d, at);
        if (entry == nullptr) {
            return std::optional<number_type>{};
        }
        if (!entry->representable) {
            return refusal(errc::invalid_number, at, rule.name);
        }
        return std::optional<number_type>(entry->value);
    }

    /**
     A number as invariant 7 keeps it: an integer that fits stays one, any other value is a
     `Number`, read from its text when the schema was parsed by `parse`, else from its double's
     shortest text.
    */
    [[nodiscard]] result<ir::number<number_type>> number_of(const keyword_rule& rule,
                                                            const boost::json::value& v,
                                                            ir::pointer_id at) {
        if (const auto* i = v.if_int64()) {
            return ir::number<number_type>{std::in_place_index<0>, *i};
        }
        if (const auto* u = v.if_uint64()) {
            return ir::number<number_type>{std::in_place_index<1>, *u};
        }
        const auto* d = v.if_double();
        if (d == nullptr) {
            return invalid(rule, at);
        }
        const auto exact = exact_number(rule, *d, at);
        if (!exact) {
            return exact.error();
        }
        if (*exact) {
            const ir::number<number_type> n{std::in_place_index<2>, **exact};
            return integer_of<number_type>(decompose(n)).value_or(n);
        }
        if (auto n = schema_number_of_double<number_type>(*d)) {
            return *std::move(n);
        }
        return refusal(errc::invalid_number, at, rule.name);
    }

    /** `maximum` and the other bounds: a number; `multipleOf`: a number above zero. */
    result<ir::payload> read_bound(const keyword_rule& rule, const boost::json::value& v,
                                   ir::pointer_id at) {
        const auto n = number_of(rule, v, at);
        if (!n) {
            return n.error();
        }
        if (rule.read == reader::positive_bound &&
            compare(decompose(*n), decomposed{}) != std::strong_ordering::greater) {
            return invalid(rule, at);
        }
        return ir::payload(ir::bound{.value = doc.add_number(*n)});
    }

    /**
     `maxLength` and the other counts: a non-negative integer, written with a fraction of zero
     too (`2.0`), but in draft 4 and OpenAPI 3.0, whose meta-schema is written in draft 4.

     Tip: an integer past `std::uint64_t` is held as its largest value, which no size reaches, so
     that every count the meta-schema accepts loads, and means what it says.
    */
    [[nodiscard]] result<ir::payload> read_count(const keyword_rule& rule,
                                                 const boost::json::value& v, ir::pointer_id at) {
        if (const auto* i = v.if_int64()) {
            if (*i < 0) {
                return invalid(rule, at);
            }
            return ir::payload(ir::count{.value = static_cast<std::uint64_t>(*i)});
        }
        if (const auto* u = v.if_uint64()) {
            return ir::payload(ir::count{.value = *u});
        }
        const auto* d = v.if_double();
        if (d == nullptr || (rule.read == reader::literal_count && !written_as_integer(*d, at))) {
            return invalid(rule, at);
        }
        const auto exact = exact_number(rule, *d, at);
        if (!exact) {
            return exact.error();
        }
        const auto value =
            *exact ? std::optional<decomposed>(number_traits<number_type>::decompose(**exact))
                   : decompose_double(*d);
        if (!value) {
            return refusal(errc::invalid_number, at, rule.name);
        }
        const magnitude m = normalize(*value);
        if (m.coefficient == 0U) {
            return ir::payload(ir::count{.value = 0});
        }
        if (value->negative || m.exponent < 0) {
            return invalid(rule, at);
        }
        if (const auto integer = integer_of<number_type>(*value)) {
            if (const auto* small = std::get_if<0>(&*integer)) {
                return ir::payload(ir::count{.value = static_cast<std::uint64_t>(*small)});
            }
            if (const auto* large = std::get_if<1>(&*integer)) {
                return ir::payload(ir::count{.value = *large});
            }
        }
        return ir::payload(ir::count{.value = std::numeric_limits<std::uint64_t>::max()});
    }

    /** `pattern`, `contentEncoding`, `contentMediaType`: a string. */
    result<ir::payload> read_text(const keyword_rule& rule, const boost::json::value& v,
                                  ir::pointer_id at) {
        const auto* text = v.if_string();
        if (text == nullptr) {
            return invalid(rule, at);
        }
        const auto value = intern(rule, *text, at);
        if (!value) {
            return value.error();
        }
        return ir::payload(ir::text{.value = *value});
    }

    /** `format`: a string, the format's name, which asserts where the vocabularies say so. */
    result<ir::payload> read_format(const keyword_rule& rule, const boost::json::value& v,
                                    ir::pointer_id at) {
        const auto* text = v.if_string();
        if (text == nullptr) {
            return invalid(rule, at);
        }
        const auto name = intern(rule, *text, at);
        if (!name) {
            return name.error();
        }
        const std::uint16_t vocabularies = resources[current_].entry->vocabularies;
        return ir::payload(ir::format_payload{
            .name = *name,
            .assertion = (vocabularies & ir::vocabulary_bit::format_assertion) != 0,
        });
    }

    /**
     An array of distinct strings, not empty in draft 4 and OpenAPI 3.0, into `strings_`, in
     source order.

     Tip: equal texts are one string of the document, so distinct ids are distinct texts, and a
     sort of the ids finds two equal ones in `O(n log n)`.
    */
    result<void> read_distinct_strings(const keyword_rule& rule, const boost::json::value& v,
                                       ir::pointer_id at) {
        const auto* array = v.if_array();
        if (array == nullptr || (array->empty() && !rules().empty_name_lists)) {
            return invalid(rule, at);
        }
        strings_.clear();
        for (const boost::json::value& element : *array) {
            const auto* text = element.if_string();
            if (text == nullptr) {
                return invalid(rule, at);
            }
            const auto id = intern(rule, *text, at);
            if (!id) {
                return id.error();
            }
            strings_.push_back(*id);
        }
        sorted_.assign(strings_.begin(), strings_.end());
        std::ranges::sort(sorted_);
        if (std::ranges::adjacent_find(sorted_) != sorted_.end()) {
            return invalid(rule, at);
        }
        return {};
    }

    /** `required`: an array of distinct strings. */
    result<ir::payload> read_names(const keyword_rule& rule, const boost::json::value& v,
                                   ir::pointer_id at) {
        if (const auto r = read_distinct_strings(rule, v, at); !r) {
            return r.error();
        }
        return ir::payload(ir::names{.strings = doc.add_strings(strings_)});
    }

    /** `dependentRequired`: an object whose every member is an array of distinct strings. */
    result<ir::payload> read_dependent_required(const keyword_rule& rule,
                                                const boost::json::value& v, ir::pointer_id at) {
        const auto* object = v.if_object();
        if (object == nullptr) {
            return invalid(rule, at);
        }
        dependencies_.clear();
        for (const auto& member : *object) {
            if (const auto r = add_dependency(rule, member, at); !r) {
                return r.error();
            }
        }
        return ir::payload(ir::dependencies{.entries = doc.add_dependencies(dependencies_)});
    }

    /** Adds to `dependencies_` the names `member` of the value at `at` requires. */
    result<void> add_dependency(const keyword_rule& rule, const boost::json::key_value_pair& member,
                                ir::pointer_id at) {
        const auto name = intern(rule, member.key(), at);
        if (!name) {
            return name.error();
        }
        if (const auto r = read_distinct_strings(rule, member.value(), at); !r) {
            return r.error();
        }
        dependencies_.push_back({.name = *name, .strings = doc.add_strings(strings_)});
        return {};
    }

    /**
     `$ref`, `$dynamicRef` and `$recursiveRef`, an RFC 3986 URI-reference, whose target the walk
     sets once every resource is known.
    */
    [[nodiscard]] result<ir::payload> read_reference(const keyword_rule& rule,
                                                     const boost::json::value& v,
                                                     ir::pointer_id at) {
        const auto* uri = v.if_string();
        if (uri == nullptr || !is_valid_utf8(*uri)) {
            return invalid(rule, at);
        }
        if (!is_uri_reference(*uri)) {
            return refusal(errc::invalid_uri, at, *uri);
        }
        if (rule.read != reader::ref) {
            return ir::payload(ir::dynamic_reference{
                .initial_target = ir::no_node,
                .uri = doc.intern(*uri),
                .anchor = doc.intern(""),
                .form = rule.read == reader::recursive_ref ? ir::dynamic_form::recursive
                                                           : ir::dynamic_form::dynamic,
            });
        }
        return ir::payload(ir::reference{.target = ir::no_node, .uri = doc.intern(*uri)});
    }

    /**
     An annotation, of the shape its meta-schema gives: a string for `$comment`, `title` and
     `description`, a boolean for `deprecated`, `readOnly` and `writeOnly`, an array for
     `examples`, an object for `discriminator`, `xml` and `externalDocs`, any value for `default`
     and `example`; a view of it.
    */
    result<ir::payload> read_annotation(const keyword_rule& rule, const boost::json::value& v,
                                        ir::pointer_id at, ir::value_id source) {
        using k = ir::keyword_kind;
        bool shaped = true;
        switch (rule.kind) {
            case k::comment:
            case k::title:
            case k::description: shaped = v.is_string(); break;
            case k::deprecated:
            case k::read_only:
            case k::write_only: shaped = v.is_bool(); break;
            case k::examples: shaped = v.is_array(); break;
            case k::discriminator:
            case k::xml:
            case k::external_docs: shaped = v.is_object(); break;
            default: break;
        }
        if (!shaped) {
            return invalid(rule, at);
        }
        return ir::payload(ir::constant{.value = source});
    }

    allocator_type allocator_;
    ir::resource_id current_{};
    // Each node's value, by the node's id, and the nodes by their values' addresses, the first
    // `indexed_` of them.
    table<const boost::json::value*> node_values_;
    boost::container::map<const boost::json::value*, ir::node_id, std::less<>,
                          rebind<std::pair<const boost::json::value* const, ir::node_id>>>
        node_of_value_;
    std::size_t indexed_ = 0;
    table<ir::node_id> nodes_;
    table<ir::named_subschema> entries_;
    table<ir::string_id> strings_;
    table<ir::string_id> sorted_;
    table<ir::dependency> dependencies_;
    table<ir::value_id> values_;
    // The steps that name a member or an element one step inside a view, one for each name or
    // index, shared by every view that takes it.
    boost::container::map<ir::string_id, ir::pointer_id, std::less<>,
                          rebind<std::pair<const ir::string_id, ir::pointer_id>>>
        member_steps_;
    table<ir::pointer_id> element_steps_;
    // The node of the table of exact numbers each pointer names, by its step, once looked up.
    table<std::size_t> exact_nodes_;
    table<ir::pointer_id> chain_;
    basic_string<Traits> path_;
    basic_string<Traits> token_;
};

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_LOADER_READERS_HPP
