// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 What a `$schema` names: a dialect of the validator's set, or a custom meta-schema, found in the
 registry, among the bundled ones or by the resolver, whose `$vocabulary` says what is read.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_LOADER_DIALECTS_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_LOADER_DIALECTS_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/dialects/keyword_table.hpp>
#include <webcpp/json_schema/detail/json/deep_copy.hpp>
#include <webcpp/json_schema/detail/json/pointer.hpp>
#include <webcpp/json_schema/detail/json/value_arena.hpp>
#include <webcpp/json_schema/detail/loader/resources.hpp>
#include <webcpp/json_schema/detail/meta_schemas/index.hpp>
#include <webcpp/json_schema/dialects/dialect.hpp>
#include <webcpp/json_schema/errors.hpp>
#include <webcpp/json_schema/ir/node.hpp>
#include <webcpp/json_schema/json/parse.hpp>
#include <webcpp/json_schema/registry/registry.hpp>
#include <webcpp/json_schema/traits.hpp>
#include <webcpp/json_schema/validator/options.hpp>

#include <boost/container/map.hpp>
#include <boost/json/object.hpp>
#include <boost/json/value.hpp>
#include <boost/static_string/static_string.hpp>
#include <boost/system/error_code.hpp>

#include <algorithm>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace webcpp::json_schema::detail {

/**
 The dialects the `$schema`s of one load or compile name, each custom meta-schema found once,
 whichever of its documents names it first.

 A custom meta-schema is read here for its `$schema` and its `$vocabulary` alone. Its dialect is
 the one its own `$schema` names, so a chain of them is followed, in a loop, to a dialect of the
 set; one without a `$schema` is of the default one, as any schema is.

 Tip: what it returns lives as long as it does, at one address: the maps' nodes do not move.

 @tparam Traits The traits of the compile.
*/
template <class Traits>
class dialect_finder {
public:
    /** The allocator of the compile. */
    using allocator_type = Traits::allocator_type;

    /** A URI the URL policy writes. */
    using uri_buffer = boost::static_strings::static_string<Traits::url_policy::capacity>;

    /** A finder for the validator's `dialects`, its first the default; `options` must outlive it.
     */
    dialect_finder(std::span<const dialect_keywords> dialects,
                   const basic_compile_options<Traits>& options, allocator_type allocator)
        : options_(options),
          allocator_(allocator),
          official_(rebind<resource_dialect>(allocator)),
          customs_(std::less<>(), rebind<std::pair<const string, custom>>(allocator)) {
        official_.reserve(dialects.size());
        for (const dialect_keywords& d : dialects) {
            official_.push_back({.dialect = &d, .vocabularies = vocabularies_of(d.keywords)});
        }
    }

    /** Not copyable: what it returned points into it. */
    dialect_finder(const dialect_finder&) = delete;
    /** Not copyable: what it returned points into it. */
    dialect_finder& operator=(const dialect_finder&) = delete;

    /** The dialect `d` with its own meta-schema, or nullptr when the validator's set has it not. */
    [[nodiscard]] const resource_dialect* official(dialect d) const noexcept {
        const auto found = std::ranges::find_if(
            official_, [d](const resource_dialect& r) { return r.dialect->id == d; });
        return found == official_.end() ? nullptr : &*found;
    }

    /** The dialect of a schema without a `$schema`: the options' default, else the set's first. */
    [[nodiscard]] const resource_dialect* default_one() const noexcept {
        return options_.default_dialect ? official(*options_.default_dialect) : &official_.front();
    }

    /**
     The dialect the `$schema` `uri` names.

     @param uri The URI as written.
     @param scratch Where URIs are resolved, written over.
     @return It; or a refusal, its `where` empty when the fault is the `$schema`'s own and the
     absolute location in a meta-schema otherwise: @ref errc::unknown_dialect for a URI that
     names neither a dialect of the set nor a meta-schema, or for meta-schemas that name each
     other; @ref errc::resolver_failed; @ref errc::not_a_schema; @ref errc::schema_too_deep for
     a chain of them longer than `max_schema_depth`; @ref errc::invalid_keyword_value for a
     `$schema` or a `$vocabulary` of the wrong shape; or @ref errc::unknown_vocabulary.
    */
    result<const resource_dialect*> find(std::string_view uri, uri_buffer& scratch) {
        chain_type chain{rebind<entry*>(allocator_)};
        const resource_dialect* end = nullptr;
        while (end == nullptr) {
            const auto known = known_by(uri, chain, scratch);
            if (!known) {
                return known.error();
            }
            end = *known;
            if (end != nullptr) {
                break;
            }
            if (chain.size() > options_.max_schema_depth) {
                return make_diagnostic(errc::schema_too_deep, "", chain.front()->first);
            }
            auto added = add(scratch);
            if (!added) {
                return refusal(chain, added.error().code, uri);
            }
            chain.push_back(*added);
            const auto next = schema_of(**added);
            if (!next) {
                return next.error();
            }
            uri = next->value_or(std::string_view());
            end = *next ? nullptr : default_one();
        }
        for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
            if (const auto r = read_vocabularies(**it, *end->dialect); !r) {
                return r.error();
            }
        }
        return chain.empty() ? end : &chain.front()->second.read;
    }

    /** The document of the custom meta-schema `uri`, which @ref find has found. */
    [[nodiscard]] const basic_parsed_json<Traits>& document(std::string_view uri) const noexcept {
        return *customs_.find(uri)->second.document;
    }

    /** What the resolver answered for the meta-schema `uri`, or nullptr when it was not asked. */
    [[nodiscard]] const boost::json::value* resolved(std::string_view uri) const noexcept {
        const auto found = customs_.find(uri);
        return found == customs_.end() || !found->second.resolved ? nullptr
                                                                  : &found->second.document->value;
    }

private:
    template <class T>
    using rebind = std::allocator_traits<allocator_type>::template rebind_alloc<T>;

    using string = basic_string<Traits>;

    /** A custom meta-schema. */
    struct custom {
        /** The document, when it is not the registry's. */
        std::optional<basic_parsed_json<Traits>> own{};
        /** The document: `own`, or the registry's. */
        const basic_parsed_json<Traits>* document = nullptr;
        /** Whether the resolver gave it. */
        bool resolved = false;
        /** How its schemas are read; without a dialect until that is known. */
        resource_dialect read{};
    };

    /** A custom meta-schema, under its URI. */
    using entry = std::pair<const string, custom>;

    using chain_type = std::vector<entry*, rebind<entry*>>;

    /**
     Writes to `out` the absolute URI `uri`, normalized, without its empty fragment.

     @return False when it is not one, has a fragment, is too long, or is an official URI in
     another spelling, which no `$schema` may use.
    */
    static bool normalize(std::string_view uri, uri_buffer& out) {
        if (uri.ends_with('#')) {
            uri.remove_suffix(1);
        }
        return uri.find('#') == std::string_view::npos && Traits::url_policy::is_absolute(uri) &&
               Traits::url_policy::resolve(uri, uri, out).has_value() && !dialect_of_uri(out);
    }

    /**
     What the `$schema` `uri` of the last of `chain` names, when it is a dialect of the set or a
     custom meta-schema already found; else null, `uri` normalized in `scratch`.
    */
    [[nodiscard]] result<const resource_dialect*> known_by(std::string_view uri,
                                                           const chain_type& chain,
                                                           uri_buffer& scratch) const {
        const auto named = dialect_of_uri(uri);
        if (const auto* own = named ? official(*named) : nullptr) {
            return own;
        }
        if (named || !normalize(uri, scratch)) {
            return refusal(chain, errc::unknown_dialect, uri);
        }
        const auto found = customs_.find(std::string_view(scratch));
        if (found == customs_.end()) {
            return nullptr;
        }
        if (found->second.read.dialect == nullptr) {  // it is in the chain
            return refusal(chain, errc::unknown_dialect, uri);
        }
        return &found->second.read;
    }

    /** The refusal of the `$schema` `uri` of the last of `chain`, or of the schema's own. */
    [[nodiscard]] diagnostic refusal(const chain_type& chain, boost::system::error_code code,
                                     std::string_view uri) const {
        return chain.empty() ? make_diagnostic(code, "", uri)
                             : refusal_at(*chain.back(), code, "$schema", uri);
    }

    /** The refusal of the keyword `name` of `of`, and of its member `member` when there is one. */
    [[nodiscard]] diagnostic refusal_at(
        const entry& of, boost::system::error_code code, std::string_view name,
        std::string_view what, std::optional<std::string_view> member = std::nullopt) const {
        string where{rebind<char>(allocator_)};
        append_token(where, name);
        if (member) {
            append_token(where, *member);
        }
        make_absolute(where, of.first);
        return make_diagnostic(code, where, what);
    }

    /**
     Finds the document `uri`, where a reference's would be, and adds it.

     @return Its entry, or a refusal of which the code alone is set.
    */
    result<entry*> add(std::string_view uri) {
        custom found;
        if (options_.registry != nullptr) {
            found.document = registry_access::find(*options_.registry, uri);
        }
        if (found.document == nullptr) {
            if (const struct meta_schema* bundled = find_meta_schema(uri)) {
                auto parsed = parse<Traits>(bundled->text, allocator_);
                if (!parsed) {
                    return parsed.error();
                }
                found.own.emplace(std::move(*parsed));
            } else if (const auto r = ask(uri, found); !r) {
                return r.error();
            }
        }
        const auto at =
            customs_.emplace(string(uri, rebind<char>(allocator_)), std::move(found)).first;
        if (at->second.own) {
            at->second.document = &*at->second.own;
        }
        return &*at;
    }

    /** Asks the resolver for the document `uri`, copied into `found`. */
    result<void> ask(std::string_view uri, custom& found) const {
        if (!options_.resolver) {
            return make_diagnostic(errc::unknown_dialect, "", "");
        }
        // Declared first: what the resolver builds in it dies before it.
        value_arena<allocator_type> arena(allocator_);
        const auto answered = (*options_.resolver)(uri, arena.storage());
        if (!answered) {
            return make_diagnostic(errc::resolver_failed, "", "");
        }
        auto& own = found.own.emplace(allocator_);
        own.value = deep_copy(*answered, own.storage->storage(), own.storage->resource());
        found.resolved = true;
        return {};
    }

    /** The `$schema` of `of`, or nothing; or the refusal of what is no schema or no string. */
    [[nodiscard]] result<std::optional<std::string_view>> schema_of(const entry& of) const {
        const boost::json::value& root = of.second.document->value;
        const auto* object = root.if_object();
        if (object == nullptr) {
            if (root.is_bool()) {
                return std::optional<std::string_view>();
            }
            string where{rebind<char>(allocator_)};
            make_absolute(where, of.first);
            return make_diagnostic(errc::not_a_schema, where, "");
        }
        const boost::json::value* schema = object->if_contains("$schema");
        if (schema == nullptr) {
            return std::optional<std::string_view>();
        }
        const auto* uri = schema->if_string();
        if (uri == nullptr) {
            return refusal_at(of, errc::invalid_keyword_value, "$schema", "$schema");
        }
        return std::optional<std::string_view>(*uri);
    }

    /**
     Sets how the schemas of `of`, a meta-schema of the dialect `d`, are read: from the
     vocabularies its `$vocabulary` lists, or from all of `d`'s without one.

     Tip: core is always read, since 2020-12 core 8.1.2 leaves a list without it undefined, and
     without `$ref` and `$id` nothing would mean what it says. The value `false` of a vocabulary
     speaks to who does not know it: a known one is read all the same, and only 2019-09's `format`
     reads more when it is `true` (validation, section 7.2.2).
    */
    result<void> read_vocabularies(entry& of, const dialect_keywords& d) const {
        resource_dialect& read = of.second.read;
        read.custom = of.first;
        read.vocabularies = vocabularies_of(d.keywords);
        const auto* object = of.second.document->value.if_object();
        const boost::json::value* list = object == nullptr || d.vocabularies.empty()
                                             ? nullptr
                                             : object->if_contains("$vocabulary");
        if (list != nullptr) {
            const auto bits = listed(of, *list, d.vocabularies);
            if (!bits) {
                return bits.error();
            }
            read.vocabularies = *bits;
            read.listed = list->if_object();
        }
        read.dialect = &d;
        return {};
    }

    /**
     The bits of the vocabularies of `known` that `list`, the `$vocabulary` of `of`, names; one of
     the options' has none, and one that neither has may not be required.
    */
    [[nodiscard]] result<std::uint16_t> listed(const entry& of, const boost::json::value& list,
                                               std::span<const vocabulary_rule> known) const {
        const auto* members = list.if_object();
        if (members == nullptr || !std::ranges::all_of(*members, [](const auto& member) {
                return member.value().is_bool();
            })) {
            return refusal_at(of, errc::invalid_keyword_value, "$vocabulary", "$vocabulary");
        }
        std::uint16_t bits = ir::vocabulary_bit::core;
        for (const auto& member : *members) {
            const std::string_view uri = member.key();
            const auto found = std::ranges::find(known, uri, &vocabulary_rule::uri);
            if (found != known.end()) {
                bits = static_cast<std::uint16_t>(bits | found->bits);
                if (member.value().get_bool()) {
                    bits = static_cast<std::uint16_t>(bits | found->required_bits);
                }
            } else if (member.value().get_bool() &&
                       std::ranges::find(options_.vocabularies, uri,
                                         &basic_vocabulary<Traits>::uri) ==
                           options_.vocabularies.end()) {
                return refusal_at(of, errc::unknown_vocabulary, "$vocabulary", uri, uri);
            }
        }
        return bits;
    }

    const basic_compile_options<Traits>& options_;
    allocator_type allocator_;
    /** Each dialect of the set with its own meta-schema, in the set's order. */
    std::vector<resource_dialect, rebind<resource_dialect>> official_;
    /** The custom meta-schemas found, by their URIs; a map's nodes, so that none moves. */
    boost::container::map<string, custom, std::less<>, rebind<std::pair<const string, custom>>>
        customs_;
};

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_LOADER_DIALECTS_HPP
