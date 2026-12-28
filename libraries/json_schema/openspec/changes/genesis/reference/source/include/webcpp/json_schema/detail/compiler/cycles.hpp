// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The search for a chain of schemas applied to one value that never ends, a cycle, which a validation
 would follow for ever, or that is too long: the compiler refuses both.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_COMPILER_CYCLES_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_COMPILER_CYCLES_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/compiler/plan.hpp>
#include <webcpp/json_schema/detail/compiler/scoped_cycles.hpp>
#include <webcpp/json_schema/errors.hpp>
#include <webcpp/json_schema/ir/document.hpp>
#include <webcpp/json_schema/ir/ids.hpp>
#include <webcpp/json_schema/ir/keyword.hpp>
#include <webcpp/json_schema/ir/node.hpp>
#include <webcpp/json_schema/traits.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <variant>
#include <vector>

namespace webcpp::json_schema::detail {

/**
 Searches a document for a cycle of its in-place edges or a chain of too many, depth first, on a
 stack of its own. A possible fault in the first graph is checked in the scopes reachable from the
 root.

 An in-place edge goes from a node to one applied to the same instance: a subschema of `allOf`,
 `anyOf`, `oneOf`, `not`, `if`, `dependentSchemas`, of `then` and `else` beside an `if`, the target
 of a `$ref`, and every node a `$dynamicRef` may find: where it first resolves and, when it is a
 lookup, each dynamic anchor of its name in the first graph. The second graph follows only the
 target selected by the scope of each call.

 Tip: the anchors of one name are the edges of one vertex of their own, which each `$dynamicRef` of
 the name has an edge to. So the search reads each reference and each anchor once, where an edge
 from each reference to each anchor would cost their product.

 @tparam Traits The traits of the document.
*/
template <traits Traits>
class cycle_search {
public:
    /** The allocator of the scratch and of the cycle. */
    using allocator_type = Traits::allocator_type;

    /** The document searched. */
    using document_type = ir::basic_document<Traits>;

    /** A list of keywords. */
    using keyword_list = plan<Traits>::template table<keyword_location>;

    /** What the search refuses. */
    struct fault {
        /** A cycle, a chain too long, or exhaustion of the scope analysis budget. */
        errc code = errc::reference_cycle;
        /** A cycle's keywords, each the one that leads to the next one's node; a chain's first. */
        keyword_list keywords;
    };

    /**
     A search of `document`, which is checked and outlives it, in `allocator`, for a cycle or a
     chain of more than `longest` edges; `content` is whether `contentSchema` is applied.
    */
    cycle_search(const document_type& document, std::size_t longest, bool content,
                 allocator_type allocator)
        : document_(document),
          allocator_(allocator),
          longest_(longest),
          content_(content),
          anchors_(rebind<std::pair<ir::string_id, ir::node_id>>(allocator)),
          state_(rebind<colour>(allocator)),
          lengths_(rebind<std::size_t>(allocator)),
          path_(rebind<step>(allocator)),
          found_(rebind<keyword_location>(allocator)) {
        for (const ir::anchor& a : document.anchors()) {
            if (a.dynamic) {
                anchors_.emplace_back(a.name, a.target);
            }
        }
        std::ranges::sort(anchors_);
        state_.resize(document.size() + anchors_.size(), colour::white);
        lengths_.resize(state_.size(), 0);
    }

    /**
     Checks the graph of all candidate edges first. If it finds a possible fault, confirms it
     on states that can be reached under the dynamic scope of a call.

     @return The fault, or nothing when the reachable states are safe.
    */
    std::optional<fault> find(std::size_t steps) {
        if (!scan(document_.size(), nullptr)) {
            return std::nullopt;
        }
        scoped_calls<Traits> reachable(document_, steps, content_, allocator_);
        found_.clear();
        if (!reachable.discover()) {
            return fault{.code = errc::schema_analysis_limit, .keywords = std::move(found_)};
        }
        state_.assign(reachable.size(), colour::white);
        lengths_.assign(reachable.size(), 0);
        path_.clear();
        if (const auto code = scan(reachable.size(), &reachable)) {
            return fault{.code = *code, .keywords = std::move(found_)};
        }
        return std::nullopt;
    }

private:
    template <class T>
    using rebind = std::allocator_traits<allocator_type>::template rebind_alloc<T>;

    template <class T>
    using table = plan<Traits>::template table<T>;

    /** How far the search is with a vertex. */
    enum class colour : std::uint8_t {
        /** Not reached. */
        white,
        /** On the path. */
        grey,
        /** Done: no cycle goes through it, and `lengths_` has its longest chain. */
        black,
    };

    /** An edge: the vertex it leads to, and the keyword it comes from, if any. */
    struct edge {
        /** The vertex. */
        std::size_t target = 0;
        /** The keyword; nothing for one from a name to an anchor of it. */
        std::optional<keyword_location> via{};
    };

    /** A vertex on the path, how it was reached, and its next edge. */
    struct step {
        /** The vertex: a node's id, or past them all the place in `anchors_` of a name's first. */
        std::size_t vertex = 0;
        /** The keyword that led to it. */
        std::optional<keyword_location> via{};
        /** The keyword of its next edge, by its place in the node. */
        std::size_t keyword = 0;
        /** Which edge of that keyword, or of the name. */
        std::size_t item = 0;
    };

    /** Searches the candidate graph or the graph of reachable scopes, in vertex order. */
    std::optional<errc> scan(std::size_t count, const scoped_calls<Traits>* scoped) {
        for (std::size_t start = 0; start < count; ++start) {
            if (state_[start] == colour::white) {
                if (const auto code = follow(start, scoped)) {
                    return code;
                }
            }
        }
        return std::nullopt;
    }

    /** Follows every edge from `start`, and returns the first fault, its keywords in `found_`. */
    std::optional<errc> follow(std::size_t start, const scoped_calls<Traits>* scoped) {
        visit(start, std::nullopt);
        while (!path_.empty()) {
            const std::optional<edge> next = next_edge(path_.back(), scoped);
            if (!next) {
                const step done = path_.back();
                state_[done.vertex] = colour::black;
                path_.pop_back();
                if (!path_.empty() && !lengthen({.target = done.vertex, .via = done.via})) {
                    return errc::schema_too_deep;
                }
                continue;
            }
            switch (state_[next->target]) {
                case colour::white: visit(next->target, next->via); break;
                case colour::grey: close(*next); return errc::reference_cycle;
                case colour::black:
                    if (!lengthen(*next)) {
                        return errc::schema_too_deep;
                    }
                    break;
            }
        }
        return std::nullopt;
    }

    /**
     Counts in the longest chain of the last vertex of the path the one through `e`, whose target
     is done. One from a name to an anchor of it adds nothing: it is half of a `$dynamicRef`'s.

     @return False when that is too long, the keyword of `e` then in `found_`: only an edge with
     one makes a chain longer than its target's, which was not too long.
    */
    bool lengthen(const edge& e) {
        const std::size_t length = lengths_[e.target] + std::size_t{e.via ? 1U : 0U};
        if (e.via && length > longest_) {
            found_.push_back(*e.via);
            return false;
        }
        std::size_t& longest = lengths_[path_.back().vertex];
        longest = std::max(longest, length);
        return true;
    }

    void visit(std::size_t vertex, const std::optional<keyword_location>& via) {
        state_[vertex] = colour::grey;
        path_.push_back({.vertex = vertex, .via = via});
    }

    /** Writes to `found_` the keywords of the cycle that `last` closes. */
    void close(const edge& last) {
        const auto first = std::ranges::find(path_, last.target, &step::vertex);
        for (auto s = first + 1; s != path_.end(); ++s) {
            if (s->via) {
                found_.push_back(*s->via);
            }
        }
        if (last.via) {
            found_.push_back(*last.via);
        }
    }

    /** The next edge of `at`, or nothing after its last. */
    std::optional<edge> next_edge(step& at, const scoped_calls<Traits>* scoped) const {
        if (scoped != nullptr) {
            const auto edges = scoped->edges(at.vertex);
            if (at.item < edges.size()) {
                const auto& child = edges[at.item++];
                return edge{.target = child.target, .via = child.via};
            }
            return std::nullopt;
        }
        if (at.vertex >= document_.size()) {
            return next_anchor(at);
        }
        const ir::node_id node{static_cast<std::uint32_t>(at.vertex)};
        const std::span<const ir::keyword> keywords = document_.keywords(node);
        for (; at.keyword < keywords.size(); ++at.keyword, at.item = 0) {
            if (const auto target = target_of(node, keywords[at.keyword], at.item)) {
                ++at.item;
                const std::uint32_t id =
                    document_.at(node).keywords.first + static_cast<std::uint32_t>(at.keyword);
                return edge{
                    .target = *target,
                    .via = keyword_location{.keyword = ir::keyword_id{id}, .node = node},
                };
            }
        }
        return std::nullopt;
    }

    /** The next anchor of the name `at` is the vertex of. */
    std::optional<edge> next_anchor(step& at) const {
        const std::size_t first = at.vertex - document_.size();
        const std::size_t i = first + at.item;
        if (i == anchors_.size() || anchors_[i].first != anchors_[first].first) {
            return std::nullopt;
        }
        ++at.item;
        return edge{.target = static_cast<std::size_t>(anchors_[i].second), .via = std::nullopt};
    }

    /** The vertex the in-place edge `item` of `k`, a keyword of `node`, leads to, or nothing. */
    [[nodiscard]] std::optional<std::size_t> target_of(ir::node_id node, const ir::keyword& k,
                                                       std::size_t item) const {
        if (k.kind == ir::keyword_kind::dynamic_ref) {
            return dynamic_target(std::get<ir::dynamic_reference>(k.data), item);
        }
        const auto call = schema_call_of(document_, node, k, item);
        return call && !call->descends ? std::optional(static_cast<std::size_t>(call->target))
                                       : std::nullopt;
    }

    /** The edges of a `$dynamicRef`: where it first resolves, then the vertex of its name. */
    [[nodiscard]] std::optional<std::size_t> dynamic_target(const ir::dynamic_reference& r,
                                                            std::size_t item) const {
        if (item == 0) {
            return static_cast<std::size_t>(r.initial_target);
        }
        if (item > 1 || !r.bookended) {
            return std::nullopt;
        }
        const auto first = std::ranges::lower_bound(anchors_, r.anchor, std::less<>(),
                                                    &std::pair<ir::string_id, ir::node_id>::first);
        if (first == anchors_.end() || first->first != r.anchor) {
            return std::nullopt;  // an IR built by hand, whose reference finds its target alone
        }
        return document_.size() + static_cast<std::size_t>(first - anchors_.begin());
    }

    /** The document whose calls are checked. */
    const document_type& document_;
    /** The allocator of both graphs. */
    allocator_type allocator_;
    /** The most edges a chain may have. */
    std::size_t longest_;
    /** Whether `contentSchema` is applied. */
    bool content_;
    /** The dynamic anchors, by name. */
    table<std::pair<ir::string_id, ir::node_id>> anchors_;
    /** Each vertex's: the nodes' by id, then the anchors', of which a name's first is its own. */
    table<colour> state_;
    /** The edges of the longest chain from each vertex done, in the order of `state_`. */
    table<std::size_t> lengths_;
    table<step> path_;
    keyword_list found_;
};

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_COMPILER_CYCLES_HPP
