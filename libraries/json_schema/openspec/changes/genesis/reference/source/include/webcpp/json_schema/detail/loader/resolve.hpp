// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 What resolves a reference of a load: the document its URI names, found in the registry, among the
 bundled meta-schemas or by the resolver, and the node its fragment names.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_LOADER_RESOLVE_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_LOADER_RESOLVE_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/json/exact_handler.hpp>
#include <webcpp/json_schema/detail/json/pointer.hpp>
#include <webcpp/json_schema/detail/json/value_arena.hpp>
#include <webcpp/json_schema/detail/loader/readers.hpp>
#include <webcpp/json_schema/detail/meta_schemas/index.hpp>
#include <webcpp/json_schema/errors.hpp>
#include <webcpp/json_schema/ir/ids.hpp>
#include <webcpp/json_schema/ir/node.hpp>
#include <webcpp/json_schema/json/parse.hpp>
#include <webcpp/json_schema/registry/registry.hpp>
#include <webcpp/json_schema/traits.hpp>
#include <webcpp/json_schema/validator/options.hpp>

#include <boost/json/value.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace webcpp::json_schema::detail {

/** A `$ref` or a `$dynamicRef` read and not resolved yet. */
struct open_reference {
    /** The resource it is in, whose URI is its base. */
    ir::resource_id resource{};

    /** The keyword's pointer, from that resource's root. */
    ir::pointer_id where = ir::empty_pointer;

    /** The reference as written, an RFC 3986 URI-reference. */
    ir::string_id uri{};

    /** Its keyword, by its index among those held back until their targets are known. */
    std::size_t keyword = 0;
};

/** The value of the hexadecimal digit `c`, or 16 when it is none. */
constexpr unsigned hex_value(char c) noexcept {
    if (c >= '0' && c <= '9') {
        return static_cast<unsigned>(c - '0');
    }
    if (c >= 'A' && c <= 'F') {
        return static_cast<unsigned>(c - 'A') + 10U;
    }
    if (c >= 'a' && c <= 'f') {
        return static_cast<unsigned>(c - 'a') + 10U;
    }
    return 16U;
}

/**
 Writes to `out` the bytes the URI fragment `fragment` stands for: each `%` and its two digits one
 byte, every other byte itself.

 Tip: whether a fragment is a pointer or a name is asked of what this writes, since `#%2Fa` and
 `#/a` are one fragment.
*/
template <class String>
void decode_fragment(std::string_view fragment, String& out) {
    out.clear();
    for (std::size_t i = 0; i < fragment.size(); ++i) {
        if (fragment[i] == '%' && i + 2 < fragment.size()) {
            const unsigned high = hex_value(fragment[i + 1]);
            const unsigned low = hex_value(fragment[i + 2]);
            if (high < 16U && low < 16U) {
                out.push_back(static_cast<char>((high << 4U) | low));
                i += 2;
                continue;
            }
        }
        out.push_back(fragment[i]);
    }
}

/** A document a reference's URI named, copied into the document the load builds. */
template <class Traits>
struct fetched_document {
    /** The copy. */
    ir::value_id value = ir::no_value;

    /** The exact numbers of its text, or nullptr; they live as long as the load. */
    const exact_table<Traits>* exact = nullptr;

    /** Whether json_schema bundles it, so that nothing checks it against its meta-schema. */
    bool bundled = false;
};

/**
 Copies into the document of `build` the one `uri` names: the registry's, else the bundled
 meta-schema's, else the resolver's.

 Tip: the numbers of a bundled meta-schema need no exact table: its doubles hold them all.

 @param build The builder, whose current resource holds the reference.
 @param options The options that name the registry and the resolver.
 @param uri The absolute URI, without a fragment, which no resource of the load is found by.
 @param where The reference's pointer, for a refusal.
 @return The copy; @ref errc::resolver_failed when the resolver answers an error, and
 @ref errc::unresolvable_reference when nothing knows the URI, both naming it.
*/
template <class Traits>
result<fetched_document<Traits>> fetch_document(builder<Traits>& build,
                                                const basic_compile_options<Traits>& options,
                                                std::string_view uri, ir::pointer_id where) {
    using fetched = fetched_document<Traits>;
    if (options.registry != nullptr) {
        if (const auto* document = registry_access::find(*options.registry, uri)) {
            return fetched{
                .value = build.copy(document->value),
                .exact = &document->exact_numbers,
            };
        }
    }
    if (const meta_schema* bundled = find_meta_schema(uri)) {
        const auto parsed = parse<Traits>(bundled->text, build.get_allocator());
        if (!parsed) {
            return parsed.error();
        }
        return fetched{.value = build.copy(parsed->value), .exact = nullptr, .bundled = true};
    }
    if (!options.resolver) {
        return build.refusal(errc::unresolvable_reference, where, uri);
    }
    // Declared first: what the resolver builds in it dies before it.
    value_arena<typename Traits::allocator_type> arena(build.get_allocator());
    const auto answered = (*options.resolver)(uri, arena.storage());
    if (!answered) {
        return build.refusal(errc::resolver_failed, where, uri);
    }
    return fetched{.value = build.copy(*answered), .exact = nullptr};
}

/**
 The node the JSON Pointer `pointer` names from the root of the resource `id`, or nothing when it
 names no value.

 A pointer that crosses into a resource inside `id` names that resource's own node (2020-12 core
 9.2.1). A value that no node was made for, one an unknown keyword holds, gets a node here, of the
 innermost resource the pointer crossed, and is queued.

 @param build The builder.
 @param id The resource.
 @param pointer The pointer, decoded, valid, UTF-8.
*/
template <class Traits>
std::optional<ir::node_id> node_at_pointer(builder<Traits>& build, ir::resource_id id,
                                           std::string_view pointer) {
    basic_string<Traits> key = build.empty_string();
    ir::node_id known = build.resources[id].root;
    const boost::json::value* v = &build.value_of(known);
    std::string_view beyond = pointer;  // what follows the last node known
    while (!pointer.empty()) {
        v = child_at(*v, take_token(pointer), key);
        if (v == nullptr) {
            return std::nullopt;
        }
        if (const auto node = build.node_of(*v)) {
            known = *node;
            beyond = pointer;
        }
    }
    return beyond.empty() ? known : build.hidden_node(known, beyond);
}

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_LOADER_RESOLVE_HPP
