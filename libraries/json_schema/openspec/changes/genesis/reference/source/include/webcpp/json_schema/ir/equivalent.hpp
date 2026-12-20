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
#include <webcpp/json_schema/ir/document.hpp>
#include <webcpp/json_schema/ir/ids.hpp>
#include <webcpp/json_schema/ir/keyword.hpp>
#include <webcpp/json_schema/ir/node.hpp>
#include <webcpp/json_schema/traits.hpp>

#include <boost/container_hash/hash.hpp>
#include <boost/unordered/unordered_flat_set.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory_resource>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

namespace webcpp::json_schema::detail {

/** One keyword as the comparison reads it: its kind, the name that tells it apart, what it holds.
 */
struct comparable_keyword {
    /** The kind; `ref` for an `allOf` of one node that is a lone `ref` (rule 3). */
    ir::keyword_kind kind = ir::keyword_kind::unknown;

    /** The name, for the kinds `unknown` and `user`, which names tell apart; else empty. */
    std::string_view name;

    /** Whether it was read from an `allOf` of one, so that a plain `ref` sorts before it. */
    bool derived = false;

    /** What it holds. */
    ir::payload data;
};

/** Two nodes still to compare, one of each document. */
struct node_pair {
    /** The node of the first document. */
    ir::node_id left{};

    /** The node of the second document. */
    ir::node_id right{};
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
        push(a_root, b_root);
        while (!work_.empty()) {
            const node_pair p = work_.back();
            work_.pop_back();
            if (!assumed_.insert(key(p)).second) {
                continue;  // being compared already: a cycle, or a node reached twice
            }
            if (!same_node(p)) {
                return false;
            }
        }
        return true;
    }

private:
    using keyword_list = inline_stack<comparable_keyword, 12>;
    template <class Entry>
    using entry_list = inline_stack<Entry, 16>;
    using allocator = std::pmr::polymorphic_allocator<std::byte>;

    static std::uint64_t key(const node_pair& p) noexcept {
        return (std::uint64_t{static_cast<std::uint32_t>(p.left)} << 32U) |
               static_cast<std::uint32_t>(p.right);
    }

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

    // The target of a node whose one comparable keyword is a `ref` (rule 2).
    static std::optional<ir::node_id> plain_target(const document& d, ir::node_id id) {
        const ir::keyword* only = sole_keyword(d, id);
        if (only == nullptr || only->kind != ir::keyword_kind::ref) {
            return std::nullopt;
        }
        const auto* ref = std::get_if<ir::reference>(&only->data);
        return ref == nullptr ? std::nullopt : std::optional<ir::node_id>(ref->target);
    }

    // The target of an `allOf` of one node that is a lone `ref` (rule 3).
    static std::optional<ir::node_id> wrapped_target(const document& d, const ir::keyword& kw) {
        const auto* list = std::get_if<ir::subschema_list>(&kw.data);
        if (kw.kind != ir::keyword_kind::all_of || list == nullptr) {
            return std::nullopt;
        }
        const std::span<const ir::node_id> nodes = d.nodes(list->nodes);
        return nodes.size() == 1 ? plain_target(d, nodes.front()) : std::nullopt;
    }

    // The target a node is the whole of: its one comparable keyword is a `ref`, or an `allOf` of
    // one node that is.
    static std::optional<ir::node_id> lone_target(const document& d, ir::node_id id) {
        const ir::keyword* only = sole_keyword(d, id);
        if (only == nullptr) {
            return std::nullopt;
        }
        if (only->kind == ir::keyword_kind::all_of) {
            return wrapped_target(d, *only);
        }
        return plain_target(d, id);
    }

    // The node a node stands for: following the nodes that are only a `ref`, each once; a chain
    // that loops stands for its first node, which is compared as itself (rule 2).
    ir::node_id through(const document& d, ir::node_id id) {
        std::optional<ir::node_id> next = lone_target(d, id);
        if (!next) {
            return id;
        }
        boost::unordered_flat_set<std::uint32_t, boost::hash<std::uint32_t>, std::equal_to<>,
                                  std::pmr::polymorphic_allocator<std::uint32_t>>
            seen(&scratch_);
        seen.insert(static_cast<std::uint32_t>(id));
        ir::node_id at = *next;
        while (seen.insert(static_cast<std::uint32_t>(at)).second) {
            next = lone_target(d, at);
            if (!next) {
                return at;
            }
            at = *next;
        }
        return id;
    }

    void push(ir::node_id left, ir::node_id right) {
        work_.push_back({.left = through(a_, left), .right = through(b_, right)});
    }

    static comparable_keyword read(const document& d, const ir::keyword& kw) {
        if (const auto wrapped = wrapped_target(d, kw)) {
            return {
                .kind = ir::keyword_kind::ref,
                .name = {},
                .derived = true,
                .data = ir::reference{.target = *wrapped, .uri = {}},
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

    // The comparable keywords of a node, sorted: their order is not compared (rules 1 and 4).
    static void list_keywords(const document& d, ir::node_id id, keyword_list& out) {
        for (const ir::keyword& kw : d.keywords(id)) {
            if (is_comparable(kw.kind)) {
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
        push(l.initial_target, r.initial_target);
        return l.form == r.form && l.bookended == r.bookended &&
               a_.string(l.anchor) == b_.string(r.anchor);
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
    boost::unordered_flat_set<std::uint64_t, boost::hash<std::uint64_t>, std::equal_to<>,
                              std::pmr::polymorphic_allocator<std::uint64_t>>
        assumed_;
    inline_stack<node_pair, 32> work_;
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
 3. An `allOf` of exactly one subschema that is a transparent node reads as that node's `ref`.
 4. The keywords of kind `ignored` are not compared, nor are the keywords' names (but for the
    kinds `unknown` and `user`), their sources, the pointers, the URIs of references and the URIs
    of resources.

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
