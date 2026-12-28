// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** The reachable schema calls with their outermost dynamic anchor bindings. */
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_COMPILER_SCOPED_CYCLES_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_COMPILER_SCOPED_CYCLES_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/compiler/plan.hpp>
#include <webcpp/json_schema/detail/content/asserted.hpp>
#include <webcpp/json_schema/ir/document.hpp>
#include <webcpp/json_schema/ir/ids.hpp>
#include <webcpp/json_schema/ir/keyword.hpp>
#include <webcpp/json_schema/ir/node.hpp>
#include <webcpp/json_schema/traits.hpp>

#include <boost/container/map.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <variant>

namespace webcpp::json_schema::detail {

/** A child schema applied by a keyword. A dynamic reference starts with its fallback target. */
struct schema_call {
    /** The child's node. */
    ir::node_id target{};

    /** Whether the child is applied to another instance location. */
    bool descends = false;
};

/** The child numbered `item` of `k` in `node`, or nothing after the last child. */
template <traits Traits>
std::optional<schema_call> schema_call_of(const ir::basic_document<Traits>& document,
                                          ir::node_id node, const ir::keyword& k,
                                          std::size_t item) {
    using kind = ir::keyword_kind;
    switch (k.kind) {
        case kind::all_of:
        case kind::any_of:
        case kind::one_of:
        case kind::prefix_items: {
            const auto nodes = document.nodes(std::get<ir::subschema_list>(k.data).nodes);
            if (item < nodes.size()) {
                return schema_call{.target = nodes[item], .descends = k.kind == kind::prefix_items};
            }
            break;
        }
        case kind::dependent_schemas:
        case kind::properties:
        case kind::pattern_properties: {
            const auto entries = document.entries(std::get<ir::named_subschemas>(k.data).entries);
            if (item < entries.size()) {
                return schema_call{
                    .target = entries[item].schema,
                    .descends = k.kind != kind::dependent_schemas,
                };
            }
            break;
        }
        case kind::then_:
        case kind::else_:
            if (document.find(node, kind::if_) == nullptr) {
                break;
            }
            [[fallthrough]];
        case kind::not_:
        case kind::if_:
            if (item == 0) {
                return schema_call{.target = std::get<ir::subschema>(k.data).schema};
            }
            break;
        case kind::items:
        case kind::additional_properties:
        case kind::property_names:
        case kind::unevaluated_items:
        case kind::unevaluated_properties:
            if (item == 0) {
                return schema_call{
                    .target = std::get<ir::subschema>(k.data).schema,
                    .descends = true,
                };
            }
            break;
        case kind::contains:
            if (item == 0) {
                return schema_call{
                    .target = std::get<ir::contains_payload>(k.data).schema,
                    .descends = true,
                };
            }
            break;
        case kind::content_schema:  // on the document in a string, which is shorter than its text
            if (item == 0 && content_of(document, node).schema != nullptr) {
                return schema_call{
                    .target = std::get<ir::subschema>(k.data).schema,
                    .descends = true,
                };
            }
            break;
        case kind::ref:
            if (item == 0) {
                return schema_call{.target = std::get<ir::reference>(k.data).target};
            }
            break;
        case kind::dynamic_ref:
            if (item == 0) {
                return schema_call{
                    .target = std::get<ir::dynamic_reference>(k.data).initial_target,
                };
            }
            break;
        default: break;
    }
    return std::nullopt;
}

/**
 Discovers states from the root, including children on another instance location. Only calls on
 the same location are kept as edges for cycle and chain checks.

 In a state, a name has just its outermost binding. A call adds the new resource's bindings only
 for names still unbound. Sibling calls start from the same parent bindings, so a returning child
 contributes nothing to its siblings. Conditions are considered possible regardless of instance.

 @tparam Traits The document's traits.
*/
template <traits Traits>
class scoped_calls {
public:
    /** A call that stays on the same instance location. */
    struct edge {
        /** The state it reaches. */
        std::size_t target = 0;
        /** The keyword making the call. */
        keyword_location via{};
    };

    /**
     An empty graph with a budget for its discovery, using the schema's allocator; `content` is
     whether `contentSchema` is applied, for else nothing calls it.
    */
    scoped_calls(const ir::basic_document<Traits>& document, std::size_t steps, bool content,
                 Traits::allocator_type allocator)
        : document_(document),
          remaining_(steps),
          content_(content),
          anchors_(rebind<ir::anchor>(allocator)),
          scopes_(std::less<>(), rebind<std::pair<const bindings, std::size_t>>(allocator)),
          entries_(std::less<>(), rebind<std::pair<const scope_entry, scope>>(allocator)),
          states_by_key_(std::less<>(), rebind<std::pair<const state_key, std::size_t>>(allocator)),
          states_(rebind<state>(allocator)),
          edges_(rebind<edge>(allocator)),
          merged_(rebind<binding>(allocator)) {}

    /** Builds the graph once. Returns false if its budget is exhausted. */
    bool discover() {
        if (remaining_ == 0) {
            return false;
        }
        for (const ir::anchor& a : document_.anchors()) {
            if (a.dynamic) {
                anchors_.push_back(a);
            }
        }
        std::ranges::sort(anchors_, {},
                          [](const ir::anchor& a) { return std::pair{a.resource, a.name}; });
        const auto empty = scopes_.try_emplace(bindings(merged_.get_allocator()), 0).first;
        if (!visit(document_.root(), {.values = &empty->first, .id = empty->second})) {
            return false;
        }
        for (std::size_t i = 0; i < states_.size(); ++i) {
            if (!expand(i)) {
                return false;
            }
        }
        return true;
    }

    /** The number of reachable states. */
    [[nodiscard]] std::size_t size() const noexcept { return states_.size(); }

    /** The in-place calls from state `i`, in keyword order. */
    [[nodiscard]] std::span<const edge> edges(std::size_t i) const noexcept {
        return std::span<const edge>(edges_).subspan(states_[i].first, states_[i].count);
    }

private:
    template <class T>
    using rebind = std::allocator_traits<typename Traits::allocator_type>::template rebind_alloc<T>;
    template <class T>
    using table = plan<Traits>::template table<T>;
    template <class Key, class Value>
    using map = boost::container::map<Key, Value, std::less<>, rebind<std::pair<const Key, Value>>>;
    using binding = std::pair<ir::string_id, ir::node_id>;
    using bindings = table<binding>;
    using scope_entry = std::pair<std::size_t, ir::resource_id>;
    using state_key = std::pair<ir::node_id, std::size_t>;

    /** A reference to the immutable, interned bindings of a scope. */
    struct scope {
        /** Its bindings, in a map whose entries never move. */
        const bindings* values = nullptr;
        /** The identity of those bindings. */
        std::size_t id = 0;
    };

    /** One reachable state, and its slice of in-place edges. */
    struct state {
        /** The node being evaluated. */
        ir::node_id node{};
        /** The scope in which the node is evaluated. */
        scope context{};
        /** The state's first in-place edge. */
        std::size_t first = 0;
        /** The number of in-place edges. */
        std::size_t count = 0;
    };

    /** Charges for a state, a call, a keyword or a binding before processing it. */
    bool charge(std::size_t steps = 1) noexcept {
        if (steps > remaining_) {
            return false;
        }
        remaining_ -= steps;
        return true;
    }

    /** Reserves a reachable state with the bindings after entering its resource. */
    std::optional<std::size_t> visit(ir::node_id node, scope inherited) {
        if (!charge()) {
            return std::nullopt;
        }
        const auto resource = document_.at(node).resource;
        const scope_entry key{inherited.id, resource};
        const auto [entry, inserted] = entries_.try_emplace(key);
        if (inserted) {
            const auto range =
                std::ranges::equal_range(anchors_, resource, {}, &ir::anchor::resource);
            entry->second = inherited;
            if (!range.empty()) {
                if (!charge(inherited.values->size()) ||
                    !charge(static_cast<std::size_t>(range.size()))) {
                    return std::nullopt;
                }
                merge(*inherited.values, range);
                auto known = scopes_.lower_bound(merged_);
                if (known == scopes_.end() || merged_ < known->first) {
                    known = scopes_.emplace_hint(known, bindings(merged_, merged_.get_allocator()),
                                                 scopes_.size());
                }
                entry->second = {.values = &known->first, .id = known->second};
            }
        }
        const scope entered = entry->second;
        const auto [at, added] =
            states_by_key_.try_emplace(state_key{node, entered.id}, states_.size());
        if (added) {
            states_.push_back({.node = node, .context = entered});
        }
        return at->second;
    }

    /** Merges sorted bindings, keeping the inherited one for a name present in both. */
    void merge(const bindings& inherited, std::span<const ir::anchor> anchors) {
        merged_.clear();
        auto outer = inherited.begin();
        for (const ir::anchor& a : anchors) {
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
    }

    /** Applies the dynamic scope to a reference. For other keywords the given target stands. */
    [[nodiscard]] ir::node_id target_of(const ir::keyword& k, const bindings& scope,
                                        ir::node_id initial) const {
        const auto* ref = std::get_if<ir::dynamic_reference>(&k.data);
        if (ref != nullptr && ref->bookended) {
            const auto found = std::ranges::lower_bound(scope, ref->anchor, {}, &binding::first);
            if (found != scope.end() && found->first == ref->anchor) {
                return found->second;
            }
        }
        return initial;
    }

    /** Discovers a state's children and records its calls on the current instance location. */
    bool expand(std::size_t i) {
        const state from = states_[i];
        const std::size_t first = edges_.size();
        const auto keywords = document_.keywords(from.node);
        for (std::size_t j = 0; j < keywords.size(); ++j) {
            if (!charge()) {
                return false;
            }
            const ir::keyword& k = keywords[j];
            if (k.kind == ir::keyword_kind::content_schema && !content_) {
                continue;
            }
            for (std::size_t child = 0;
                 const auto call = schema_call_of(document_, from.node, k, child); ++child) {
                const auto to =
                    visit(target_of(k, *from.context.values, call->target), from.context);
                if (!to) {
                    return false;
                }
                if (!call->descends) {
                    const auto keyword = document_.at(from.node).keywords.first + j;
                    edges_.push_back({
                        .target = *to,
                        .via =
                            {
                                .keyword = ir::keyword_id{static_cast<std::uint32_t>(keyword)},
                                .node = from.node,
                            },
                    });
                }
            }
        }
        states_[i].first = first;
        states_[i].count = edges_.size() - first;
        return true;
    }

    /** The checked document, which outlives the graph. */
    const ir::basic_document<Traits>& document_;
    /** The budget left for discovering states and their calls. */
    std::size_t remaining_;
    /** Whether `contentSchema` is applied. */
    bool content_;
    /** Dynamic anchors sorted by resource and then name. */
    table<ir::anchor> anchors_;
    /** Unique maps of name to outermost binding, each with a numeric identity. */
    map<bindings, std::size_t> scopes_;
    /** The scope reached by entering a resource with a given inherited scope. */
    map<scope_entry, scope> entries_;
    /** State indices by node and scope. */
    map<state_key, std::size_t> states_by_key_;
    /** Reachable states, in discovery order. */
    table<state> states_;
    /** In-place calls, grouped by state. */
    table<edge> edges_;
    /** Scratch for merging a resource's bindings into a scope. */
    bindings merged_;
};

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_COMPILER_SCOPED_CYCLES_HPP
