// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The loader's walk: a schema read into the IR, one value in a schema position at a time, on an
 explicit work list, over one copy of the schema; then every reference resolved, each document one
 reaches walked the same way.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_LOADER_WALK_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_LOADER_WALK_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/dialects/keyword_table.hpp>
#include <webcpp/json_schema/detail/json/exact_handler.hpp>
#include <webcpp/json_schema/detail/json/exact_values.hpp>
#include <webcpp/json_schema/detail/json/pointer.hpp>
#include <webcpp/json_schema/detail/json/utf8.hpp>
#include <webcpp/json_schema/detail/loader/dialects.hpp>
#include <webcpp/json_schema/detail/loader/readers.hpp>
#include <webcpp/json_schema/detail/loader/resolve.hpp>
#include <webcpp/json_schema/detail/loader/resources.hpp>
#include <webcpp/json_schema/detail/loader/user_keywords.hpp>
#include <webcpp/json_schema/detail/memory/resource.hpp>
#include <webcpp/json_schema/detail/uri/rfc3986.hpp>
#include <webcpp/json_schema/dialects/dialect.hpp>
#include <webcpp/json_schema/errors.hpp>
#include <webcpp/json_schema/ir/document.hpp>
#include <webcpp/json_schema/ir/ids.hpp>
#include <webcpp/json_schema/ir/keyword.hpp>
#include <webcpp/json_schema/ir/node.hpp>
#include <webcpp/json_schema/traits.hpp>
#include <webcpp/json_schema/validator/options.hpp>

#include <boost/compat/function_ref.hpp>
#include <boost/container/map.hpp>
#include <boost/json/object.hpp>
#include <boost/json/value.hpp>
#include <boost/static_string/static_string.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

namespace webcpp::json_schema::detail {

/**
 The name of the first option a load cannot honour, or nothing: more user vocabularies than the IR
 can name.

 Tip: `validate_schema` is a compile's, and `format_assertion`, `formats`, `content_assertion` and
 `regex_step_budget` the compiler's.
*/
template <class Traits>
std::optional<std::string_view> unread_option(const basic_compile_options<Traits>& o) noexcept {
    if (!user_keywords<Traits>::can_name(o.vocabularies)) {
        return "vocabularies";
    }
    return std::nullopt;
}

/**
 The kind a keyword `name` that nothing read in the dialect `d` knows loads as, or nothing when it
 is refused: `unknown`, which annotates, or `ignored`, which is inert.

 Tip: the kind carries the meaning, so that no reader of the IR asks for the dialect. An `x-` name
 is an extension, which `reject` leaves as its dialect has it.
*/
constexpr std::optional<ir::keyword_kind> kind_of_unknown(unknown_keywords option, dialect d,
                                                          std::string_view name) noexcept {
    using kind = std::optional<ir::keyword_kind>;
    if (option == unknown_keywords::annotate) {
        return ir::keyword_kind::unknown;
    }
    if (option == unknown_keywords::ignore) {
        return ir::keyword_kind::ignored;
    }
    const bool extension = name.starts_with("x-");
    if (option == unknown_keywords::reject && !extension) {
        return std::nullopt;
    }
    switch (d) {
        case dialect::draft4:
        case dialect::draft6:
        case dialect::draft7: return ir::keyword_kind::ignored;
        case dialect::draft2019_09:
        case dialect::draft2020_12: return ir::keyword_kind::unknown;
        case dialect::openapi3_0:
            return extension ? kind(ir::keyword_kind::unknown) : kind(std::nullopt);
    }
    return ir::keyword_kind::unknown;
}

/**
 Whether `name` is an anchor's name in some dialect: `^[A-Za-z_][-A-Za-z0-9._:]*$`.

 Tip: a reference may name an anchor of a resource of another dialect, so what its fragment names
 is asked with this, and only the anchor itself is held to its own dialect.
*/
constexpr bool is_anchor_name(std::string_view name) noexcept {
    const auto letter = [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
    };
    if (name.empty() || !letter(name.front())) {
        return false;
    }
    return std::all_of(name.begin() + 1, name.end(), [&](char c) {
        return letter(c) || (c >= '0' && c <= '9') || c == '-' || c == '.' || c == ':';
    });
}

/**
 Whether `name` is an anchor's name in a dialect of `rules`: 2020-12 has no `:` in one, and
 2019-09 no `_` before the rest.
*/
constexpr bool is_anchor_name(std::string_view name, const dialect_rules& rules) noexcept {
    return is_anchor_name(name) && (rules.underscore_begins_anchor || name.front() != '_') &&
           (rules.colon_in_anchor || name.find(':') == std::string_view::npos);
}

/** What is checked before it is walked: a document, or a schema of a whole OpenAPI document. */
template <class Traits>
struct checked_schema {
    /** Its value. */
    const boost::json::value* value = nullptr;

    /** The document it is in, or itself. */
    const boost::json::value* document = nullptr;

    /** The exact numbers of the document's text, or null. */
    const exact_table<Traits>* exact = nullptr;

    /** The node of `exact` the value has, or one it lacks. */
    std::size_t exact_place = exact_table<Traits>::root;

    /** How it is read, one of the finder's. */
    const resource_dialect* read = nullptr;

    /** The URI the document was retrieved by, or empty for the schema loaded. */
    std::string_view uri{};

    /** The value's JSON Pointer in the document, empty for the document itself. */
    std::string_view pointer{};
};

/** Checks a schema before it is walked. What it refuses, the load refuses. */
template <class Traits>
using document_check =
    boost::compat::function_ref<result<void>(const checked_schema<Traits>& schema)>;

/**
 The loader: a schema walked into a document of the IR, iteratively.

 The schema is copied once into the document, and every keyword's source is a view of that copy; so
 is each document a reference reaches, from the registry, the bundled meta-schemas or the resolver.
 The walk keeps an explicit list of the values in schema positions whose nodes are reserved and not
 yet defined, so that nothing recurses on the schema's depth. It reads a node's keywords before it
 walks the node's subschemas, and walks those in document order, so the fault it reports is the
 first of that order.

 References are resolved once the walk is done, in the order they were read, since any of them may
 name a resource or an anchor read after it. A node is defined once, with its keywords, so a node
 that holds a reference waits, its keywords held back, until every target is known.
 A document or a hidden value a reference reaches is walked at once, and may add references, which
 wait their turn.

 A whole OpenAPI 3.0 document holds schemas and is none. Its resource has a root node that says
 nothing, and each schema a reference reaches in it is a hidden value, checked then, once.

 Tip: a walker reads one schema; it is made, run once and dropped.

 @tparam Traits The traits of the document.
*/
template <class Traits>
class walker {
public:
    /** The document a walk builds. */
    using document_type = ir::basic_document<Traits>;

    /** The allocator of the document and of the walk's tables. */
    using allocator_type = Traits::allocator_type;

    /**
     A walker which finds its dialects in `dialects`, with `options`; each must outlive it, as what
     `check` refers to must. It checks every document but the bundled ones with `check`, when
     there is one. `operands`, when there is one, keeps the exact numbers of the values the walk
     copies.
    */
    walker(dialect_finder<Traits>& dialects, const basic_compile_options<Traits>& options,
           allocator_type allocator, std::optional<document_check<Traits>> check = std::nullopt,
           exact_values<Traits>* operands = nullptr)
        : dialects_(dialects),
          options_(options),
          check_(check),
          operands_(operands),
          build_(allocator),
          user_keywords_(options.vocabularies, allocator),
          keywords_(rebind<ir::keyword>(allocator)),
          held_keywords_(rebind<ir::keyword>(allocator)),
          held_nodes_(rebind<held_node>(allocator)),
          references_(rebind<open_reference>(allocator)),
          resolved_(1, rebind<uri_buffer>(allocator)),
          fragment_(rebind<char>(allocator)),
          anchors_(anchor_less(), rebind<std::pair<const anchor_key, ir::node_id>>(allocator)) {}

    /** Not copyable: one walker builds one document. */
    walker(const walker&) = delete;
    /** Not copyable: one walker builds one document. */
    walker& operator=(const walker&) = delete;

    /**
     Walks `root` into a document.

     @param root The schema.
     @param exact The exact numbers of the text `root` was parsed from, or nullptr.
     @return The document, or the diagnostic of the first fault.
    */
    result<document_type> run(const boost::json::value& root, const exact_table<Traits>* exact) {
        if (const auto refused = refuse_options(); !refused) {
            return refused.error();
        }
        const auto base = root_base();
        if (!base) {
            return base.error();
        }
        const auto opened = open_document({.value = build_.copy(root), .exact = exact}, *base,
                                          dialects_.default_one());
        if (!opened) {
            return opened.error();
        }
        if (const auto r = walk_queued(); !r) {
            return r.error();
        }
        if (const auto r = resolve_references(); !r) {
            return r.error();
        }
        for (const held_node& held : held_nodes_) {
            const std::span<const ir::keyword> all(held_keywords_);
            build_.doc.define(held.node, ir::node_kind::object,
                              all.subspan(held.first, held.count));
        }
        build_.resources.add_to(build_.doc);
        build_.doc.set_root(build_.resources[*opened].root);
        return std::move(build_.doc);
    }

private:
    template <class T>
    using rebind = std::allocator_traits<allocator_type>::template rebind_alloc<T>;

    /** A node whose keywords wait for their references' targets, and where they are held. */
    struct held_node {
        /** The node. */
        ir::node_id node{};
        /** The first of its keywords, in `held_keywords_`. */
        std::size_t first = 0;
        /** How many it has. */
        std::size_t count = 0;
    };

    /** A URI the URL policy writes. */
    using uri_buffer = dialect_finder<Traits>::uri_buffer;

    /**
     Where the load resolves a URI, one at a time: the next one resolved writes over it.

     Tip: in the allocator, not on the stack. A load may run inside another, the meta-schema's
     inside the schema's, and a target may have 64 KiB of stack.
    */
    uri_buffer& resolved() noexcept { return resolved_.front(); }

    /** The base URI of a document without one. */
    static constexpr std::string_view default_base = "urn:webcpp:root";

    /** An anchor's resource, name and dynamism: what makes one unique (invariant 10). */
    using anchor_key = std::tuple<ir::resource_id, ir::string_id, bool>;

    /** The order of @ref anchor_key, never a hash, so that names chosen to collide cost nothing. */
    using anchor_less = std::less<>;

    /**
     Refuses `default_dialect` outside the set, then an option a load cannot honour yet, naming
     it: `where` is `"options"`.
    */
    [[nodiscard]] result<void> refuse_options() const {
        if (options_.default_dialect && dialects_.official(*options_.default_dialect) == nullptr) {
            const dialect d = *options_.default_dialect;
            const std::string_view uri = d == dialect::openapi3_0 ? "openapi3_0" : uri_of(d);
            return make_diagnostic(errc::unknown_dialect, "options", uri);
        }
        if (const auto name = unread_option(options_)) {
            return make_diagnostic(errc::invalid_keyword_value, "options", *name);
        }
        return {};
    }

    /**
     The root's retrieval URI without its fragment, and its normalized form for lookup.

     @return Both forms; or, `where` `"options"`, @ref errc::invalid_uri for a `base_uri` that is no
     URI reference, and @ref errc::unresolvable_reference for one that is not absolute.
    */
    result<resource_uris> root_base() {
        const std::string_view given = options_.base_uri;
        if (given.empty()) {
            const ir::string_id uri = build_.doc.intern(default_base);
            return resource_uris{.canonical = uri, .base = uri};
        }
        if (is_uri_reference(given) && !Traits::url_policy::is_absolute(given)) {
            return make_diagnostic(errc::unresolvable_reference, "options", given);
        }
        if (!Traits::url_policy::resolve(given, "", resolved())) {
            return make_diagnostic(errc::invalid_uri, "options", given);
        }
        return resource_uris{
            .canonical = build_.doc.intern(resolved()),
            .base = build_.doc.intern(rfc3986::before(given, given.find('#'))),
        };
    }

    /**
     `read`, once the user keywords active in it are known to have names of their own; else
     @ref errc::vocabulary_conflict, `where` `"options"` and `what` the name.

     Tip: the program's mistake, not the schema's, so it is told whatever the schema holds.
    */
    result<const resource_dialect*> admit(const resource_dialect* read) {
        const auto name = user_keywords_.conflict(*read, [&](std::string_view word) {
            return is_resource_keyword(word, read->dialect->rules) ||
                   rule_of(*read, word) != nullptr;
        });
        if (name) {
            return make_diagnostic(errc::vocabulary_conflict, "options", *name);
        }
        return read;
    }

    /**
     The dialect of a resource whose root, at `where` of the current resource, is `root`: its
     `$schema`, else `inherited`; or the refusal of the `$schema`, or of @ref admit.
    */
    result<const resource_dialect*> dialect_of(const boost::json::object* root,
                                               const resource_dialect* inherited,
                                               ir::pointer_id where) {
        const boost::json::value* schema = root == nullptr ? nullptr : root->if_contains("$schema");
        if (schema == nullptr) {
            return admit(inherited);
        }
        const auto* uri = schema->if_string();
        if (uri == nullptr) {
            return build_.refusal_at_member(errc::invalid_keyword_value, where, "$schema",
                                            "$schema");
        }
        const auto found = dialects_.find(*uri, resolved());
        if (found) {
            return admit(*found);
        }
        const diagnostic fault = found.error();
        return fault.where.empty()
                   ? build_.refusal_at_member(fault.code, where, "$schema", fault.what)
                   : fault;
    }

    /** An id as written, the URI it gives and the name its fragment gives. */
    struct id_text {
        /** As written. */
        std::string_view written{};

        /** The URI, without a fragment. */
        std::string_view uri{};

        /** The plain name in the fragment, or `""`. */
        std::string_view anchor{};
    };

    /** The rules of the dialect the open resource `id` is read by. */
    [[nodiscard]] const dialect_rules& rules_of(ir::resource_id id) const noexcept {
        return build_.resources[id].entry->dialect->rules;
    }

    /**
     The id of the schema `object` at `where` of the current resource, read by `rules`.

     Tip: where a fragment may be a name, one that is not names nothing, and is no fault: schemas
     are generated with their own pointers as ids.

     @return Nothing when it has none, else the id; or the refusal of a value that is not a string
     or not UTF-8, or of one that is not an RFC 3986 URI-reference or whose fragment is not empty
     where no fragment is a name (`errc::invalid_uri`).
    */
    result<std::optional<id_text>> read_id(const boost::json::object& object,
                                           const dialect_rules& rules, ir::pointer_id where) {
        const boost::json::value* id = id_of(object, rules);
        if (id == nullptr) {
            return std::optional<id_text>{};
        }
        const auto* text = id->if_string();
        if (text == nullptr || !is_valid_utf8(*text)) {
            return build_.refusal_at_member(errc::invalid_keyword_value, where, rules.id, rules.id);
        }
        const std::string_view written = *text;
        const std::size_t hash = written.find('#');
        const std::string_view fragment =
            hash == std::string_view::npos ? std::string_view() : written.substr(hash + 1);
        if (!is_uri_reference(written) || (!rules.fragment_id_is_anchor && !fragment.empty())) {
            return build_.refusal_at_member(errc::invalid_uri, where, rules.id, written);
        }
        return std::optional<id_text>(id_text{
            .written = written,
            .uri = rfc3986::before(written, hash),
            .anchor = is_anchor_name(fragment, rules) ? fragment : std::string_view(),
        });
    }

    /** Reserves the resource of the document `fetched`, whose URIs are `retrieval`. */
    ir::resource_id reserve_document(const fetched_document<Traits>& fetched,
                                     const resource_uris& retrieval) {
        if (operands_ != nullptr && fetched.exact != nullptr && !fetched.exact->empty()) {
            resource_of<allocator_type> scratch(build_.get_allocator());
            operands_->add(build_.doc.value(fetched.value), *fetched.exact,
                           build_.doc.string(retrieval.canonical), scratch.get());
        }
        return build_.resources.reserve({
            .uris = retrieval,
            .parent = build_.resources.next(),
            .view = fetched.value,
            .exact = fetched.exact,
        });
    }

    /**
     Opens the resource of the whole OpenAPI document `fetched`, found by `uri`, whose `openapi` is
     `version`. Nothing in it is read until a reference reaches it.

     @return Its resource, or the refusal of a validator whose set lacks OpenAPI 3.0
     (`errc::unknown_dialect`), or of @ref admit.
    */
    result<ir::resource_id> open_whole_document(const fetched_document<Traits>& fetched,
                                                ir::string_id uri, std::string_view version) {
        const ir::resource_id id = reserve_document(fetched, {.canonical = uri, .base = uri});
        loading_resource<Traits>& resource = build_.resources[id];
        resource.entry = dialects_.official(dialect::openapi3_0);
        if (resource.entry == nullptr) {
            build_.enter(id);
            return build_.refusal_at_member(errc::unknown_dialect, ir::empty_pointer, "openapi",
                                            version);
        }
        if (const auto r = admit(resource.entry); !r) {
            return r.error();
        }
        resource.whole_document = true;
        resource.root = build_.reserve(build_.doc.value(fetched.value), id, ir::empty_pointer);
        build_.doc.define(resource.root, ir::node_kind::object, {});
        (void)build_.resources.name(uri, id);  // no resource was found by it
        return id;
    }

    /**
     Checks the schema of the node `reached`, which a reference just reached in a whole OpenAPI
     document, when there is a check.
    */
    result<void> check_reached(ir::node_id reached) {
        if (!check_) {
            return {};
        }
        const ir::node& node = build_.doc.at(reached);
        const loading_resource<Traits>& resource = build_.resources[node.resource];
        basic_string<Traits> pointer = build_.empty_string();
        build_.doc.write_pointer(node.pointer, pointer);
        build_.enter(node.resource);
        return (*check_)({
            .value = &build_.value_of(reached),
            .document = &build_.doc.value(resource.view),
            .exact = resource.exact,
            .exact_place = build_.exact_place(node.pointer),
            .read = resource.entry,
            .uri = build_.doc.string(resource.uris.canonical),
            .pointer = pointer,
        });
    }

    /**
     Reserves the root of the document `fetched`, opens its resource and queues it.

     @param fetched The document's copy of it, and its exact numbers.
     @param retrieval Its base before its `$id`, and the normalized URI that still finds it.
     @param inherited The dialect it has without a `$schema`.
     @return Its resource, or the refusal of its `$schema`, of the check or of its `$id`.
    */
    result<ir::resource_id> open_document(const fetched_document<Traits>& fetched,
                                          resource_uris retrieval,
                                          const resource_dialect* inherited) {
        const boost::json::value& root = build_.doc.value(fetched.value);
        const ir::resource_id id = reserve_document(fetched, retrieval);
        build_.resources[id].root = build_.queue({
            .value = &root,
            .resource = id,
            .view = fetched.value,
        });
        build_.enter(id);
        const std::optional<document_check<Traits>> check = check_;
        if (check && !fetched.bundled) {
            const auto entry = dialect_of(root.if_object(), inherited, ir::empty_pointer);
            if (!entry) {
                return entry.error();
            }
            const std::string_view uri = id == ir::resource_id{0}
                                             ? std::string_view()
                                             : build_.doc.string(retrieval.canonical);
            if (const auto r = (*check)({
                    .value = &root,
                    .document = &root,
                    .exact = fetched.exact,
                    .read = *entry,
                    .uri = uri,
                });
                !r) {
                return r.error();
            }
        }
        if (const auto r = open_resource(id, root.if_object(), retrieval, inherited); !r) {
            return r.error();
        }
        // Not one's own URI: a document without a base names nothing by the default one.
        const std::string_view uri = build_.doc.string(retrieval.canonical);
        if (uri != default_base && !build_.resources.name(retrieval.canonical, id)) {
            return build_.refusal(errc::duplicate_resource, ir::empty_pointer, uri);
        }
        return id;
    }

    /**
     Opens the resource `id`, whose root is `object`: its dialect, and its URI, its id resolved
     against the inherited base, or that base when there is no id. The current resource is the one
     its `place` is in.

     Tip: the id of a document's root is the one its own dialect reads, and an embedded resource's
     the one the dialect around it read, which made it a resource.

     @return Nothing, or the refusal of its `$schema` or its id, at its place:
     @ref errc::duplicate_resource when another resource has its URI.
    */
    result<void> open_resource(ir::resource_id id, const boost::json::object* object,
                               resource_uris uris, const resource_dialect* inherited) {
        const ir::pointer_id where = build_.resources[id].place;
        const auto entry = dialect_of(object, inherited, where);
        if (!entry) {
            return entry.error();
        }
        const bool embedded = build_.resources[id].parent != id;
        const dialect_rules& rules = (embedded ? inherited : *entry)->dialect->rules;
        if (object != nullptr) {
            const auto written = read_id(*object, rules, where);
            if (!written) {
                return written.error();
            }
            if (*written) {
                if (!(*written)->uri.empty()) {
                    if (!Traits::url_policy::resolve(build_.doc.string(uris.base), (*written)->uri,
                                                     resolved())) {
                        return build_.refusal_at_member(errc::invalid_uri, where, rules.id,
                                                        (*written)->written);
                    }
                    uris.canonical = build_.doc.intern(resolved());
                }
                uris.base = uris.canonical;
            }
        }
        if (!build_.resources.name(uris.canonical, id)) {
            return build_.refusal_at_member(errc::duplicate_resource, where, rules.id,
                                            build_.doc.string(uris.canonical));
        }
        auto& resource = build_.resources[id];
        resource.uris = uris;
        resource.entry = *entry;
        return {};
    }

    /** Walks every value queued, and those each one queues. */
    result<void> walk_queued() {
        while (!build_.work.empty()) {
            const pending p = build_.work.back();
            build_.work.pop_back();
            if (auto r = walk_one(p); !r) {
                return r;
            }
        }
        return {};
    }

    /** Sets the target of every reference read, in order, those of the documents reached too. */
    result<void> resolve_references() {
        for (std::size_t i = 0; i < references_.size(); ++i) {
            const open_reference ref = references_[i];
            const auto target = target_of(ref);
            if (!target) {
                return target.error();
            }
            set_target(held_keywords_[ref.keyword].data, *target);
            if (auto r = walk_queued(); !r) {  // a hidden value the pointer reached
                return r;
            }
        }
        return {};
    }

    /**
     Sets the target of a reference just resolved, its fragment still in `fragment_`.

     A `$dynamicRef` is bookended, a lookup in the dynamic scope, when its fragment is the name of
     a dynamic anchor of the very node it resolves to: a pointer to that node makes it a plain one
     (2020-12 core 8.2.3.2). A `$recursiveRef` is when that node roots a resource with
     `"$recursiveAnchor": true` (2019-09 core 8.2.4.2.2).
    */
    void set_target(ir::payload& reference, ir::node_id target) {
        if (auto* plain = std::get_if<ir::reference>(&reference)) {
            plain->target = target;
            return;
        }
        auto& dynamic = std::get<ir::dynamic_reference>(reference);
        dynamic.initial_target = target;
        if (dynamic.form == ir::dynamic_form::recursive) {
            const loading_resource<Traits>& resource =
                build_.resources[build_.doc.at(target).resource];
            dynamic.bookended = resource.recursive_anchor && resource.root == target;
            return;
        }
        if (!is_anchor_name(fragment_)) {
            return;
        }
        dynamic.anchor = build_.doc.intern(fragment_);
        dynamic.bookended =
            anchors_.contains(anchor_key{build_.doc.at(target).resource, dynamic.anchor, true});
    }

    /**
     The node `ref` refers to.

     @return The node; or the refusal of a URI too long for the URL policy
     (@ref errc::invalid_uri), of one no document answers, of a fragment that is not a JSON Pointer
     or points at nothing (@ref errc::invalid_json_pointer), of a name no anchor has
     (@ref errc::unresolvable_reference), of a whole OpenAPI document or a boolean that is no
     schema (@ref errc::not_a_schema), or of what the check refuses in an OpenAPI document.
    */
    result<ir::node_id> target_of(const open_reference& ref) {
        build_.enter(ref.resource);
        const std::string_view written = build_.doc.string(ref.uri);
        const std::string_view base = build_.doc.string(build_.resources[ref.resource].uris.base);
        if (!Traits::url_policy::resolve(base, written, resolved())) {
            return build_.refusal(errc::invalid_uri, ref.where, written);
        }
        const std::string_view absolute = resolved();
        const std::size_t hash = absolute.find('#');
        // Both read before a document is loaded, which resolves URIs of its own.
        decode_fragment(
            hash == std::string_view::npos ? std::string_view() : absolute.substr(hash + 1),
            fragment_);
        // A fragment alone names the current resource without a lookup by URI.
        if (written.starts_with('#')) {
            return node_named(ref, ref.resource, written);
        }
        const auto found = find_or_load(ref, rfc3986::before(absolute, hash));
        if (!found) {
            return found.error();
        }
        build_.enter(ref.resource);
        return node_named(ref, *found, written);
    }

    /** The resource found by `uri`, or the document it names, loaded and walked. */
    result<ir::resource_id> find_or_load(const open_reference& ref, std::string_view uri) {
        const ir::string_id name = build_.doc.intern(uri);
        if (const auto known = build_.resources.find(name)) {
            return *known;
        }
        const auto fetched = fetch(name, ref.where);
        if (!fetched) {
            return fetched.error();
        }
        if (const auto version = openapi3_0_version(build_.doc.value(fetched->value))) {
            return open_whole_document(*fetched, name, *version);
        }
        auto opened = open_document(*fetched, {.canonical = name, .base = name},
                                    build_.resources[ref.resource].entry);
        if (!opened) {
            return opened.error();
        }
        if (const auto r = walk_queued(); !r) {
            return r.error();
        }
        return *opened;
    }

    /** The document `uri` names, for the reference at `where`, as @ref fetch_document finds it. */
    result<fetched_document<Traits>> fetch(ir::string_id uri, ir::pointer_id where) {
        // The resolver is asked once for a document that is a meta-schema too.
        if (const auto* known = dialects_.resolved(build_.doc.string(uri))) {
            return fetched_document<Traits>{.value = build_.copy(*known), .exact = nullptr};
        }
        return fetch_document(build_, options_, build_.doc.string(uri), where);
    }

    /**
     Refuses the node a pointer found when its value is a boolean and its dialect has no boolean
     schemas, as @ref errc::not_a_schema at its place: a boolean that one of its keywords takes
     beside a schema, such as `additionalProperties`, has a node, and is no schema for that.
    */
    result<void> check_schema(ir::node_id node) {
        const ir::resource_id resource = build_.doc.at(node).resource;
        if (!build_.value_of(node).is_bool() || rules_of(resource).boolean_schemas) {
            return {};
        }
        build_.enter(resource);
        return build_.refusal(errc::not_a_schema, build_.doc.at(node).pointer, "");
    }

    /** The node the JSON Pointer in `fragment_` finds in `resource`, for `ref`, as `written`. */
    result<ir::node_id> node_pointed_at(const open_reference& ref, ir::resource_id resource,
                                        std::string_view written) {
        const std::string_view pointer = fragment_;
        const std::size_t known = build_.doc.size();
        std::optional<ir::node_id> node;
        if (is_valid_utf8(pointer) && is_valid_pointer(pointer)) {
            node = node_at_pointer(build_, resource, pointer);
        }
        if (!node) {
            return build_.refusal(errc::invalid_json_pointer, ref.where, written);
        }
        if (build_.resources[resource].whole_document && build_.doc.size() != known) {
            if (const auto r = check_reached(*node); !r) {
                return r.error();
            }
        }
        if (const auto r = check_schema(*node); !r) {
            return r.error();
        }
        return *node;
    }

    /** The node the fragment in `fragment_` names in `resource`, for `ref`, as `written`. */
    result<ir::node_id> node_named(const open_reference& ref, ir::resource_id resource,
                                   std::string_view written) {
        const std::string_view fragment = fragment_;
        if (fragment.empty()) {
            if (build_.resources[resource].whole_document) {
                return build_.refusal(errc::not_a_schema, ref.where, written);
            }
            return build_.resources[resource].root;
        }
        if (fragment.starts_with('/')) {
            return node_pointed_at(ref, resource, written);
        }
        if (is_anchor_name(fragment)) {
            const auto anchor =
                anchors_.find(anchor_key{resource, build_.doc.intern(fragment), false});
            if (anchor != anchors_.end()) {
                return anchor->second;
            }
        }
        return build_.refusal(errc::unresolvable_reference, ref.where, written);
    }

    /** Defines the node of `p` from its value, and queues its subschemas in document order. */
    result<void> walk_one(const pending& p) {
        // A resource not open yet has no URI: what is refused there is spelled from the one it
        // lies in.
        const loading_resource<Traits> resource = build_.resources[p.resource];
        const bool opens = resource.entry == nullptr;
        build_.enter(opens ? resource.parent : p.resource);
        if (p.depth > options_.max_schema_depth) {
            return build_.refusal(errc::schema_too_deep, opens ? resource.place : p.pointer, "");
        }
        if (opens) {
            const loading_resource<Traits>& outer = build_.resources[resource.parent];
            if (auto r = open_resource(p.resource, p.value->if_object(), outer.uris, outer.entry);
                !r) {
                return r;
            }
            build_.enter(p.resource);
        }
        const bool* b = p.value->if_bool();
        if (b != nullptr && (p.boolean_too || rules_of(p.resource).boolean_schemas)) {
            build_.doc.define(p.node, *b ? ir::node_kind::always_valid : ir::node_kind::never_valid,
                              {});
            return {};
        }
        const auto* object = p.value->if_object();
        if (object == nullptr) {
            return build_.refusal(errc::not_a_schema, p.pointer, "");
        }
        // Up to draft 7 a `$ref` is read alone, and what is beside it, the ids too, says nothing.
        const bool alone = rules_of(p.resource).ref_hides_siblings && object->contains("$ref");
        if (!alone) {
            if (auto r = read_resource_keywords(p, *object); !r) {
                return r;
            }
        }
        const std::size_t queued = build_.work.size();
        // An empty object has no keyword whose source needs its view.
        const ir::value_id view = object->empty() ? ir::no_value : build_.view_of(p);
        keywords_.clear();
        const std::size_t first_reference = references_.size();
        for (const auto& member : *object) {
            const bool hidden = alone && member.key() != "$ref";
            if (auto r = hidden ? hide_member(p, view, member.key())
                                : read_member(p, view, member.key(), member.value());
                !r) {
                return r;
            }
        }
        // The work list is a stack: its children reversed, the first in source order comes out
        // first.
        std::reverse(build_.work.begin() + static_cast<std::ptrdiff_t>(queued), build_.work.end());
        if (references_.size() != first_reference) {
            hold(p.node, first_reference);
            return {};
        }
        build_.doc.define(p.node, ir::node_kind::object, keywords_);
        return {};
    }

    /**
     Holds back the keywords of `node`, whose references are those from `first_reference` on, each
     naming its keyword by its place in `keywords_` until here.
    */
    void hold(ir::node_id node, std::size_t first_reference) {
        const std::size_t first = held_keywords_.size();
        held_keywords_.insert(held_keywords_.end(), keywords_.begin(), keywords_.end());
        held_nodes_.push_back({.node = node, .first = first, .count = keywords_.size()});
        for (std::size_t i = first_reference; i < references_.size(); ++i) {
            references_[i].keyword += first;
        }
    }

    /**
     Whether `name` is a resource keyword of a dialect of `rules`, read before the table and never
     an IR keyword. OpenAPI 3.0, without an id, has none: `$schema` is unknown there.
    */
    static bool is_resource_keyword(std::string_view name, const dialect_rules& rules) noexcept {
        if (rules.id.empty()) {
            return false;
        }
        return name == "$schema" || name == rules.id || (rules.has_anchor && name == "$anchor") ||
               (rules.has_dynamic_anchor && name == "$dynamicAnchor") ||
               (rules.has_recursive_anchor && name == "$recursiveAnchor") ||
               (rules.has_vocabulary && name == "$vocabulary");
    }

    /**
     Reads the resource keywords of the node of `p`: `$schema` and `$vocabulary` for their shape,
     and those that name it, the fragment of its id, `$anchor`, `$dynamicAnchor` and
     `$recursiveAnchor`. The id's URI was read when its resource opened; a hidden node's, which
     opens none, is read here for its shape, and its anchors name nothing.
    */
    result<void> read_resource_keywords(const pending& p, const boost::json::object& object) {
        const dialect_rules& rules = rules_of(p.resource);
        if (rules.id.empty()) {
            return {};
        }
        if (const auto* schema = object.if_contains("$schema");
            schema != nullptr && !schema->is_string()) {
            return build_.refusal_at_member(errc::invalid_keyword_value, p.pointer, "$schema",
                                            "$schema");
        }
        if (const auto* vocabulary =
                rules.has_vocabulary ? object.if_contains("$vocabulary") : nullptr;
            vocabulary != nullptr) {
            const auto* members = vocabulary->if_object();
            if (members == nullptr || !std::ranges::all_of(*members, [](const auto& member) {
                    return member.value().is_bool();
                })) {
                return build_.refusal_at_member(errc::invalid_keyword_value, p.pointer,
                                                "$vocabulary", "$vocabulary");
            }
        }
        const auto id = read_id(object, rules, p.pointer);
        if (!id) {
            return id.error();
        }
        if (*id && !(*id)->anchor.empty()) {
            if (auto r = add_anchor(p, rules.id, (*id)->anchor, false, (*id)->written); !r) {
                return r;
            }
        }
        if (const auto* name = rules.has_anchor ? object.if_contains("$anchor") : nullptr) {
            if (auto r = read_anchor(p, "$anchor", *name, rules); !r) {
                return r;
            }
        }
        if (const auto* name =
                rules.has_dynamic_anchor ? object.if_contains("$dynamicAnchor") : nullptr) {
            if (auto r = read_anchor(p, "$dynamicAnchor", *name, rules); !r) {
                return r;
            }
        }
        const auto* recursive =
            rules.has_recursive_anchor ? object.if_contains("$recursiveAnchor") : nullptr;
        return recursive == nullptr ? result<void>() : read_recursive_anchor(p, *recursive);
    }

    /**
     Reads the anchor of the node of `p` that its keyword `keyword`, `$anchor` or `$dynamicAnchor`,
     names by `value`; the second is also a plain one.

     @return Nothing, or the refusal of a name that is no anchor's in a dialect of `rules`, or of
     @ref add_anchor.
    */
    result<void> read_anchor(const pending& p, std::string_view keyword,
                             const boost::json::value& value, const dialect_rules& rules) {
        const auto* text = value.if_string();
        if (text == nullptr || !is_anchor_name(*text, rules)) {
            return build_.refusal_at_member(errc::invalid_keyword_value, p.pointer, keyword,
                                            keyword);
        }
        if (keyword == "$dynamicAnchor") {
            if (auto r = add_anchor(p, keyword, *text, true, *text); !r) {
                return r;
            }
        }
        return add_anchor(p, keyword, *text, false, *text);
    }

    /**
     Reads the `$recursiveAnchor` `value` of the node of `p`: `true` at the root of a resource is a
     dynamic anchor without a name, and anywhere else says nothing.
    */
    result<void> read_recursive_anchor(const pending& p, const boost::json::value& value) {
        const bool* recursive = value.if_bool();
        if (recursive == nullptr) {
            return build_.refusal_at_member(errc::invalid_keyword_value, p.pointer,
                                            "$recursiveAnchor", "$recursiveAnchor");
        }
        loading_resource<Traits>& resource = build_.resources[p.resource];
        if (!*recursive || resource.root != p.node) {
            return {};
        }
        resource.recursive_anchor = true;
        return add_anchor(p, "$recursiveAnchor", "", true, "");
    }

    /**
     Records the anchor `text` of the node of `p`, which its keyword `keyword` names by `written`.

     @return Nothing, or the refusal of a name that another node of the resource already has
     (`errc::duplicate_anchor`).
    */
    result<void> add_anchor(const pending& p, std::string_view keyword, std::string_view text,
                            bool dynamic, std::string_view written) {
        if (p.hidden) {
            return {};
        }
        const ir::string_id name = build_.doc.intern(text);
        const auto [at, added] =
            anchors_.try_emplace(anchor_key{p.resource, name, dynamic}, p.node);
        if (!added) {
            if (at->second == p.node) {
                return {};
            }
            return build_.refusal_at_member(errc::duplicate_anchor, p.pointer, keyword, written);
        }
        build_.doc.add_anchor({
            .resource = p.resource,
            .name = name,
            .target = p.node,
            .dynamic = dynamic,
        });
        return {};
    }

    /**
     The row of `name` in the table of a resource read as `read`, or nullptr when no active
     vocabulary has it, or when it is an older draft's and the options leave those out.
    */
    [[nodiscard]] const keyword_rule* rule_of(const resource_dialect& read,
                                              std::string_view name) const noexcept {
        const keyword_rule* rule = rule_named(read.dialect->keywords, name);
        if (rule == nullptr || (rule->vocabulary & read.vocabularies) == 0 ||
            (rule->compatibility && !options_.compatibility_keywords)) {
            return nullptr;
        }
        return rule;
    }

    /**
     Reads the member `name` of the node of `p`, whose value `view` views, into a keyword: through
     its dialect's table, or as a user vocabulary's or an unknown one, whose value is data.
    */
    result<void> read_member(const pending& p, ir::value_id view, std::string_view name,
                             const boost::json::value& v) {
        if (is_resource_keyword(name, rules_of(p.resource))) {
            return {};
        }
        const auto name_id = intern_name(p, name);
        if (!name_id) {
            return name_id.error();
        }
        const ir::value_id source = build_.view_of_member(view, *name_id);
        const resource_dialect& read = *build_.resources[p.resource].entry;
        const keyword_rule* found = rule_of(read, name);
        if (found == nullptr) {
            if (const auto place = user_keywords_.find(read, name)) {
                return read_user(p, *place, *name_id, v, source);
            }
            return read_unknown(p, *name_id, source);
        }
        const keyword_rule rule = meant_by(*found, p.value->get_object(), v);
        const ir::pointer_id at = build_.member_pointer(p.pointer, *name_id);
        if (rule.read == reader::dependencies) {
            return read_dependencies(rule, p, v, at, *name_id, source);
        }
        if (auto r = refuse_both(rule, p, at, "$defs"); !r) {
            return r;
        }
        auto data = build_.read_payload(rule, p, v, at, source);
        if (!data) {
            return data.error();
        }
        const auto* plain = std::get_if<ir::reference>(&*data);
        const auto* dynamic = std::get_if<ir::dynamic_reference>(&*data);
        if (plain != nullptr || dynamic != nullptr) {
            references_.push_back({
                .resource = p.resource,
                .where = at,
                .uri = plain != nullptr ? plain->uri : dynamic->uri,
                .keyword = keywords_.size(),
            });
        }
        add_keyword(rule.kind, *name_id, source, *data);
        return {};
    }

    /**
     Keeps the member `name` of the node of `p`, whose value `view` views and whose `$ref` hides
     it, as a keyword nothing reads. `$schema` is none: it said the dialect that hides the others.
    */
    result<void> hide_member(const pending& p, ir::value_id view, std::string_view name) {
        if (name == "$schema") {
            return {};
        }
        const auto name_id = intern_name(p, name);
        if (!name_id) {
            return name_id.error();
        }
        const ir::value_id source = build_.view_of_member(view, *name_id);
        add_keyword(ir::keyword_kind::ignored, *name_id, source, ir::constant{.value = source});
        return {};
    }

    /** The name of a member of the node of `p`, or the refusal of one that is not UTF-8. */
    result<ir::string_id> intern_name(const pending& p, std::string_view name) {
        if (!is_valid_utf8(name)) {
            return build_.refusal(errc::invalid_keyword_value, p.pointer, "a name not UTF-8");
        }
        return build_.doc.intern(name);
    }

    /**
     Reads the user keyword at `place`, named `name`, whose value is `v`: the keyword, or the
     refusal of a value its `check` does not take (`errc::invalid_keyword_value`).
    */
    result<void> read_user(const pending& p, ir::user_payload place, ir::string_id name,
                           const boost::json::value& v, ir::value_id source) {
        const auto& keyword = options_.vocabularies[place.vocabulary].keywords[place.keyword];
        if (!keyword.check(v)) {
            return build_.refusal_at_member(errc::invalid_keyword_value, p.pointer, keyword.name,
                                            keyword.name);
        }
        add_keyword(ir::keyword_kind::user, name, source, place);
        return {};
    }

    /**
     Reads a keyword nothing read knows, named `name`, as the options say, its value data: the
     keyword, or the refusal of one the options or its dialect reject (`errc::unknown_keyword`).
    */
    result<void> read_unknown(const pending& p, ir::string_id name, ir::value_id source) {
        const std::string_view text = build_.doc.string(name);
        const dialect d = build_.resources[p.resource].entry->dialect->id;
        const auto kind = kind_of_unknown(options_.unknown, d, text);
        if (!kind) {
            return build_.refusal_at_member(errc::unknown_keyword, p.pointer, text, text);
        }
        add_keyword(*kind, name, source, ir::constant{.value = source});
        return {};
    }

    /**
     Reads `dependencies`, at `at` in the node of `p`, into a `dependent_required` and a
     `dependent_schemas`, each when it has a member of its form, and both of its name.

     Tip: an empty one is `ignored`: it says nothing, and stays in the document. One that holds
     only what a vocabulary left out would read is unknown, as its keyword would be.
    */
    result<void> read_dependencies(const keyword_rule& rule, const pending& p,
                                   const boost::json::value& v, ir::pointer_id at,
                                   ir::string_id name, ir::value_id source) {
        const auto split = build_.read_dependencies(rule, p, v, at, source);
        if (!split) {
            return split.error();
        }
        if (!split->required && !split->schemas) {
            if (!v.get_object().empty()) {
                return read_unknown(p, name, source);
            }
            add_keyword(ir::keyword_kind::ignored, name, source, ir::constant{.value = source});
            return {};
        }
        if (split->required) {
            if (auto r = refuse_both(rule, p, at, "dependentRequired"); !r) {
                return r;
            }
            add_keyword(ir::keyword_kind::dependent_required, name, source, *split->required);
        }
        if (split->schemas) {
            if (auto r = refuse_both(rule, p, at, "dependentSchemas"); !r) {
                return r;
            }
            add_keyword(ir::keyword_kind::dependent_schemas, name, source, *split->schemas);
        }
        return {};
    }

    /** Adds a keyword to those of the node being read. */
    void add_keyword(ir::keyword_kind kind, ir::string_id name, ir::value_id source,
                     const ir::payload& data) {
        keywords_.push_back({.kind = kind, .name = name, .source = source, .data = data});
    }

    /**
     Refuses the keyword of `rule`, at `at` in the schema of `p`, when it is an older draft's and
     the schema has `newer` too, the same keyword (`errc::duplicate_keyword`, its `what` naming
     both).

     Tip: a node holds one keyword of a kind (invariant 4), and neither name may be dropped: each
     has schemas a reference may reach, or names an instance must have.
    */
    result<void> refuse_both(const keyword_rule& rule, const pending& p, ir::pointer_id at,
                             std::string_view newer) {
        if (!rule.compatibility || !p.value->get_object().contains(newer)) {
            return {};
        }
        boost::static_strings::static_string<64> both(rule.name);
        both += " and ";
        both += newer;
        return build_.refusal(errc::duplicate_keyword, at, both);
    }

    dialect_finder<Traits>& dialects_;
    const basic_compile_options<Traits>& options_;
    /** What checks each document, when something does. */
    std::optional<document_check<Traits>> check_;
    /** Where a meta-schema compile keeps the exact values of its numeric operands. */
    exact_values<Traits>* operands_;
    builder<Traits> build_;
    /** The keywords of the options' vocabularies. */
    user_keywords<Traits> user_keywords_;
    std::vector<ir::keyword, rebind<ir::keyword>> keywords_;
    std::vector<ir::keyword, rebind<ir::keyword>> held_keywords_;
    std::vector<held_node, rebind<held_node>> held_nodes_;
    std::vector<open_reference, rebind<open_reference>> references_;
    /** The buffer of @ref resolved. */
    std::vector<uri_buffer, rebind<uri_buffer>> resolved_;
    /** The fragment of the reference being resolved, decoded. */
    basic_string<Traits> fragment_;
    boost::container::map<anchor_key, ir::node_id, anchor_less,
                          rebind<std::pair<const anchor_key, ir::node_id>>>
        anchors_;
};

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_LOADER_WALK_HPP
