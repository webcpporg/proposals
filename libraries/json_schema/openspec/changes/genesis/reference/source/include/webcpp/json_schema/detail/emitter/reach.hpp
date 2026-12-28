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
 resource's `$defs` as `__schema<N>`, when it is a target, is reached more than once or has no
 place of its own, with exceptions for the roots and for nodes that already have a name.
 OpenAPI 3.0 also extracts a root that needs a reference because its location has to be in
 `components/schemas`. Every cycle crosses an extracted node or reaches a root or definition.
 A cycle entered from outside gives its first node two edges.

 A node has no place of its own when the walk first comes to it through a reference, as to a
 schema inside a keyword written as a plain value: the reference, `$ref` or `$dynamicRef`, then
 leads to its definition.

 @see "The emitter", in the guide.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_EMITTER_REACH_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_EMITTER_REACH_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/emitter/forms.hpp>
#include <webcpp/json_schema/ir/document.hpp>
#include <webcpp/json_schema/ir/ids.hpp>
#include <webcpp/json_schema/ir/keyword.hpp>
#include <webcpp/json_schema/ir/node.hpp>
#include <webcpp/json_schema/traits.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory_resource>
#include <optional>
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

/** The prefix of the definition for an extracted schema. */
inline constexpr std::string_view schema_definition_prefix = "__schema";

/** The prefix of the definition for an embedded resource. */
inline constexpr std::string_view resource_definition_prefix = "__resource";

/**
 Appends a generated definition name to a string of the emitter's scratch resource.

 @param out The string.
 @param prefix The kind of definition.
 @param number The decimal suffix.
*/
inline void append_definition_name(std::pmr::string& out, std::string_view prefix,
                                   std::uint32_t number) {
    std::array<char, 10> digits{};
    const char* end = std::to_chars(digits.data(), digits.data() + digits.size(), number).ptr;
    out += prefix;
    out.append(digits.data(), static_cast<std::size_t>(end - digits.data()));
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

    /** Whether the output puts the node's `$ref` first in an `allOf` array. */
    bool wraps_ref = false;

    /** Whether a plain anchor names it. */
    bool anchored = false;

    /** Whether it is written once under the definitions, as `__schema<number>` or as `component`.
     */
    bool extracted = false;

    /** Whether an extracted node keeps, among the components, the name it was read under. */
    bool named = false;

    /** That name, `Pet` for a schema read at `/components/schemas/Pet`. */
    ir::string_id component{};

    /** The node whose `$defs` named it first, or @ref ir::no_node when no `$defs` does. */
    ir::node_id defs_owner = ir::no_node;

    /** Its name in that `$defs`. */
    ir::string_id defs_name{};

    /** Where it is written in place, its index the one it has in the document. */
    step_in home;

    /** The N of `__schema<N>`, for an extracted node that has no name. */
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
    /** The components, and the name of one. */
    component,
};

/** One step of the path to a node in the output. */
struct segment {
    /** What it is. */
    segment_kind kind = segment_kind::home;

    /** For @ref segment_kind::home, the place; its member alone, for a component's name. */
    step_in place;

    /** For the generated kinds, the number. */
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

/** The step to the component `name`. */
[[nodiscard]] constexpr segment component_step(ir::string_id name) noexcept {
    segment s;
    s.kind = segment_kind::component;
    s.place.member = name;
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
     @param target The forms of the dialect written, which name the steps of a path.
     @param scratch The resource every table allocates through; the plan's tables go back to it.
     @throws std::bad_alloc When `scratch` throws it; without exceptions, the program ends.
    */
    reach_plan(const document& doc, ir::node_id root, const forms& target,
               std::pmr::memory_resource& scratch)
        : doc_(doc),
          forms_(target),
          root_(root),
          root_resource_(doc.at(root).resource),
          scratch_(&scratch),
          nodes_(&scratch),
          order_(&scratch),
          work_(&scratch),
          fresh_(&scratch),
          pending_(&scratch),
          embedded_(&scratch),
          reserved_schemas_(&scratch),
          reserved_resources_(&scratch),
          renamed_definitions_(&scratch),
          component_names_(&scratch) {
        nodes_.resize(doc.size());
        walk();
        number();
        wrap_references();
    }

    /** The root of the output. */
    [[nodiscard]] ir::node_id root() const noexcept { return root_; }

    /** The resource of the root: the output's own. */
    [[nodiscard]] ir::resource_id root_resource() const noexcept { return root_resource_; }

    /** What is known of `n`. */
    [[nodiscard]] const node_plan& of(ir::node_id n) const noexcept {
        return nodes_[static_cast<std::size_t>(n)];
    }

    /**
     The URI a node declares in the output: that of the resource it is the root of. The output's
     root declares its resource's too when an embedded resource refers back into it, but for
     OpenAPI 3.0, whose references name a component and no URI.

     @param n The node.
     @return The URI, or `""` for a node that declares none, or whose resource has only the default.
    */
    [[nodiscard]] std::string_view declared_uri(ir::node_id n) const {
        const ir::resource_id r = doc_.at(n).resource;
        const ir::resource& res = doc_.resources()[static_cast<std::size_t>(r)];
        const bool declares =
            r == root_resource_
                ? n == root_ && (res.root == n || (referred_back_ && !forms_.components()))
                : res.root == n;
        const std::string_view uri = declares ? doc_.string(res.uri) : std::string_view();
        return uri == default_base_uri ? std::string_view() : uri;
    }

    /** Whether a node of the output has `unevaluatedItems`, which tells what `contains` evaluates.
     */
    [[nodiscard]] bool tells_evaluated_items() const noexcept { return tells_evaluated_items_; }

    /** Whether the output writes definitions in `n`: its own, extracted nodes or resources. */
    [[nodiscard]] bool has_definitions(ir::node_id n) const noexcept {
        return doc_.find(n, ir::keyword_kind::defs) != nullptr ||
               of(n).first_definition != ir::no_node || (n == root_ && !embedded_.empty());
    }

    /** The roots of the resources the output embeds, in their order of first reach. */
    [[nodiscard]] std::span<const ir::node_id> embedded() const noexcept { return embedded_; }

    /**
     Whether a keyword has a form at this node.

     @param n The node that holds the keyword.
     @param kind Its kind.
     @return Whether the form exists and keeps the keyword's scope in the target.
    */
    [[nodiscard]] bool supports(ir::node_id n, ir::keyword_kind kind) const noexcept {
        if (!forms_.components()) {
            return forms_.supports(kind);
        }
        using k = ir::keyword_kind;
        if (kind == k::items) {
            return doc_.find(n, k::prefix_items) == nullptr;
        }
        if (kind == k::additional_properties) {
            const auto* patterns = doc_.find(n, k::pattern_properties);
            const auto* entries =
                std::get_if<ir::named_subschemas>(patterns == nullptr ? nullptr : &patterns->data);
            if (entries != nullptr && entries->entries.count != 0) {
                const auto* additional = doc_.find(n, k::additional_properties);
                const auto* schema =
                    std::get_if<ir::subschema>(additional == nullptr ? nullptr : &additional->data);
                return schema != nullptr &&
                       doc_.at(schema->schema).kind == ir::node_kind::always_valid;
            }
        }
        return forms_.supports(kind);
    }

    /**
     Gets the generated number for a root definition whose name OpenAPI cannot use.

     @param name The original name.
     @return The N of `__schema<N>`, or @ref no_number when the name is kept.
    */
    [[nodiscard]] std::uint32_t component_number(ir::string_id name) const noexcept {
        const auto it =
            std::ranges::lower_bound(renamed_definitions_, name, {}, &renamed_definition::name);
        return it != renamed_definitions_.end() && it->name == name ? it->number : no_number;
    }

    /**
     The index a subschema has in an output array, accounting for a prepended `$ref`.

     @param parent The node that holds the array.
     @param kind The kind of the array's keyword.
     @param index The subschema's index in the IR.
     @return The subschema's index in the emitted array.
    */
    [[nodiscard]] std::uint32_t output_index(ir::node_id parent, ir::keyword_kind kind,
                                             std::uint32_t index) const noexcept {
        return kind == ir::keyword_kind::all_of && of(parent).wraps_ref ? index + 1 : index;
    }

    /**
     Whether `n` keeps its resource location under the ordinary extraction rule.
     OpenAPI 3.0 has a separate extraction rule for the selected root.

     @param n The node.
     @return `true` for the output's root or for a resource root in a JSON Schema target.
    */
    [[nodiscard]] bool is_pinned(ir::node_id n) const noexcept {
        if (n == root_) {
            return true;
        }
        return !forms_.components() && is_resource_root(n);
    }

    /**
     The node a resource's extracted nodes go into: the output's root for the output's resource,
     the root of the resource for any other; the output's root for all, when the target has
     components.

     @param n A node.
     @return The node whose definitions hold the extracted nodes of `n`'s resource.
    */
    [[nodiscard]] ir::node_id container_of(ir::node_id n) const noexcept {
        const ir::resource_id r = doc_.at(n).resource;
        if (r == root_resource_ || forms_.components()) {
            return root_;
        }
        return doc_.resources()[static_cast<std::size_t>(r)].root;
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
    struct renamed_definition {
        ir::string_id name{};
        std::uint32_t number = no_number;
    };

    // A claim to a component's name: of a definition of the root, which has no node here, or of a
    // node. The first in the order of the names, then of the ranks, has it.
    struct component_claim {
        ir::string_id name{};
        std::uint32_t rank = 0;
        ir::node_id node = ir::no_node;

        friend constexpr bool operator<(const component_claim& a,
                                        const component_claim& b) noexcept {
            return a.name != b.name ? a.name < b.name : a.rank < b.rank;
        }
    };

    // OpenAPI 3.0 component keys follow [A-Za-z0-9._-]+.
    [[nodiscard]] static bool component_name_is_valid(std::string_view name) noexcept {
        return !name.empty() && std::ranges::all_of(name, [](char c) {
            return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
                   c == '.' || c == '_' || c == '-';
        });
    }

    // Whether `n` is the root of a resource that is not the output's.
    [[nodiscard]] bool is_resource_root(ir::node_id n) const noexcept {
        const ir::resource_id r = doc_.at(n).resource;
        return r != root_resource_ && doc_.resources()[static_cast<std::size_t>(r)].root == n;
    }

    // The graph of the root, then of every node a reference leads to that it did not reach. The
    // root of a resource other than the output's is embedded; a target the walks still do not
    // reach, in any resource, is walked on its own, which leaves it no place but a definition.
    void walk() {
        start(root_);
        drain();
        // `pending_` grows while it is walked, which a range-for would not survive.
        for (std::size_t i = 0; i < pending_.size(); ++i) {  // NOLINT(modernize-loop-convert)
            const ir::node_id target = pending_[i];
            if (doc_.at(target).resource != root_resource_) {
                const ir::node_id entry = resource_root(target);
                if (!of(entry).visited && !(entry != target && is_no_component(entry))) {
                    embedded_.push_back(entry);
                    start(entry);
                    drain();
                }
            }
            if (!of(target).visited) {
                start(target);
                drain();
            }
        }
    }

    // Whether the resource root `entry`, which the reference that led to it does not target, is
    // left out of the components: that of a whole OpenAPI document says nothing, and no reference
    // targets it. JSON Schema has it for the `$id` and the definitions it holds.
    [[nodiscard]] bool is_no_component(ir::node_id entry) const noexcept {
        return forms_.components() && doc_.keywords(entry).empty();
    }

    [[nodiscard]] ir::node_id resource_root(ir::node_id n) const noexcept {
        return doc_.resources()[static_cast<std::size_t>(doc_.at(n).resource)].root;
    }

    void start(ir::node_id n) {
        mutable_of(n).visited = true;
        work_.push_back(n);
    }

    // OpenAPI wraps whenever siblings would be emitted, so annotations and drop reports
    // belong to a Schema Object themselves. Drafts 4 to 7 wrap for what asserts, and for the ids
    // a `$ref` would hide: the node's own, its anchor's, and those inside its definitions.
    [[nodiscard]] bool wraps_reference(ir::node_id n, bool ids_inside) const {
        bool has_ref = false;
        bool has_sibling = !forms_.components() && (of(n).anchored || !declared_uri(n).empty() ||
                                                    (ids_inside && has_definitions(n)));
        for (const ir::keyword& kw : doc_.keywords(n)) {
            using k = ir::keyword_kind;
            if (kw.kind == k::ref) {
                has_ref = true;
            } else if (forms_.components()) {
                has_sibling = has_sibling || (kw.kind != k::defs && kw.kind != k::ignored);
            } else {
                has_sibling = has_sibling || !is_annotation(kw.kind);
            }
        }
        return has_ref && has_sibling;
    }

    // Decides, once the output's ids and definitions are known, which references are wrapped.
    void wrap_references() {
        if (!forms_.ref_hides_siblings()) {
            return;
        }
        bool ids_inside =
            std::ranges::any_of(order_, [this](ir::node_id n) { return is_resource_root(n); });
        for (const ir::anchor& a : doc_.anchors()) {
            if (!a.dynamic && of(a.target).visited) {
                mutable_of(a.target).anchored = true;
                ids_inside = true;
            }
        }
        for (const ir::node_id n : order_) {
            mutable_of(n).wraps_ref = wraps_reference(n, ids_inside);
        }
    }

    // Walks in preorder, the first subschema of a node first, and records the order.
    void drain() {
        while (!work_.empty()) {
            const ir::node_id n = work_.back();
            work_.pop_back();
            order_.push_back(n);
            tells_evaluated_items_ = tells_evaluated_items_ ||
                                     doc_.find(n, ir::keyword_kind::unevaluated_items) != nullptr;
            fresh_.clear();
            for_each_edge(doc_, n, [this, n](const edge& e) { follow(n, e); });
            work_.insert(work_.end(), fresh_.rbegin(), fresh_.rend());
        }
    }

    // Keeps the name of an entry of the `$defs` of `from` from what is generated or, at the root,
    // read elsewhere; one that OpenAPI 3.0 cannot use is replaced.
    void claim_definition_name(ir::node_id from, ir::string_id member) {
        const std::string_view name = doc_.string(member);
        reserve_name(name, schema_definition_prefix, reserved_schemas_);
        if (from != root_) {
            return;
        }
        reserve_name(name, resource_definition_prefix, reserved_resources_);
        if (!forms_.components()) {
            return;
        }
        component_names_.push_back({.name = member});
        if (!component_name_is_valid(name)) {
            renamed_definitions_.push_back({.name = member});
        }
    }

    void follow(ir::node_id from, const edge& e) {
        if (e.target == ir::no_node || (forms_.components() && !supports(from, e.place.kind))) {
            return;
        }
        // OpenAPI 3.0 has components, not definitions, and keeps those of the root only.
        if (e.role == edge_role::defs_entry && forms_.components() && from != root_) {
            return;
        }
        if (e.role == edge_role::reference) {
            mutable_of(e.target).ref_target = true;
        }
        if (e.role != edge_role::child && e.role != edge_role::defs_entry) {
            const ir::resource_id there = doc_.at(e.target).resource;
            referred_back_ =
                referred_back_ || (there == root_resource_ && doc_.at(from).resource != there);
        }
        if (e.role == edge_role::reference || e.role == edge_role::dynamic_target) {
            pending_.push_back(e.target);
            return;
        }
        node_plan& p = mutable_of(e.target);
        ++p.reaches;
        step_in place = e.place;
        place.parent = from;
        if (e.role == edge_role::defs_entry) {
            claim_definition_name(from, place.member);
            if (p.defs_owner == ir::no_node) {
                p.defs_owner = from;
                p.defs_name = place.member;
                p.home = place;
            }
        }
        if (!p.visited) {
            p.visited = true;
            if (p.defs_owner == ir::no_node) {
                p.home = place;
            }
            fresh_.push_back(e.target);
        }
    }

    // The writer uses whole decimal numbers without leading zeroes in generated names.
    static void reserve_name(std::string_view name, std::string_view prefix,
                             std::pmr::vector<std::uint32_t>& reserved) {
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
            reserved.push_back(value);
        }
    }

    [[nodiscard]] static std::uint32_t next_number(std::span<const std::uint32_t> reserved,
                                                   std::uint32_t& next) noexcept {
        while (std::ranges::binary_search(reserved, next)) {
            ++next;
        }
        return next++;
    }

    [[nodiscard]] bool is_extracted(ir::node_id n, const node_plan& p) const noexcept {
        if (forms_.components() && n == root_) {
            return p.ref_target || p.reaches != 0;
        }
        if (is_pinned(n) || p.defs_owner != ir::no_node || p.resource_number != no_number) {
            return false;
        }
        const bool shared =
            p.reaches > 1 && (forms_.components() || doc_.at(n).kind == ir::node_kind::object);
        return p.ref_target || shared || p.home.parent == ir::no_node;
    }

    // The name a node was read under in a whole OpenAPI document, or nothing: the member of
    // `/components/schemas` its pointer names, which is a keyword's place in no dialect.
    [[nodiscard]] std::optional<ir::string_id> name_as_read(ir::node_id n) const {
        std::array<ir::string_id, 3> names{};
        ir::pointer_id at = doc_.at(n).pointer;
        for (ir::string_id& name : std::views::reverse(names)) {
            if (at == ir::empty_pointer) {
                return std::nullopt;
            }
            const ir::pointer_step& step = doc_.step(at);
            if (step.element) {
                return std::nullopt;
            }
            name = step.name;
            at = step.parent;
        }
        const bool among_schemas = at == ir::empty_pointer &&
                                   doc_.string(names[0]) == "components" &&
                                   doc_.string(names[1]) == "schemas";
        return among_schemas ? std::optional(names[2]) : std::nullopt;
    }

    // Among the components, an extracted node keeps the name it was read under, when OpenAPI 3.0
    // allows it, no definition of the root has it and no node before it does.
    void name_components() {
        if (!forms_.components()) {
            return;
        }
        std::uint32_t rank = 0;
        for (const ir::node_id n : order_) {
            ++rank;
            const auto name = name_as_read(n);
            if (name && is_extracted(n, of(n)) && component_name_is_valid(doc_.string(*name))) {
                component_names_.push_back({.name = *name, .rank = rank, .node = n});
            }
        }
        std::ranges::sort(component_names_, std::less<>());
        const component_claim* before = nullptr;
        for (const component_claim& claim : component_names_) {
            const bool first = before == nullptr || before->name != claim.name;
            before = &claim;
            if (!first || claim.node == ir::no_node) {
                continue;
            }
            node_plan& p = mutable_of(claim.node);
            p.named = true;
            p.component = claim.name;
            const std::string_view name = doc_.string(claim.name);
            reserve_name(name, schema_definition_prefix, reserved_schemas_);
            reserve_name(name, resource_definition_prefix, reserved_resources_);
        }
    }

    void number() {
        name_components();
        std::ranges::sort(reserved_resources_);
        std::uint32_t next_resource = 0;
        for (const ir::node_id n : embedded_) {
            mutable_of(n).resource_number = next_number(reserved_resources_, next_resource);
        }

        std::ranges::sort(reserved_schemas_);
        std::uint32_t next_schema = 0;
        for (renamed_definition& def : renamed_definitions_) {
            def.number = next_number(reserved_schemas_, next_schema);
        }
        std::ranges::sort(renamed_definitions_, {}, &renamed_definition::name);
        for (const ir::node_id n : order_) {
            node_plan& p = mutable_of(n);
            p.extracted = is_extracted(n, p);
            if (!p.extracted) {
                continue;
            }
            if (!p.named) {
                p.number = next_number(reserved_schemas_, next_schema);
            }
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
        for (;;) {
            const node_plan& p = of(at);
            if (p.extracted) {
                path.push_back(p.named ? component_step(p.component)
                                       : definition_step(segment_kind::generated, p.number));
                if (!absolute || forms_.components()) {
                    return;
                }
                at = container_of(at);
                continue;
            }
            if (at == root_) {
                return;
            }
            if (p.resource_number != no_number && (absolute || forms_.components())) {
                path.push_back(definition_step(segment_kind::resource, p.resource_number));
                return;
            }
            if (is_pinned(at) && !absolute) {
                return;
            }
            if (p.home.parent == ir::no_node) {
                return;
            }
            path.push_back({.kind = segment_kind::home, .place = p.home});
            if (forms_.components() && p.home.kind == ir::keyword_kind::defs) {
                return;
            }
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
        const bool in_components = forms_.components();
        out += '/';
        if (s.kind != segment_kind::home) {
            out += in_components ? "components/schemas" : forms_.defs_name();
            out += '/';
            if (s.kind == segment_kind::component) {
                append_token(doc_.string(s.place.member), percent, out);
                return;
            }
            append_definition_name(out,
                                   s.kind == segment_kind::generated ? schema_definition_prefix
                                                                     : resource_definition_prefix,
                                   s.number);
            return;
        }
        if (in_components && s.place.kind == ir::keyword_kind::defs) {
            out += "components/schemas/";
            const auto number = component_number(s.place.member);
            if (number == no_number) {
                append_token(doc_.string(s.place.member), percent, out);
            } else {
                append_definition_name(out, schema_definition_prefix, number);
            }
            return;
        }
        const bool beside = doc_.find(s.place.parent, ir::keyword_kind::prefix_items) != nullptr;
        out += forms_.name(s.place.kind, beside);
        if (s.place.form == token_form::member) {
            out += '/';
            append_token(doc_.string(s.place.member), percent, out);
        } else if (s.place.form == token_form::element) {
            out += '/';
            out += std::to_string(output_index(s.place.parent, s.place.kind, s.place.index));
        }
    }

    [[nodiscard]] node_plan& mutable_of(ir::node_id n) noexcept {
        return nodes_[static_cast<std::size_t>(n)];
    }

    const document& doc_;
    forms forms_;
    ir::node_id root_;
    ir::resource_id root_resource_;
    // Whether a node of another resource refers to one of the output's.
    bool referred_back_ = false;
    bool tells_evaluated_items_ = false;
    std::pmr::memory_resource* scratch_;
    std::pmr::vector<node_plan> nodes_;
    std::pmr::vector<ir::node_id> order_;
    std::pmr::vector<ir::node_id> work_;
    std::pmr::vector<ir::node_id> fresh_;
    std::pmr::vector<ir::node_id> pending_;
    std::pmr::vector<ir::node_id> embedded_;
    std::pmr::vector<std::uint32_t> reserved_schemas_;
    std::pmr::vector<std::uint32_t> reserved_resources_;
    std::pmr::vector<renamed_definition> renamed_definitions_;
    std::pmr::vector<component_claim> component_names_;
};

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_EMITTER_REACH_HPP
