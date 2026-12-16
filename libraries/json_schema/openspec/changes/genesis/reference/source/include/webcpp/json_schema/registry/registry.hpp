// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The registry: the user's documents, by their retrieval URIs, which references reach, and the
 meta-schemas compiled for them.

 @see "Options", in the guide.
*/
#ifndef WEBCPP_JSON_SCHEMA_REGISTRY_REGISTRY_HPP
#define WEBCPP_JSON_SCHEMA_REGISTRY_REGISTRY_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/json/deep_copy.hpp>
#include <webcpp/json_schema/detail/json/exact_handler.hpp>
#include <webcpp/json_schema/errors.hpp>
#include <webcpp/json_schema/json/parse.hpp>
#include <webcpp/json_schema/traits.hpp>

#include <boost/container/map.hpp>
#include <boost/json/value.hpp>
#include <boost/static_string/static_string.hpp>

#include <concepts>
#include <functional>
#include <memory>
#include <string_view>
#include <utility>

namespace webcpp::json_schema {

namespace detail {
struct registry_access;

template <traits Traits>
struct compiled_schema;
}  // namespace detail

/**
 The user's documents, by their retrieval URIs, which a compile's references reach after the
 document's own resources and before the bundled meta-schemas.

 A compile given a registry also keeps in it the official meta-schemas it compiles, for later
 compiles, of any validator of the same traits. It is the user's object, so this is no global state;
 two threads never write one registry at once, which a compile that checks its schema may do.

 A document is looked up by its retrieval URI alone: its own `$id`, and the `$id`s inside it, are
 read when a reference reaches it.

 @tparam Traits The traits, whose allocator holds the registry's documents.
 @see "Options", in the guide.
*/
template <traits Traits>
class basic_registry final {
public:
    /** The allocator of everything the registry holds. */
    using allocator_type = Traits::allocator_type;

    /**
     An empty registry, made through a default allocator.

     Tip: it is a constructor of its own, not a default argument, so that an allocator that cannot
     be made without arguments leaves the type whole.
    */
    basic_registry()
        requires std::default_initializable<allocator_type>
        : basic_registry(allocator_type{}) {}

    /**
     An empty registry, which allocates through `allocator`.

     @param allocator The allocator of everything the registry holds.
    */
    explicit basic_registry(allocator_type allocator) noexcept
        : allocator_(allocator),
          documents_(uri_less(), entry_allocator(allocator)),
          meta_schemas_(uri_less(), meta_allocator(allocator)) {}

    /** Takes everything `other` holds, and its allocator; `other` holds nothing after. */
    basic_registry(basic_registry&&) noexcept = default;

    /**
     Frees this registry, then takes everything `other` holds, and its allocator.

     Tip: the members cannot be assigned one by one: a polymorphic allocator is not assignable, and
     a member whose allocator differs would copy its elements, which may throw.

     @param other The registry taken.
     @return This registry.
    */
    basic_registry& operator=(basic_registry&& other) noexcept {
        if (this == &other) {
            return *this;
        }
        std::destroy_at(this);
        std::construct_at(this, std::move(other));
        return *this;
    }

    /** Not copied: a registry is moved, as a document is, so no copy keeps another's allocator. */
    basic_registry(const basic_registry&) = delete;

    /** Not copied, as the copy constructor is not. */
    basic_registry& operator=(const basic_registry&) = delete;

    /** Frees everything the registry holds. */
    ~basic_registry() = default;

    /**
     Adds a document under its retrieval URI, copied into the registry.

     The document is not read as a schema yet: a compile whose reference reaches it reports its
     faults.

     @param uri The retrieval URI, absolute, an empty fragment allowed; it is normalized.
     @param document The document.
     @return Nothing, or a refusal that changes nothing, `where` the URI as given:
     @ref errc::invalid_uri when it is not an absolute URI without a fragment, and
     @ref errc::duplicate_resource when the registry has a document under it.
     @throws std::bad_alloc When the allocator throws it; without exceptions, the program ends.
     @see "Options", in the guide.
    */
    result<void> add(std::string_view uri, const boost::json::value& document) {
        return insert(uri, document, nullptr);
    }

    /**
     Adds a document read by @ref parse under its retrieval URI, copied into the registry with the
     exact numbers of its text.

     @param uri The retrieval URI, absolute, an empty fragment allowed; it is normalized.
     @param document The document, as @ref parse read it.
     @return Nothing, or a refusal, as the other overload's.
     @throws std::bad_alloc When the allocator throws it; without exceptions, the program ends.
     @see "Options", in the guide.
    */
    result<void> add(std::string_view uri, const basic_parsed_json<Traits>& document) {
        return insert(uri, document.value, &document.exact_numbers);
    }

    /**
     Whether a document was added under a retrieval URI.

     @param uri The retrieval URI, absolute, an empty fragment allowed; it is normalized.
     @return Whether the registry has one; false for a URI @ref add refuses.
    */
    [[nodiscard]] bool contains(std::string_view uri) const {
        normal_uri normal;
        return normalize(uri, normal) && documents_.contains(std::string_view(normal));
    }

    /**
     The allocator.

     @return A copy of the allocator everything the registry holds is allocated through.
    */
    [[nodiscard]] allocator_type get_allocator() const noexcept { return allocator_; }

private:
    friend struct detail::registry_access;

    /** A document; a type without an allocator of its own, so that the map moves it as it is. */
    struct entry {
        basic_parsed_json<Traits> document;
    };

    using uri_string = basic_string<Traits>;

    /** The order of the URIs, never a hash; transparent, so a lookup allocates nothing. */
    using uri_less = std::less<>;

    using entry_allocator = std::allocator_traits<allocator_type>::template rebind_alloc<
        std::pair<const uri_string, entry>>;

    /** A compiled meta-schema, shared with the compile that runs it. */
    using meta_handle = std::shared_ptr<const detail::compiled_schema<Traits>>;

    using meta_allocator = std::allocator_traits<allocator_type>::template rebind_alloc<
        std::pair<const uri_string, meta_handle>>;

    using normal_uri = boost::static_strings::static_string<Traits::url_policy::capacity>;

    /**
     Writes to `out` the retrieval URI `uri`, normalized, without its empty fragment.

     @return False when it is not an absolute URI, has a fragment, or is too long.
    */
    static bool normalize(std::string_view uri, normal_uri& out) {
        if (uri.ends_with('#')) {
            uri.remove_suffix(1);
        }
        return uri.find('#') == std::string_view::npos && Traits::url_policy::is_absolute(uri) &&
               Traits::url_policy::resolve(uri, uri, out).has_value();
    }

    /** Copies `value`, and the numbers of `exact` unless it is null, under `uri`. */
    result<void> insert(std::string_view uri, const boost::json::value& value,
                        const detail::exact_table<Traits>* exact) {
        normal_uri normal;
        if (!normalize(uri, normal)) {
            return detail::make_diagnostic(errc::invalid_uri, uri, uri);
        }
        if (documents_.contains(std::string_view(normal))) {
            return detail::make_diagnostic(errc::duplicate_resource, uri, normal);
        }
        basic_parsed_json<Traits> copy(allocator_);
        copy.value = detail::deep_copy(value, copy.storage->storage(), copy.storage->resource());
        if (exact != nullptr) {
            copy.exact_numbers.copy_from(*exact);
        }
        documents_.emplace(
            uri_string(std::string_view(normal), typename uri_string::allocator_type(allocator_)),
            entry{.document = std::move(copy)});
        return {};
    }

    allocator_type allocator_;
    boost::container::map<uri_string, entry, uri_less, entry_allocator> documents_;
    /** The meta-schemas compiles made, each in `allocator_`, by their URIs. */
    boost::container::map<uri_string, meta_handle, uri_less, meta_allocator> meta_schemas_;
};

namespace detail {

/** What the loader reads of a registry, and the meta-schemas it keeps there. */
struct registry_access {
    /** The document `registry` has under `uri`, normalized, or nullptr. */
    template <class Traits>
    static const basic_parsed_json<Traits>* find(const basic_registry<Traits>& registry,
                                                 std::string_view uri) noexcept {
        const auto found = registry.documents_.find(uri);
        return found == registry.documents_.end() ? nullptr : &found->second.document;
    }

    /** The compiled meta-schema `registry` keeps under `uri`, or null. */
    template <class Traits>
    static std::shared_ptr<const compiled_schema<Traits>> meta_schema(
        const basic_registry<Traits>& registry, std::string_view uri) noexcept {
        const auto found = registry.meta_schemas_.find(uri);
        return found == registry.meta_schemas_.end() ? nullptr : found->second;
    }

    /** Keeps `compiled`, allocated through the registry's allocator, under `uri`. */
    template <class Traits>
    static void keep_meta_schema(basic_registry<Traits>& registry, std::string_view uri,
                                 std::shared_ptr<const compiled_schema<Traits>> compiled) {
        using string = basic_registry<Traits>::uri_string;
        registry.meta_schemas_.emplace(
            string(uri, typename string::allocator_type(registry.allocator_)), std::move(compiled));
    }
};

}  // namespace detail

/** A registry of the default traits. */
using registry = basic_registry<default_traits>;

}  // namespace webcpp::json_schema

#endif  // WEBCPP_JSON_SCHEMA_REGISTRY_REGISTRY_HPP
