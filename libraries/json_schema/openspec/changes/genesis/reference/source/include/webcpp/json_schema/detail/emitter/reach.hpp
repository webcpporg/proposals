// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 What the emitter learns about a graph before it writes a word: which nodes it reaches, which of
 them it writes once under the definitions and refers to by `$ref`, and where each is written.

 The analysis is one iterative walk. A node is reached by the subschema edges that lead to it,
 and a `$ref` that targets it marks it a target. A node is extracted, written once under its
 resource's `$defs` as `__schema<N>`, when it is a target or is reached more than once, unless it
 is the root, a root of a resource, a definition that already has a name, or a boolean nothing
 refers to. Every cycle of the graph crosses a node that is one of these, or reaches the root, or
 passes a definition, since a cycle entered from outside gives its first node two edges: no
 colouring of the graph is needed to end the writer's descent.

 @see "The emitter", in the guide.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_EMITTER_REACH_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_EMITTER_REACH_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/ir/document.hpp>
#include <webcpp/json_schema/ir/ids.hpp>
#include <webcpp/json_schema/ir/keyword.hpp>
#include <webcpp/json_schema/ir/node.hpp>
#include <webcpp/json_schema/traits.hpp>

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <memory_resource>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace webcpp::json_schema::detail {

/** The value of an index no table holds. */
inline constexpr std::uint32_t no_number = 0xFFFF'FFFFU;

/** The URI of a resource whose document had no base: never written as an `$id`. */
inline constexpr std::string_view default_base_uri = "urn:webcpp:root";

/**
 The name 2020-12 spells a kind with.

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

/** What an edge of the graph is. */
enum class edge_role : std::uint8_t {
    /** A subschema the node holds. */
    child,
    /** An entry of `$defs`. */
    defs_entry,
    /** The target of a `$ref`. */
    reference,
    /** The initial target of a dynamic reference, which the output only has to hold. */
    dynamic_target,
};

/** How an edge is named under its keyword. */
enum class token_form : std::uint8_t {
    /** The keyword's value is the subschema. */
    none,
    /** An entry of the keyword's object, by name. */
    member,
    /** An item of the keyword's array, by index. */
    element,
};

/** The place a subschema has under the node that holds it. */
struct step_in {
    /** The node that holds it, or @ref ir::no_node for a node that has no place. */
    ir::node_id parent = ir::no_node;

    /** The keyword. */
    ir::keyword_kind kind = ir::keyword_kind::unknown;

    /** How it is named under the keyword. */
    token_form form = token_form::none;

    /** The name of the entry, for @ref token_form::member. */
    ir::string_id member{};

    /** The index of the item, for @ref token_form::element. */
    std::uint32_t index = 0;
};

/** One edge from a node to another. */
struct edge {
    /** The node it leads to. */
    ir::node_id target = ir::no_node;

    /** What it is. */
    edge_role role = edge_role::child;

    /** Where it is, under the node, without the node. */
    step_in place;
};

/**
 One edge, with the place it has under its parent's keyword.

 @param target The node it leads to.
 @param role What it is.
 @param kind The keyword it is under.
 @param form How it is named under the keyword.
 @param member The name of the entry, for @ref token_form::member.
 @param index The index of the item, for @ref token_form::element.
 @return The edge.
*/
[[nodiscard]] constexpr edge make_edge(ir::node_id target, edge_role role, ir::keyword_kind kind,
                                       token_form form = token_form::none,
                                       ir::string_id member = {},
                                       std::uint32_t index = 0) noexcept {
    edge e;
    e.target = target;
    e.role = role;
    e.place.kind = kind;
    e.place.form = form;
    e.place.member = member;
    e.place.index = index;
    return e;
}

/**
 Calls `visit` with the edges of one keyword's list and entries, in the order the output writes
 them.

 @param kw The keyword.
 @param list The subschemas of its array, or none.
 @param entries The subschemas of its object, or none.
 @param visit A callable taking an @ref edge.
*/
template <class Visitor>
void for_each_edge_of(const ir::keyword& kw, std::span<const ir::node_id> list,
                      std::span<const ir::named_subschema> entries, Visitor&& visit) {
    for (std::size_t i = 0; i < list.size(); ++i) {
        visit(make_edge(list[i], edge_role::child, kw.kind, token_form::element, {},
                        static_cast<std::uint32_t>(i)));
    }
    const edge_role role =
        kw.kind == ir::keyword_kind::defs ? edge_role::defs_entry : edge_role::child;
    for (const ir::named_subschema& e : entries) {
        visit(make_edge(e.schema, role, kw.kind, token_form::member, e.name));
    }
}

/**
 Calls `visit` with every edge that leaves `n`: each subschema it holds, each `$ref` target, and
 each dynamic reference's initial target.

 @tparam Traits The document's traits.
 @param doc The document.
 @param n The node.
 @param visit A callable taking an @ref edge.
*/
template <traits Traits, class Visitor>
void for_each_edge(const ir::basic_document<Traits>& doc, ir::node_id n, Visitor&& visit) {
    for (const ir::keyword& kw : doc.keywords(n)) {
        if (const auto* s = std::get_if<ir::subschema>(&kw.data)) {
            visit(make_edge(s->schema, edge_role::child, kw.kind));
        } else if (const auto* c = std::get_if<ir::contains_payload>(&kw.data)) {
            visit(make_edge(c->schema, edge_role::child, kw.kind));
        } else if (const auto* l = std::get_if<ir::subschema_list>(&kw.data)) {
            for_each_edge_of(kw, doc.nodes(l->nodes), {}, visit);
        } else if (const auto* m = std::get_if<ir::named_subschemas>(&kw.data)) {
            for_each_edge_of(kw, {}, doc.entries(m->entries), visit);
        } else if (const auto* r = std::get_if<ir::reference>(&kw.data)) {
            visit(make_edge(r->target, edge_role::reference, kw.kind));
        } else if (const auto* d = std::get_if<ir::dynamic_reference>(&kw.data)) {
            visit(make_edge(d->initial_target, edge_role::dynamic_target, kw.kind));
        }
    }
}

/** What the analysis knows of one node. */
struct node_plan {
    /** How many subschema edges lead to it. */
    std::uint32_t reaches = 0;

    /** Whether the walk reached it. */
    bool visited = false;

    /** Whether a `$ref` targets it. */
    bool ref_target = false;

    /** Whether it is written once under the definitions, as `__schema<number>`. */
    bool extracted = false;

    /** The node whose `$defs` named it first, or @ref ir::no_node when no `$defs` does. */
    ir::node_id defs_owner = ir::no_node;

    /** Its name in that `$defs`. */
    ir::string_id defs_name{};

    /** Where it is written in place. */
    step_in home;

    /** The N of `__schema<N>`, for an extracted node. */
    std::uint32_t number = no_number;

    /** The N of `__resource<N>`, for the root of a resource that is embedded. */
    std::uint32_t resource_number = no_number;

    /** The next node extracted into the same resource, or @ref ir::no_node. */
    ir::node_id next_definition = ir::no_node;

    /** The first node extracted into this resource's root, or @ref ir::no_node. */
    ir::node_id first_definition = ir::no_node;

    /** The last node extracted into this resource's root, or @ref ir::no_node. */
    ir::node_id last_definition = ir::no_node;
};

/** The part of a pointer that one step of the output's path adds. */
enum class segment_kind : std::uint8_t {
    /** A keyword, and the token of the entry or item under it. */
    home,
    /** `$defs`, and `__schema<N>`. */
    generated,
    /** `$defs`, and `__resource<N>`. */
    resource,
};

/** One step of the path to a node in the output. */
struct segment {
    /** What it is. */
    segment_kind kind = segment_kind::home;

    /** For @ref segment_kind::home, the place. */
    step_in place;

    /** For the other kinds, the number. */
    std::uint32_t number = 0;
};

/**
 A step that names a generated definition, `__schema<N>` or `__resource<N>`.

 @param kind Which of the two.
 @param number The N.
 @return The step.
*/
[[nodiscard]] constexpr segment definition_step(segment_kind kind, std::uint32_t number) noexcept {
    segment s;
    s.kind = kind;
    s.number = number;
    return s;
}

/**
 The analysis of the graph a node reaches.

 @tparam Traits The document's traits.
*/
template <traits Traits>
class reach_plan {
public:
    /** The document the plan reads. */
    using document = ir::basic_document<Traits>;

    /**
     Walks the graph from `root` and the nodes it refers to, and numbers what is extracted.

     @param doc The document, which the plan does not outlive.
     @param root The root of the output.
     @param scratch The resource every table allocates through; the plan's tables go back to it.
     @throws std::bad_alloc When `scratch` throws it; without exceptions, the program ends.
    */
    reach_plan(const document& doc, ir::node_id root, std::pmr::memory_resource& scratch)
        : doc_(doc),
          root_(root),
          root_resource_(doc.at(root).resource),
          scratch_(&scratch),
          nodes_(&scratch),
          order_(&scratch),
          work_(&scratch),
          fresh_(&scratch),
          pending_(&scratch),
          embedded_(&scratch),
          reserved_(&scratch) {
        nodes_.resize(doc.size());
        walk();
        number();
    }

    /** The root of the output. */
    [[nodiscard]] ir::node_id root() const noexcept { return root_; }

    /** The resource of the root: the output's own. */
    [[nodiscard]] ir::resource_id root_resource() const noexcept { return root_resource_; }

    /** What is known of `n`. */
    [[nodiscard]] const node_plan& of(ir::node_id n) const noexcept {
        return nodes_[static_cast<std::size_t>(n)];
    }

    /** The roots of the resources the output embeds, in order: `__resource<N>` for the Nth. */
    [[nodiscard]] std::span<const ir::node_id> embedded() const noexcept { return embedded_; }

    /**
     Whether `n` stays where it is, whatever reaches it: the root, and the root of any other
     resource.

     @param n The node.
     @return `true` for the output's root or the root of a resource that is not the output's.
    */
    [[nodiscard]] bool is_pinned(ir::node_id n) const noexcept {
        if (n == root_) {
            return true;
        }
        const ir::resource_id r = doc_.at(n).resource;
        return r != root_resource_ && doc_.resources()[static_cast<std::size_t>(r)].root == n;
    }

    /**
     The node a resource's extracted nodes go into: the output's root for the output's resource,
     the root of the resource for any other.

     @param n A node.
     @return The node whose `$defs` holds the extracted nodes of `n`'s resource.
    */
    [[nodiscard]] ir::node_id container_of(ir::node_id n) const noexcept {
        const ir::resource_id r = doc_.at(n).resource;
        return r == root_resource_ ? root_ : doc_.resources()[static_cast<std::size_t>(r)].root;
    }

    /**
     Appends the path of `n` as a JSON Pointer to `out`.

     @param n The node.
     @param absolute Whether it runs from the output's root, or only from the root of `n`'s
     resource.
     @param percent Whether each token is also percent-encoded, for a URI fragment.
     @param out The string appended to.
    */
    void write_pointer(ir::node_id n, bool absolute, bool percent, std::pmr::string& out) const {
        std::pmr::vector<segment> path(scratch_);
        collect(n, absolute, path);
        for (const segment& s : std::views::reverse(path)) {
            append(s, percent, out);
        }
    }

private:
    // The graph of the root, then of every node a reference leads to that it did not reach: a
    // node of the output's own resource is written under the definitions, the root of any other
    // resource is embedded.
    void walk() {
        start(root_, false);
        drain();
        // `pending_` grows while it is walked, which a range-for would not survive.
        for (std::size_t i = 0; i < pending_.size(); ++i) {  // NOLINT(modernize-loop-convert)
            const ir::node_id target = pending_[i];
            if (of(target).visited) {
                continue;
            }
            const bool own = doc_.at(target).resource == root_resource_;
            const ir::node_id entry = own ? target : container_of(target);
            if (!of(entry).visited) {
                start(entry, !own);
                drain();
            }
        }
    }

    // Starts a walk at `n`; the root of another resource is embedded, and numbered as such.
    void start(ir::node_id n, bool embedded) {
        node_plan& p = mutable_of(n);
        p.visited = true;
        work_.push_back(n);
        if (embedded && is_pinned(n)) {
            p.resource_number = static_cast<std::uint32_t>(embedded_.size());
            embedded_.push_back(n);
        }
    }

    // Walks in preorder, the first subschema of a node first, and records the order.
    void drain() {
        while (!work_.empty()) {
            const ir::node_id n = work_.back();
            work_.pop_back();
            order_.push_back(n);
            fresh_.clear();
            for_each_edge(doc_, n, [this, n](const edge& e) { follow(n, e); });
            work_.insert(work_.end(), fresh_.rbegin(), fresh_.rend());
        }
    }

    void follow(ir::node_id from, const edge& e) {
        if (e.target == ir::no_node) {
            return;
        }
        if (e.role == edge_role::reference) {
            mutable_of(e.target).ref_target = true;
        }
        if (e.role == edge_role::reference || e.role == edge_role::dynamic_target) {
            pending_.push_back(e.target);
            return;
        }
        node_plan& p = mutable_of(e.target);
        ++p.reaches;
        step_in place = e.place;
        place.parent = from;
        if (e.role == edge_role::defs_entry && p.defs_owner == ir::no_node) {
            p.defs_owner = from;
            p.defs_name = e.place.member;
            p.home = place;
            reserve_name(doc_.string(e.place.member));
        }
        if (!p.visited) {
            p.visited = true;
            if (p.defs_owner == ir::no_node) {
                p.home = place;
            }
            fresh_.push_back(e.target);
        }
    }

    // A definition named `__schema<N>` keeps the number from being generated again.
    void reserve_name(std::string_view name) {
        constexpr std::string_view prefix = "__schema";
        if (!name.starts_with(prefix)) {
            return;
        }
        name.remove_prefix(prefix.size());
        std::uint32_t value = 0;
        const char* end = name.data() + name.size();
        // NOLINTNEXTLINE(bugprone-suspicious-stringview-data-usage): `end` is the size.
        const auto read = std::from_chars(name.data(), end, value);
        if (read.ec == std::errc{} && read.ptr == end &&
            (name.size() == 1 || name.front() != '0')) {
            reserved_.push_back(value);
        }
    }

    [[nodiscard]] bool is_extracted(ir::node_id n, const node_plan& p) const noexcept {
        if (is_pinned(n) || p.defs_owner != ir::no_node) {
            return false;
        }
        const bool shared = p.reaches > 1 && doc_.at(n).kind == ir::node_kind::object;
        return p.ref_target || shared;
    }

    void number() {
        std::ranges::sort(reserved_);
        std::uint32_t next = 0;
        for (const ir::node_id n : order_) {
            node_plan& p = mutable_of(n);
            p.extracted = is_extracted(n, p);
            if (!p.extracted) {
                continue;
            }
            while (std::ranges::binary_search(reserved_, next)) {
                ++next;
            }
            p.number = next++;
            append_definition(container_of(n), n);
        }
    }

    void append_definition(ir::node_id container, ir::node_id n) {
        node_plan& c = mutable_of(container);
        if (c.last_definition == ir::no_node) {
            c.first_definition = n;
        } else {
            mutable_of(c.last_definition).next_definition = n;
        }
        c.last_definition = n;
    }

    // The path of `n`, from the last step to the first.
    void collect(ir::node_id n, bool absolute, std::pmr::vector<segment>& path) const {
        ir::node_id at = n;
        while (at != root_) {
            const node_plan& p = of(at);
            if (p.extracted) {
                path.push_back(definition_step(segment_kind::generated, p.number));
                if (!absolute) {
                    return;
                }
                at = container_of(at);
                continue;
            }
            if (is_pinned(at) && !absolute) {
                return;
            }
            if (p.resource_number != no_number) {
                path.push_back(definition_step(segment_kind::resource, p.resource_number));
                return;
            }
            if (p.home.parent == ir::no_node) {
                return;
            }
            path.push_back({.kind = segment_kind::home, .place = p.home});
            at = p.home.parent;
        }
    }

    void append_token(std::string_view token, bool percent, std::pmr::string& out) const {
        constexpr std::string_view hex = "0123456789ABCDEF";
        for (const char c : token) {
            if (c == '~' || c == '/') {
                out += c == '~' ? "~0" : "~1";
                continue;
            }
            const auto u = static_cast<unsigned char>(c);
            const bool plain =
                (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || (u >= '0' && u <= '9') ||
                std::string_view("-._!$&'()*+,;=:@").find(c) != std::string_view::npos;
            if (!percent || plain) {
                out += c;
                continue;
            }
            out += '%';
            out += hex[u >> 4U];
            out += hex[u & 0xFU];
        }
    }

    void append(const segment& s, bool percent, std::pmr::string& out) const {
        out += '/';
        if (s.kind != segment_kind::home) {
            out += "$defs/";
            out += s.kind == segment_kind::generated ? "__schema" : "__resource";
            out += std::to_string(s.number);
            return;
        }
        out += keyword_name(s.place.kind);
        if (s.place.form == token_form::member) {
            out += '/';
            append_token(doc_.string(s.place.member), percent, out);
        } else if (s.place.form == token_form::element) {
            out += '/';
            out += std::to_string(s.place.index);
        }
    }

    [[nodiscard]] node_plan& mutable_of(ir::node_id n) noexcept {
        return nodes_[static_cast<std::size_t>(n)];
    }

    const document& doc_;
    ir::node_id root_;
    ir::resource_id root_resource_;
    std::pmr::memory_resource* scratch_;
    std::pmr::vector<node_plan> nodes_;
    std::pmr::vector<ir::node_id> order_;
    std::pmr::vector<ir::node_id> work_;
    std::pmr::vector<ir::node_id> fresh_;
    std::pmr::vector<ir::node_id> pending_;
    std::pmr::vector<ir::node_id> embedded_;
    std::pmr::vector<std::uint32_t> reserved_;
};

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_EMITTER_REACH_HPP
