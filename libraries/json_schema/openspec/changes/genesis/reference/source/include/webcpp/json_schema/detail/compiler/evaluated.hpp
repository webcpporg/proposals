// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The scopes of `unevaluatedProperties` and `unevaluatedItems`: the nodes whose keywords mark what
 they evaluate, since one of them is read.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_COMPILER_EVALUATED_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_COMPILER_EVALUATED_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/ir/document.hpp>
#include <webcpp/json_schema/ir/ids.hpp>
#include <webcpp/json_schema/ir/keyword.hpp>
#include <webcpp/json_schema/ir/node.hpp>
#include <webcpp/json_schema/traits.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <utility>
#include <variant>
#include <vector>

namespace webcpp::json_schema::detail {

/** The bit of a node in the scope of an `unevaluatedProperties`. */
inline constexpr std::uint8_t properties_scope = 1;

/** The bit of a node in the scope of an `unevaluatedItems`. */
inline constexpr std::uint8_t items_scope = 2;

/**
 The bits of a node reached from another node's scope, @ref properties_scope or @ref items_scope
 shifted by it: what its own `unevaluated*` evaluates is read there, so it marks it.
*/
inline constexpr unsigned nested_shift = 2;

/**
 The scope of each `unevaluated*` keyword of a document: the nodes applied to the same instance as
 its node, from its node (core, section 11), each with the bit of the keywords whose scope it is in.

 A node in a scope is one whose keywords may evaluate what the keyword reads: its own node, and
 every node an in-place applicator reaches from it, `allOf`, `anyOf`, `oneOf`, `if`, `then`,
 `else`, `dependentSchemas`, `$ref` and every node a `$dynamicRef` may find, but never through
 `not`, which evaluates nothing. Its block marks what it evaluates; every other block marks
 nothing, so a document without `unevaluated*` has an empty table and its plan pays nothing.

 The walk is iterative and visits each node at most once per bit, so it costs time linear in the
 document, plus, for each `$dynamicRef` that looks its target up, the dynamic anchors of the
 document.

 @tparam Traits The traits of the document.
*/
template <traits Traits>
class evaluated_scopes {
public:
    /** The allocator of the table and of the walk's scratch. */
    using allocator_type = Traits::allocator_type;

    /**
     The scopes of `document`'s `unevaluated*` keywords.

     @param document The document, checked.
     @param allocator The allocator of the table and of the scratch.
     @throws std::bad_alloc When the allocator throws it; without exceptions, the program ends.
    */
    evaluated_scopes(const ir::basic_document<Traits>& document, allocator_type allocator)
        : document_(document),
          bits_(rebind<std::uint8_t>(allocator)),
          pending_(rebind<std::pair<ir::node_id, std::uint8_t>>(allocator)) {
        for (std::size_t n = 0; n < document.size(); ++n) {
            const auto node = static_cast<ir::node_id>(n);
            for (const ir::keyword& k : document.keywords(node)) {
                if (k.kind == ir::keyword_kind::unevaluated_properties) {
                    enter(node, properties_scope);
                } else if (k.kind == ir::keyword_kind::unevaluated_items) {
                    enter(node, items_scope);
                }
            }
        }
        while (!pending_.empty()) {
            const auto [node, bit] = pending_.back();
            pending_.pop_back();
            for (const ir::keyword& k : document.keywords(node)) {
                follow(k, bit);
            }
        }
    }

    /**
     The bits of the scopes `node` is in.

     @param node The node.
     @return @ref properties_scope, @ref items_scope, both or 0, each also shifted by
     @ref nested_shift when the node is reached from another node of that scope.
    */
    [[nodiscard]] std::uint8_t of(ir::node_id node) const noexcept {
        return bits_.empty() ? std::uint8_t{0} : bits_[static_cast<std::size_t>(node)];
    }

private:
    template <class T>
    using rebind = std::allocator_traits<allocator_type>::template rebind_alloc<T>;

    /** Puts `node` in the scope of `bit`, and queues it, the first time. */
    void enter(ir::node_id node, std::uint8_t bit) {
        if (bits_.empty()) {
            bits_.resize(document_.size(), 0);
        }
        std::uint8_t& bits = bits_[static_cast<std::size_t>(node)];
        if ((bits & bit) != 0) {
            return;
        }
        bits = static_cast<std::uint8_t>(bits | bit);
        pending_.emplace_back(node, bit);
    }

    /** Puts `node`, reached from a node in the scope of `bit`, in that scope as a nested node. */
    void reach(ir::node_id node, std::uint8_t bit) {
        enter(node, bit);
        std::uint8_t& bits = bits_[static_cast<std::size_t>(node)];
        bits = static_cast<std::uint8_t>(bits | (static_cast<unsigned>(bit) << nested_shift));
    }

    /** Reaches the nodes the keyword `k` applies to the same instance. */
    void follow(const ir::keyword& k, std::uint8_t bit) {
        using kind = ir::keyword_kind;
        switch (k.kind) {
            case kind::all_of:
            case kind::any_of:
            case kind::one_of:
                for (const ir::node_id child :
                     document_.nodes(std::get<ir::subschema_list>(k.data).nodes)) {
                    reach(child, bit);
                }
                return;
            case kind::if_:
            case kind::then_:
            case kind::else_: reach(std::get<ir::subschema>(k.data).schema, bit); return;
            case kind::dependent_schemas:
                for (const ir::named_subschema& e :
                     document_.entries(std::get<ir::named_subschemas>(k.data).entries)) {
                    reach(e.schema, bit);
                }
                return;
            case kind::ref: reach(std::get<ir::reference>(k.data).target, bit); return;
            case kind::dynamic_ref:
                follow_dynamic(std::get<ir::dynamic_reference>(k.data), bit);
                return;
            default: return;
        }
    }

    /** Reaches where a `$dynamicRef` first resolves and, for a lookup, each anchor of its name. */
    void follow_dynamic(const ir::dynamic_reference& r, std::uint8_t bit) {
        reach(r.initial_target, bit);
        if (!r.bookended) {
            return;
        }
        for (const ir::anchor& a : document_.anchors()) {
            if (a.dynamic && a.name == r.anchor) {
                reach(a.target, bit);
            }
        }
    }

    const ir::basic_document<Traits>& document_;
    /** Each node's bits, by node id; empty in a document without `unevaluated*`. */
    std::vector<std::uint8_t, rebind<std::uint8_t>> bits_;
    /** The nodes reached and not walked yet, each with its bit. */
    std::vector<std::pair<ir::node_id, std::uint8_t>, rebind<std::pair<ir::node_id, std::uint8_t>>>
        pending_;
};

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_COMPILER_EVALUATED_HPP
