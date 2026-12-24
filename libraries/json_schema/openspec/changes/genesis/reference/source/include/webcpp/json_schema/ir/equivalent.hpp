// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The structural equivalence of two IR graphs, modulo the emitter's own rewrites: what a schema
 emitted into its own dialect and loaded again must keep.

 @see "The IR", in the guide.
*/
#ifndef WEBCPP_JSON_SCHEMA_IR_EQUIVALENT_HPP
#define WEBCPP_JSON_SCHEMA_IR_EQUIVALENT_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/json/equal.hpp>
#include <webcpp/json_schema/detail/memory/inline_stack.hpp>
#include <webcpp/json_schema/detail/numbers/compare.hpp>
#include <webcpp/json_schema/detail/numbers/decompose.hpp>
#include <webcpp/json_schema/dialects/dialect.hpp>
#include <webcpp/json_schema/ir/document.hpp>
#include <webcpp/json_schema/ir/ids.hpp>
#include <webcpp/json_schema/ir/keyword.hpp>
#include <webcpp/json_schema/ir/node.hpp>
#include <webcpp/json_schema/traits.hpp>

#include <boost/container_hash/hash.hpp>
#include <boost/unordered/unordered_flat_map.hpp>
#include <boost/unordered/unordered_flat_set.hpp>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <memory_resource>
#include <optional>
#include <set>
#include <span>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace webcpp::json_schema::detail {

/** One keyword as the comparison reads it: its kind, the name that tells it apart, what it holds.
 */
struct comparable_keyword {
    /** The kind; `ref` for an `allOf` of one node (rule 3). */
    ir::keyword_kind kind = ir::keyword_kind::unknown;

    /** The name, for the kinds `unknown` and `user`, which names tell apart; else empty. */
    std::string_view name;

    /** Whether it was read from an `allOf` of one, so that a plain `ref` sorts before it. */
    bool derived = false;

    /** What it holds. */
    ir::payload data;
};

/**
 The immutable outermost bindings on paths through one IR.

 An empty scope can acquire bindings. A null scope denotes a structural walk of a shadowed
 initial target.
*/
class equivalence_scopes {
public:
    /** A dynamic anchor's name and the node it is bound to. */
    using binding = std::pair<ir::string_id, ir::node_id>;
    /** The bindings of a path, sorted by name. */
    using bindings = std::pmr::vector<binding>;
    /** A path's interned bindings, or null for a structural walk. */
    using scope = const bindings*;

    /** The scopes of an IR whose anchors are `anchors`, held in `scratch`. */
    equivalence_scopes(std::span<const ir::anchor> anchors, std::pmr::memory_resource& scratch)
        : anchors_(&scratch),
          scopes_(&scratch),
          entries_(&scratch),
          empty_(&scratch),
          merged_(&scratch) {
        for (const ir::anchor& a : anchors) {
            if (a.dynamic) {
                anchors_.push_back(a);
            }
        }
        std::ranges::sort(anchors_, {},
                          [](const ir::anchor& a) { return std::pair{a.resource, a.name}; });
    }

    /** The scope that binds nothing. */
    [[nodiscard]] scope empty() const noexcept { return &empty_; }

    /** The scope of a path in `inherited` that enters `resource`, an outer binding kept. */
    [[nodiscard]] scope enter(scope inherited, ir::resource_id resource) {
        if (inherited == nullptr || anchors_.empty()) {
            return inherited;
        }
        const auto [at, inserted] =
            entries_.try_emplace(scope_entry{inherited, resource}, inherited);
        if (inserted) {
            const auto local =
                std::ranges::equal_range(anchors_, resource, {}, &ir::anchor::resource);
            if (!local.empty()) {
                at->second = merge(*inherited, local);
            }
        }
        return at->second;
    }

    /** The node `ref` leads to under the bindings `in`, its initial target when none binds it. */
    [[nodiscard]] static ir::node_id resolve(const ir::dynamic_reference& ref, const bindings& in) {
        const auto at = std::ranges::lower_bound(in, ref.anchor, {}, &binding::first);
        return at != in.end() && at->first == ref.anchor ? at->second : ref.initial_target;
    }

private:
    using scope_entry = std::pair<scope, ir::resource_id>;

    // Merge sorted bindings with the outer scope taking precedence. Intern the result so a
    // path that revisits resources with the same bindings reaches a state already seen.
    [[nodiscard]] scope merge(const bindings& inherited, std::span<const ir::anchor> local) {
        merged_.clear();
        auto outer = inherited.begin();
        for (const ir::anchor& a : local) {
            while (outer != inherited.end() && outer->first < a.name) {
                merged_.push_back(*outer++);
            }
            if (outer != inherited.end() && outer->first == a.name) {
                merged_.push_back(*outer++);
            } else {
                merged_.emplace_back(a.name, a.target);
            }
        }
        merged_.insert(merged_.end(), outer, inherited.end());
        if (merged_.size() == inherited.size()) {
            return &inherited;
        }
        auto at = scopes_.lower_bound(merged_);
        if (at == scopes_.end() || merged_ < *at) {
            at = scopes_.emplace_hint(at, merged_);
        }
        return &*at;
    }

    std::pmr::vector<ir::anchor> anchors_;
    std::pmr::set<bindings> scopes_;
    boost::unordered_flat_map<scope_entry, scope, boost::hash<scope_entry>, std::equal_to<>,
                              std::pmr::polymorphic_allocator<std::pair<const scope_entry, scope>>>
        entries_;
    bindings empty_;
    bindings merged_;
};

/** Two nodes still to compare, one of each document. */
struct node_pair {
    /** The node of the first document. */
    ir::node_id left{};

    /** The node of the second document. */
    ir::node_id right{};

    /** The outermost bindings after entering the first node's resource. */
    equivalence_scopes::scope left_scope = nullptr;

    /** The outermost bindings after entering the second node's resource. */
    equivalence_scopes::scope right_scope = nullptr;
};

/**
 Whether the comparison reads a kind: `defs` is not (rule 1, only what the root reaches is), and
 `ignored` is not (rule 4).

 @param kind The kind.
 @return `false` for `defs` and `ignored`.
*/
constexpr bool is_comparable(ir::keyword_kind kind) noexcept {
    return kind != ir::keyword_kind::defs && kind != ir::keyword_kind::ignored;
}

/**
 Whether one comparable keyword goes before another: by kind, then by name, then a plain `ref`
 before one read from an `allOf`.

 @param l The first keyword.
 @param r The second.
 @return `true` when `l` goes first.
*/
inline bool keyword_before(const comparable_keyword& l, const comparable_keyword& r) noexcept {
    return std::tie(l.kind, l.name, l.derived) < std::tie(r.kind, r.name, r.derived);
}

/**
 The comparison of two documents, by one walk over the pairs of nodes it reaches.

 @tparam Traits The traits of both documents.
*/
template <traits Traits>
class equivalence {
public:
    /** The documents' type. */
    using document = ir::basic_document<Traits>;

    /**
     A comparison of two documents.

     @param a The first document, which the caller keeps alive and checked.
     @param b The second document, the same.
     @param scratch The resource every table of the walk allocates through.
    */
    equivalence(const document& a, const document& b, std::pmr::memory_resource& scratch)
        : a_(a),
          b_(b),
          scratch_(scratch),
          a_scopes_(a.anchors(), scratch),
          b_scopes_(b.anchors(), scratch),
          assumed_(&scratch),
          work_(std::pmr::polymorphic_allocator<node_pair>(&scratch)) {}

    /**
     Whether the graphs two nodes reach are equivalent.

     @param a_root A node of the first document.
     @param b_root A node of the second.
     @return `true` when they are.
     @throws std::bad_alloc When the scratch resource throws it; without exceptions, the program
     ends.
    */
    [[nodiscard]] bool run(ir::node_id a_root, ir::node_id b_root) {
        push({
            .left = a_root,
            .right = b_root,
            .left_scope = a_scopes_.empty(),
            .right_scope = b_scopes_.empty(),
        });
        while (!work_.empty()) {
            current_ = work_.back();
            work_.pop_back();
            if (!assumed_
                     .emplace(current_.left, current_.right, current_.left_scope,
                              current_.right_scope)
                     .second) {
                continue;
            }
            if (!same_node(current_)) {
                return false;
            }
        }
        return true;
    }

private:
    using keyword_list = inline_stack<comparable_keyword, 12>;
    template <class Entry>
    using entry_list = inline_stack<Entry, 16>;
    using scope = equivalence_scopes::scope;
    using state_key = std::tuple<ir::node_id, ir::node_id, scope, scope>;

    // The one comparable keyword of a node, or nullptr when it has none or several.
    static const ir::keyword* sole_keyword(const document& d, ir::node_id id) {
        if (d.at(id).kind != ir::node_kind::object) {
            return nullptr;
        }
        const ir::keyword* only = nullptr;
        for (const ir::keyword& kw : d.keywords(id)) {
            if (!is_comparable(kw.kind)) {
                continue;
            }
            if (only != nullptr) {
                return nullptr;
            }
            only = &kw;
        }
        return only;
    }

    // The child of an `allOf` of one node (rule 3).
    static std::optional<ir::node_id> singleton_child(const document& d, const ir::keyword& kw) {
        const auto* list = std::get_if<ir::subschema_list>(&kw.data);
        if (kw.kind != ir::keyword_kind::all_of || list == nullptr) {
            return std::nullopt;
        }
        const std::span<const ir::node_id> nodes = d.nodes(list->nodes);
        return nodes.size() == 1 ? std::optional(nodes.front()) : std::nullopt;
    }

    // Where a transparent node leads: the target of a lone `ref` or the child of a lone
    // singleton `allOf`.
    static std::optional<ir::node_id> lone_target(const document& d, ir::node_id id) {
        const ir::keyword* only = sole_keyword(d, id);
        if (only == nullptr) {
            return std::nullopt;
        }
        if (const auto* ref = std::get_if<ir::reference>(&only->data)) {
            return ref->target;
        }
        return singleton_child(d, *only);
    }

    // Follow transparent edges, entering the resource of each node along the way. A chain
    // that loops is compared from its entry node and scope.
    std::pair<ir::node_id, scope> through(const document& d, equivalence_scopes& scopes,
                                          ir::node_id id, scope inherited) {
        const scope first = scopes.enter(inherited, d.at(id).resource);
        std::optional<ir::node_id> next = lone_target(d, id);
        if (!next) {
            return {id, first};
        }
        boost::unordered_flat_set<ir::node_id, boost::hash<ir::node_id>, std::equal_to<>,
                                  std::pmr::polymorphic_allocator<ir::node_id>>
            seen(&scratch_);
        seen.insert(id);
        ir::node_id at = id;
        scope context = first;
        while (next && seen.insert(*next).second) {
            at = *next;
            context = scopes.enter(context, d.at(at).resource);
            next = lone_target(d, at);
        }
        return next ? std::pair{id, first} : std::pair{at, context};
    }

    void push(node_pair p) {
        std::tie(p.left, p.left_scope) = through(a_, a_scopes_, p.left, p.left_scope);
        std::tie(p.right, p.right_scope) = through(b_, b_scopes_, p.right, p.right_scope);
        work_.push_back(p);
    }

    void push(ir::node_id left, ir::node_id right) {
        push({
            .left = left,
            .right = right,
            .left_scope = current_.left_scope,
            .right_scope = current_.right_scope,
        });
    }

    static comparable_keyword read(const document& d, const ir::keyword& kw) {
        if (const auto child = singleton_child(d, kw)) {
            return {
                .kind = ir::keyword_kind::ref,
                .name = {},
                .derived = true,
                .data = ir::reference{.target = *child, .uri = {}},
            };
        }
        const bool named =
            kw.kind == ir::keyword_kind::unknown || kw.kind == ir::keyword_kind::user;
        return {
            .kind = kw.kind,
            .name = named ? d.string(kw.name) : std::string_view{},
            .derived = false,
            .data = kw.data,
        };
    }

    static bool holds_array(const ir::keyword& kw) noexcept {
        const auto* types = std::get_if<ir::types>(&kw.data);
        return types != nullptr && types->set.contains(ir::type_set::array);
    }

    // Whether `kw`, a keyword of the node `id`, is the empty `items` that the emitter supplies
    // beside the `type` of an array of OpenAPI 3.0 (rule 5).
    static bool is_supplied(const document& d, ir::node_id id, const ir::keyword& kw) {
        const auto* items = std::get_if<ir::subschema>(&kw.data);
        const ir::resource& in = d.resources()[static_cast<std::size_t>(d.at(id).resource)];
        if (kw.kind != ir::keyword_kind::items || items == nullptr ||
            in.source_dialect != dialect::openapi3_0) {
            return false;
        }
        return d.at(items->schema).kind == ir::node_kind::object &&
               std::ranges::none_of(d.keywords(items->schema), is_comparable, &ir::keyword::kind) &&
               std::ranges::any_of(d.keywords(id), holds_array);
    }

    // The comparable keywords of a node, sorted: their order is not compared (rules 1, 4 and 5).
    static void list_keywords(const document& d, ir::node_id id, keyword_list& out) {
        for (const ir::keyword& kw : d.keywords(id)) {
            if (is_comparable(kw.kind) && !is_supplied(d, id, kw)) {
                out.push_back(read(d, kw));
            }
        }
        std::ranges::sort(out, keyword_before);
    }

    [[nodiscard]] bool same_node(const node_pair& p) {
        if (a_.at(p.left).kind != b_.at(p.right).kind) {
            return false;
        }
        if (a_.at(p.left).kind != ir::node_kind::object) {
            return true;
        }
        const std::pmr::polymorphic_allocator<comparable_keyword> alloc(&scratch_);
        keyword_list left(alloc);
        keyword_list right(alloc);
        list_keywords(a_, p.left, left);
        list_keywords(b_, p.right, right);
        return std::ranges::equal(
            left, right, [this](const comparable_keyword& l, const comparable_keyword& r) {
                return l.kind == r.kind && l.name == r.name && same_data(l.data, r.data);
            });
    }

    [[nodiscard]] bool same_data(const ir::payload& l, const ir::payload& r) {
        return std::visit(
            [&](const auto& x) {
                const auto* y = std::get_if<std::remove_cvref_t<decltype(x)>>(&r);
                return y != nullptr && same(x, *y);
            },
            l);
    }

    template <class Entry>
    entry_list<Entry> by_name(const document& d, std::span<const Entry> entries) {
        const std::pmr::polymorphic_allocator<Entry> alloc(&scratch_);
        entry_list<Entry> sorted(entries.begin(), entries.end(), alloc);
        std::ranges::sort(sorted, [&d](const Entry& l, const Entry& r) {
            return d.string(l.name) < d.string(r.name);
        });
        return sorted;
    }

    // Subschemas side by side, pushed to be compared.
    [[nodiscard]] bool same_nodes(std::span<const ir::node_id> l, std::span<const ir::node_id> r) {
        if (l.size() != r.size()) {
            return false;
        }
        for (std::size_t i = 0; i < l.size(); ++i) {
            push(l[i], r[i]);
        }
        return true;
    }

    [[nodiscard]] bool same_strings(std::span<const ir::string_id> l,
                                    std::span<const ir::string_id> r) const {
        return std::ranges::equal(l, r, [this](ir::string_id x, ir::string_id y) {
            return a_.string(x) == b_.string(y);
        });
    }

    [[nodiscard]] static bool same([[maybe_unused]] std::monostate l,
                                   [[maybe_unused]] std::monostate r) noexcept {
        return true;
    }

    [[nodiscard]] bool same(const ir::subschema& l, const ir::subschema& r) {
        push(l.schema, r.schema);
        return true;
    }

    [[nodiscard]] bool same(const ir::subschema_list& l, const ir::subschema_list& r) {
        return same_nodes(a_.nodes(l.nodes), b_.nodes(r.nodes));
    }

    // Named subschemas are compared by name: the order of members is not.
    [[nodiscard]] bool same(const ir::named_subschemas& l, const ir::named_subschemas& r) {
        const auto left = by_name<ir::named_subschema>(a_, a_.entries(l.entries));
        const auto right = by_name<ir::named_subschema>(b_, b_.entries(r.entries));
        if (left.size() != right.size()) {
            return false;
        }
        for (std::size_t i = 0; i < left.size(); ++i) {
            if (a_.string(left[i].name) != b_.string(right[i].name)) {
                return false;
            }
            push(left[i].schema, right[i].schema);
        }
        return true;
    }

    // The URI as written is not compared: the node it resolves to is.
    [[nodiscard]] bool same(const ir::reference& l, const ir::reference& r) {
        push(l.target, r.target);
        return true;
    }

    [[nodiscard]] bool same(const ir::dynamic_reference& l, const ir::dynamic_reference& r) {
        if (l.form != r.form || l.bookended != r.bookended ||
            a_.string(l.anchor) != b_.string(r.anchor)) {
            return false;
        }
        if (!l.bookended || current_.left_scope == nullptr) {
            push(l.initial_target, r.initial_target);
            return true;
        }
        const ir::node_id left = equivalence_scopes::resolve(l, *current_.left_scope);
        const ir::node_id right = equivalence_scopes::resolve(r, *current_.right_scope);
        if (left != l.initial_target || right != r.initial_target) {
            // Keep the initial targets' structure without adding their bindings to this call.
            push({.left = l.initial_target, .right = r.initial_target});
        }
        push(left, right);
        return true;
    }

    [[nodiscard]] static bool same(const ir::types& l, const ir::types& r) noexcept {
        return l.set.bits == r.set.bits && l.integer_by_value == r.integer_by_value;
    }

    [[nodiscard]] bool same(const ir::constant& l, const ir::constant& r) {
        return equal(a_.value(l.value), b_.value(r.value), scratch_);
    }

    [[nodiscard]] bool same(const ir::constants& l, const ir::constants& r) {
        const std::span<const ir::value_id> left = a_.values(l.values);
        const std::span<const ir::value_id> right = b_.values(r.values);
        return std::ranges::equal(left, right, [this](ir::value_id x, ir::value_id y) {
            return equal(a_.value(x), b_.value(y), scratch_);
        });
    }

    [[nodiscard]] bool same(const ir::bound& l, const ir::bound& r) const {
        const decomposed x = decompose(a_.number(l.value));
        const decomposed y = decompose(b_.number(r.value));
        return compare(x, y) == 0;
    }

    [[nodiscard]] static bool same(const ir::count& l, const ir::count& r) noexcept {
        return l.value == r.value;
    }

    [[nodiscard]] bool same(const ir::text& l, const ir::text& r) const {
        return a_.string(l.value) == b_.string(r.value);
    }

    [[nodiscard]] bool same(const ir::format_payload& l, const ir::format_payload& r) const {
        return l.assertion == r.assertion && a_.string(l.name) == b_.string(r.name);
    }

    [[nodiscard]] bool same(const ir::names& l, const ir::names& r) const {
        return same_strings(a_.strings(l.strings), b_.strings(r.strings));
    }

    // Dependencies are compared by property, as named subschemas are.
    [[nodiscard]] bool same(const ir::dependencies& l, const ir::dependencies& r) {
        const auto left = by_name<ir::dependency>(a_, a_.dependencies(l.entries));
        const auto right = by_name<ir::dependency>(b_, b_.dependencies(r.entries));
        if (left.size() != right.size()) {
            return false;
        }
        for (std::size_t i = 0; i < left.size(); ++i) {
            if (a_.string(left[i].name) != b_.string(right[i].name) ||
                !same_strings(a_.strings(left[i].strings), b_.strings(right[i].strings))) {
                return false;
            }
        }
        return true;
    }

    [[nodiscard]] bool same(const ir::contains_payload& l, const ir::contains_payload& r) {
        push(l.schema, r.schema);
        return l.annotates_items == r.annotates_items;
    }

    [[nodiscard]] static bool same(const ir::user_payload& l, const ir::user_payload& r) noexcept {
        return l.vocabulary == r.vocabulary && l.keyword == r.keyword;
    }

    const document& a_;
    const document& b_;
    std::pmr::memory_resource& scratch_;
    equivalence_scopes a_scopes_;
    equivalence_scopes b_scopes_;
    boost::unordered_flat_set<state_key, boost::hash<state_key>, std::equal_to<>,
                              std::pmr::polymorphic_allocator<state_key>>
        assumed_;
    inline_stack<node_pair, 32> work_;
    node_pair current_;
};

}  // namespace webcpp::json_schema::detail

namespace webcpp::json_schema::ir {

/**
 Whether the graphs two nodes reach are the same schema, structurally, modulo what the emitter
 rewrites.

 What is compared is the graph a root reaches, cycles included: each node's kind and its keywords,
 by kind and not in the order written, with each payload by value. Subschemas are compared one
 against the other; `properties`, `patternProperties`, `dependentSchemas` and `dependentRequired`
 by name and not in the order written; the lists of `allOf`, `anyOf`, `oneOf`, `prefixItems`,
 `enum` and `required` in order; constants by JSON equality, so that `1` and `1.0` are one;
 numbers by their exact value; the names of `unknown` and `user` keywords, which tell them apart.

 It is the check of the emitter: a schema emitted into its own dialect and loaded again is
 equivalent to the first, and the emitter introduces exactly these rewrites, which the comparison
 forgives (specification 16.4):

 1. The keywords of kind `defs` are not compared: only the graph reached from the root is.
 2. A node whose one comparable keyword is a `ref` is transparent: its target is compared in its
    place. A chain of such nodes is followed with a visited set, and a chain that loops is compared
    as itself.
 3. An `allOf` of exactly one subschema reads as a reference to its child.
 4. The keywords of kind `ignored` are not compared, nor are the keywords' names (but for the
    kinds `unknown` and `user`), their sources, the pointers, the URIs of references and the URIs
    of resources.
 5. In OpenAPI 3.0, where an array must have an `items`, an empty one beside a `type` of `array` is
    as none: the emitter supplies it. The two accept the same instances, but only the one that has
    it annotates `items`.

 Dynamic references compare their form, name, bookended flag and initial target. A bookended
 reference also compares the target selected by the outermost dynamic anchor on each path.
 The path enters every applied resource, including those of transparent nodes. The walk
 remembers which bindings it has already compared with each pair of nodes.

 It walks iteratively, on a stack of the scratch resource, so no depth of nesting or of references
 reaches the call stack.

 @tparam Traits The traits of both documents.
 @param a The first document, checked.
 @param a_root The node of `a` the graph starts at.
 @param b The second document, checked.
 @param b_root The node of `b` the graph starts at.
 @param scratch The resource the walk allocates through, and returns every block to.
 @return `true` when the two graphs are equivalent.
 @throws std::bad_alloc When `scratch` throws it; without exceptions, the program ends.
 @see "The IR", in the guide.
*/
template <traits Traits>
[[nodiscard]] bool equivalent(const basic_document<Traits>& a, node_id a_root,
                              const basic_document<Traits>& b, node_id b_root,
                              std::pmr::memory_resource& scratch) {
    detail::equivalence<Traits> comparison(a, b, scratch);
    return comparison.run(a_root, b_root);
}

/**
 Whether two graphs are equivalent, the walk allocating through the default resource.

 This form is for tests and tools: a program that counts allocations (specification 14) gives the
 other form its own resource.

 @tparam Traits The traits of both documents.
 @param a The first document, checked.
 @param a_root The node of `a` the graph starts at.
 @param b The second document, checked.
 @param b_root The node of `b` the graph starts at.
 @return `true` when the two graphs are equivalent.
 @throws std::bad_alloc When the default resource throws it; without exceptions, the program ends.
*/
template <traits Traits>
[[nodiscard]] bool equivalent(const basic_document<Traits>& a, node_id a_root,
                              const basic_document<Traits>& b, node_id b_root) {
    return equivalent(a, a_root, b, b_root, *std::pmr::get_default_resource());
}

}  // namespace webcpp::json_schema::ir

#endif  // WEBCPP_JSON_SCHEMA_IR_EQUIVALENT_HPP
