// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The emitter: a graph of the IR written back as a JSON schema.

 A node that more than one place needs, that a `$ref` targets, or that a cycle passes through is
 written once, under the `$defs` of its resource as `__schema<N>`, and referred to by a `$ref`;
 the others are written where they are. The keys of an object come in one order, so that a graph
 emitted twice gives the same text.

 @see "The emitter", in the guide.
*/
#ifndef WEBCPP_JSON_SCHEMA_EMITTER_EMIT_HPP
#define WEBCPP_JSON_SCHEMA_EMITTER_EMIT_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/emitter/reach.hpp>
#include <webcpp/json_schema/detail/emitter/writer.hpp>
#include <webcpp/json_schema/dialects/dialect.hpp>
#include <webcpp/json_schema/errors.hpp>
#include <webcpp/json_schema/ir/document.hpp>
#include <webcpp/json_schema/ir/ids.hpp>
#include <webcpp/json_schema/traits.hpp>

#include <boost/json/storage_ptr.hpp>
#include <boost/json/value.hpp>

#include <cstdint>
#include <memory_resource>
#include <utility>

namespace webcpp::json_schema {

/** What the emitter does with a keyword the target dialect cannot say. */
enum class unrepresentable : std::uint8_t {
    /** Refuses the schema: `errc::unrepresentable`, at the node, naming the keyword. */
    error,
    /** Leaves the keyword out, and names it in the node's `x-webcpp-dropped`. */
    drop,
};

/** What the emitter is asked. */
struct emit_options {
    /** What to do with a keyword the target cannot say. */
    unrepresentable on_unrepresentable = unrepresentable::error;

    /** Whether the root says which dialect the schema is in, with `$schema`. */
    bool write_schema_keyword = true;

    /**
     The storage of the output, which every value of it lives in; a schema nested a great many
     levels deep needs one that frees nothing, as an arena, to be destroyed without recursion.
    */
    boost::json::storage_ptr storage{};

    /** The resource the emitter's own tables allocate through; the default one when null. */
    std::pmr::memory_resource* scratch = nullptr;
};

/** What the emitter gives. */
struct emitted {
    /** The schema. */
    boost::json::value schema;

    /** The components an OpenAPI document holds the schema's definitions in; null until used. */
    boost::json::value components;
};

/**
 Writes the graph under `root` as a schema of `target`.

 @tparam Traits The document's traits.
 @param doc The document, which holds `root` and has passed `check()`.
 @param root The node written as the output's root.
 @param target The dialect of the output; 2020-12 is the one written so far.
 @param options What is asked.
 @return The schema, or `errc::unrepresentable` at the node and the keyword that the target cannot
 say, when nothing may be dropped, or when the target is not one the emitter writes.
 @throws std::bad_alloc When an allocator throws it; without exceptions, the program ends.
*/
template <traits Traits>
[[nodiscard]] result<emitted> emit(const ir::basic_document<Traits>& doc, ir::node_id root,
                                   dialect target, const emit_options& options = {}) {
    if (target != dialect::draft2020_12) {
        return detail::make_diagnostic(errc::unrepresentable, {}, "the target dialect");
    }
    std::pmr::memory_resource& scratch =
        options.scratch != nullptr ? *options.scratch : *std::pmr::get_default_resource();
    const detail::reach_plan<Traits> plan(doc, root, scratch);
    detail::writer<Traits> output(doc, plan,
                                  {
                                      .drop = options.on_unrepresentable == unrepresentable::drop,
                                      .write_schema = options.write_schema_keyword,
                                      .storage = options.storage,
                                  },
                                  scratch);
    auto schema = output.run();
    if (!schema) {
        return schema.error();
    }
    return emitted{.schema = std::move(*schema), .components = boost::json::value(options.storage)};
}

/**
 Writes the graph of the document's root as a schema of `target`.

 @tparam Traits The document's traits.
 @param doc The document, which has passed `check()`.
 @param target The dialect of the output.
 @param options What is asked.
 @return As the overload that takes a root.
 @throws std::bad_alloc When an allocator throws it; without exceptions, the program ends.
*/
template <traits Traits>
[[nodiscard]] result<emitted> emit(const ir::basic_document<Traits>& doc, dialect target,
                                   const emit_options& options = {}) {
    return emit(doc, doc.root(), target, options);
}

}  // namespace webcpp::json_schema

#endif  // WEBCPP_JSON_SCHEMA_EMITTER_EMIT_HPP
