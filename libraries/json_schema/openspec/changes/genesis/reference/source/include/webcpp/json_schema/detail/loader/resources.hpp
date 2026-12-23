// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The resources of a load: each schema with a base URI of its own, from the moment the walk reserves
 its root to its place in the document, and the URIs they are found by.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_LOADER_RESOURCES_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_LOADER_RESOURCES_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/dialects/keyword_table.hpp>
#include <webcpp/json_schema/detail/json/exact_handler.hpp>
#include <webcpp/json_schema/dialects/dialect.hpp>
#include <webcpp/json_schema/ir/document.hpp>
#include <webcpp/json_schema/ir/ids.hpp>
#include <webcpp/json_schema/ir/node.hpp>

#include <boost/container/map.hpp>
#include <boost/json/object.hpp>
#include <boost/json/value.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace webcpp::json_schema::detail {

/** A dialect of a validator's set, and the tables of what it reads. */
struct dialect_keywords {
    /** The dialect. */
    dialect id = dialect::draft2020_12;

    /** What its keywords do not say. */
    dialect_rules rules{};

    /** Its keyword table. */
    std::span<const keyword_rule> keywords{};

    /** Its vocabularies; empty for a dialect whose meta-schemas have no `$vocabulary`. */
    std::span<const vocabulary_rule> vocabularies{};
};

/** The tables of the dialect of the tag `D`, whose machinery is included. */
template <class D>
dialect_keywords tables_of() noexcept {
    return {
        .id = D::id,
        .rules = dialect_machinery<D>::rules,
        .keywords = dialect_machinery<D>::keywords(),
        .vocabularies = dialect_machinery<D>::vocabularies(),
    };
}

/** How a resource is read, as its `$schema` says: its dialect, and the vocabularies in use. */
struct resource_dialect {
    /** The dialect, an entry of the validator's set. */
    const dialect_keywords* dialect = nullptr;

    /** The vocabularies its keywords are read from, an OR of `ir::vocabulary_bit` values. */
    std::uint16_t vocabularies = 0;

    /** The URI of its custom meta-schema, normalized; empty for the dialect's own. */
    std::string_view custom{};

    /** The `$vocabulary` of its custom meta-schema, or null when that has none that is read. */
    const boost::json::object* listed = nullptr;
};

/**
 The value of the id keyword of the schema `object`, or nullptr when it has none in a dialect of
 `rules`, or has one that its `$ref` hides.
*/
inline const boost::json::value* id_of(const boost::json::object& object,
                                       const dialect_rules& rules) {
    if (rules.id.empty() || (rules.ref_hides_siblings && object.contains("$ref"))) {
        return nullptr;
    }
    return object.if_contains(rules.id);
}

/**
 Whether the subschema `object`, inside a resource of `rules`, roots a resource of its own: it has
 an id, one that is not a fragment alone where that only names the subschema.
*/
inline bool opens_resource(const boost::json::object& object, const dialect_rules& rules) {
    const boost::json::value* id = id_of(object, rules);
    if (id == nullptr || !rules.fragment_id_is_anchor) {
        return id != nullptr;
    }
    const auto* text = id->if_string();
    return text == nullptr || !text->starts_with('#');
}

/**
 The version of the whole OpenAPI 3.0 document that `document` is: its `openapi`, a string that
 begins `3.0.`; or nothing when it is none.
*/
inline std::optional<std::string_view> openapi3_0_version(const boost::json::value& document) {
    const auto* object = document.if_object();
    const auto* version = object == nullptr ? nullptr : object->if_contains("openapi");
    const auto* text = version == nullptr ? nullptr : version->if_string();
    if (text == nullptr || !text->starts_with("3.0.")) {
        return std::nullopt;
    }
    return std::string_view(*text);
}

/** The two forms of a resource's URI used while loading it. */
struct resource_uris {
    /** The normalized URI used for names and locations. */
    ir::string_id canonical{};

    /** The base used before path merging, which can be an unnormalized retrieval URI. */
    ir::string_id base{};
};

/**
 A resource of a load: reserved where its root is found, opened when the walk reaches it, which
 gives it its URI and its dialect.
*/
template <class Traits>
struct loading_resource {
    /** Its URIs, once it is open. */
    resource_uris uris{};

    /** How it is read; null until it is open. */
    const resource_dialect* entry = nullptr;

    /** Its root node. */
    ir::node_id root = ir::no_node;

    /** The resource it lies in; itself for the root of a document. */
    ir::resource_id parent{};

    /** Where its root is in `parent`. */
    ir::pointer_id place = ir::empty_pointer;

    /** The document's view of its root's value. */
    ir::value_id view = ir::no_value;

    /** The exact numbers of the text it was parsed from, or nullptr. */
    const exact_table<Traits>* exact = nullptr;

    /** The node of `exact` its root's pointer names. */
    std::size_t exact_root = exact_table<Traits>::root;

    /** Whether its root has `"$recursiveAnchor": true`. */
    bool recursive_anchor = false;

    /**
     Whether it is a whole OpenAPI document, which holds schemas and is none: its root node says
     nothing, and no reference may name it.
    */
    bool whole_document = false;
};

/**
 The resources of a load, by their ids, and the URIs each is found by: its own, and the one its
 document was retrieved by.

 Tip: a resource is reserved before it is open, since its root's node names it; its id is its place
 in the document, where every resource goes once the load ends, the root's first.
*/
template <class Traits>
class resource_table {
public:
    /** The allocator of the table. */
    using allocator_type = Traits::allocator_type;

    /** A resource of the table. */
    using resource_type = loading_resource<Traits>;

    /** An empty table, in `allocator`. */
    explicit resource_table(const allocator_type& allocator)
        : resources_(resource_allocator(allocator)),
          by_uri_(std::less<>(), uri_allocator(allocator)) {}

    /** Adds `r`, to be opened later, and returns its id; a document's root is its own parent. */
    ir::resource_id reserve(const resource_type& r) {
        resources_.push_back(r);
        return next_before(resources_.size());
    }

    /** The id of the next resource reserved. */
    [[nodiscard]] ir::resource_id next() const noexcept {
        return next_before(resources_.size() + 1);
    }

    /** The resource `id`. */
    [[nodiscard]] resource_type& operator[](ir::resource_id id) noexcept {
        return resources_[static_cast<std::size_t>(id)];
    }

    /** The resource `id`. */
    [[nodiscard]] const resource_type& operator[](ir::resource_id id) const noexcept {
        return resources_[static_cast<std::size_t>(id)];
    }

    /** Makes `id` found by `uri`; false when another resource already is. */
    bool name(ir::string_id uri, ir::resource_id id) {
        const auto [at, added] = by_uri_.try_emplace(uri, id);
        return added || at->second == id;
    }

    /** The resource found by `uri`, or nothing. */
    [[nodiscard]] std::optional<ir::resource_id> find(ir::string_id uri) const noexcept {
        const auto found = by_uri_.find(uri);
        return found == by_uri_.end() ? std::nullopt : std::optional(found->second);
    }

    /** Adds every resource, all open, to `document`, in the order of their ids. */
    void add_to(ir::basic_document<Traits>& document) const {
        for (const resource_type& r : resources_) {
            document.add_resource({
                .uri = r.uris.canonical,
                .source_dialect = r.entry->dialect->id,
                .root = r.root,
                .parent = r.parent,
                .vocabularies = r.entry->vocabularies,
                .recursive_anchor = r.recursive_anchor,
            });
        }
    }

private:
    using resource_allocator =
        std::allocator_traits<allocator_type>::template rebind_alloc<resource_type>;
    using uri_allocator = std::allocator_traits<allocator_type>::template rebind_alloc<
        std::pair<const ir::string_id, ir::resource_id>>;

    /** The id of the last of `size` resources. */
    static ir::resource_id next_before(std::size_t size) noexcept {
        return ir::resource_id{static_cast<std::uint32_t>(size - 1)};
    }

    std::vector<resource_type, resource_allocator> resources_;
    boost::container::map<ir::string_id, ir::resource_id, std::less<>, uri_allocator> by_uri_;
};

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_LOADER_RESOURCES_HPP
