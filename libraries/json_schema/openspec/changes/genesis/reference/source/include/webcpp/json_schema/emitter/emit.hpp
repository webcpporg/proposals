// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The emitter: a graph of the IR written back as a JSON schema.

 A node that more than one place needs, that a `$ref` targets, or that a cycle passes through is
 written once, under the `$defs` of its resource as `__schema<N>` (`definitions` in the drafts
 before 2019-09, the caller's components in OpenAPI 3.0), and referred to by a `$ref`; the others
 are written where they are. Each target gets the forms its dialect has, and what it cannot say is
 refused or dropped. The keys of an object come in one order, so that a graph
 emitted twice gives the same text.

 @see "The emitter", in the guide.
*/
#ifndef WEBCPP_JSON_SCHEMA_EMITTER_EMIT_HPP
#define WEBCPP_JSON_SCHEMA_EMITTER_EMIT_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/emitter/forms.hpp>
#include <webcpp/json_schema/detail/emitter/reach.hpp>
#include <webcpp/json_schema/detail/emitter/writer.hpp>
#include <webcpp/json_schema/detail/json/value_arena.hpp>
#include <webcpp/json_schema/dialects/dialect.hpp>
#include <webcpp/json_schema/errors.hpp>
#include <webcpp/json_schema/ir/document.hpp>
#include <webcpp/json_schema/ir/ids.hpp>
#include <webcpp/json_schema/traits.hpp>
#include <webcpp/json_schema/vocabulary/vocabulary.hpp>

#include <boost/json/object.hpp>
#include <boost/json/storage_ptr.hpp>
#include <boost/json/value.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <memory_resource>
#include <optional>
#include <span>
#include <utility>

namespace webcpp::json_schema {

/** What the emitter does with a keyword the target dialect cannot say. */
enum class unrepresentable : std::uint8_t {
    /** Refuses the schema: `errc::unrepresentable`, at the node, naming the keyword. */
    error,
    /** Leaves the keyword out, and names it in the node's `x-webcpp-dropped`. */
    drop,
};

/**
 What the emitter is asked.

 A program names the members it sets, as in `js::emit_options{.write_schema_keyword = false}`.

 @tparam Traits The traits of the document written.
*/
template <traits Traits>
struct basic_emit_options {
    /** What to do with a keyword the target cannot say. */
    unrepresentable on_unrepresentable = unrepresentable::error;

    /** Whether the root says which dialect the schema is in, with `$schema`. */
    bool write_schema_keyword = true;

    /**
     The storage of the output, which every value of it lives in; when empty, an arena that the
     @ref emitted owns, over the default memory resource.

     Boost.JSON destroys a value in any other storage than one that frees nothing, and that the
     value does not share, by recursion. An output nested a great many levels deep, or what was
     written of it before a refusal, needs such an arena here too.
    */
    std::optional<boost::json::storage_ptr> storage{};

    /** The resource the emitter's own tables allocate through; the default one when null. */
    std::pmr::memory_resource* scratch = nullptr;

    /**
     The user vocabularies the document was loaded with, whose keywords' `write` the emitter calls;
     when empty, every user keyword is copied, as one without a `write` is.
    */
    std::span<const basic_vocabulary<Traits>> vocabularies = {};
};

/** The options of the emitter, with the default traits. */
using emit_options = basic_emit_options<default_traits>;

/**
 What the emitter gives.

 Unless the options name a storage, the output lives in an arena of its own, which frees it all at
 once, so that an output nested however deep dies without recursion. A value moved out of it still
 lives in that arena, and must not outlive the last owner of @ref storage. An output moves and is
 not copied; an assignment frees the output it replaces, values then arena, and takes the other's.
*/
struct emitted final {
    /** The arena an output owns when the options name no storage. */
    using arena_type = detail::value_arena<std::pmr::polymorphic_allocator<std::byte>>;

    /** An empty output, a null schema and no components, in an arena of its own. */
    emitted() : emitted(std::nullopt) {}

    /**
     An empty output, a null schema and no components.

     @param output The storage of the values; when empty, an arena of the output's own, over the
     default memory resource.
     @throws std::bad_alloc When that resource throws it; without exceptions, the program ends.
    */
    explicit emitted(const std::optional<boost::json::storage_ptr>& output)
        : storage(output ? nullptr : make_arena()),
          schema(output ? *output : storage->storage()),
          components(schema.storage()) {}

    /**
     Takes the arena and the values of `other`, which holds none after.

     @param other The output taken.
    */
    emitted(emitted&& other) noexcept = default;

    /**
     Frees this output, values then arena, and takes the arena and the values of `other`.

     Tip: the members cannot be assigned one by one. The arena would die before the values in it,
     and Boost.JSON's assignment copies a value whose storage is not the target's.

     @param other The output taken.
     @return This output.
    */
    emitted& operator=(emitted&& other) noexcept {
        if (this == &other) {
            return *this;
        }
        std::destroy_at(this);
        std::construct_at(this, std::move(other));
        return *this;
    }

    /** Not copied: a copy would share the arena, which frees nothing until the last owner. */
    emitted(const emitted&) = delete;

    /** Not copied, as the copy constructor is not. */
    emitted& operator=(const emitted&) = delete;

    /** Frees the values, and then the arena. */
    ~emitted() = default;

    /**
     The arena of the values, declared first so that it dies last; null when the options name a
     storage.
    */
    std::shared_ptr<arena_type> storage;

    /** The schema, or its Reference Object when the OpenAPI 3.0 root is a component. */
    boost::json::value schema;

    /**
     The components of OpenAPI 3.0, including the root when a reference needs it.

     The caller places them under `components/schemas`. This is empty for every other target.
    */
    boost::json::object components;

private:
    [[nodiscard]] static std::shared_ptr<arena_type> make_arena() {
        const std::pmr::polymorphic_allocator<std::byte> allocator;
        return std::allocate_shared<arena_type>(allocator, allocator);
    }
};

/**
 Writes the graph under `root` as a schema of `target`.

 @tparam Traits The document's traits.
 @param doc The document, which holds `root` and has passed `check()`.
 @param root The node written as the output's root.
 @param target The dialect of the output.
 @param options What is asked.
 @return The schema, or `errc::unrepresentable` at the node and the keyword that the target cannot
 say, when nothing may be dropped, or when the target is not one of the six dialects; or
 `errc::unknown_vocabulary` for a user keyword that the options' vocabularies do not have at the
 place the document names, when they have any.
 @throws std::bad_alloc When an allocator throws it; without exceptions, the program ends.
*/
template <traits Traits>
[[nodiscard]] result<emitted> emit(const ir::basic_document<Traits>& doc, ir::node_id root,
                                   dialect target, const basic_emit_options<Traits>& options = {}) {
    const detail::forms target_forms(target);
    if (!target_forms.valid()) {
        return detail::make_diagnostic(errc::unrepresentable, {}, "the target dialect");
    }
    std::pmr::memory_resource& scratch =
        options.scratch != nullptr ? *options.scratch : *std::pmr::get_default_resource();
    // Made before the writer, so that its arena outlives what the writer holds when it refuses.
    emitted out(options.storage);
    const detail::reach_plan<Traits> plan(doc, root, target_forms, scratch);
    detail::writer<Traits> output(doc, plan, target_forms,
                                  {
                                      .drop = options.on_unrepresentable == unrepresentable::drop,
                                      .write_schema = options.write_schema_keyword,
                                      .storage = out.schema.storage(),
                                  },
                                  options.vocabularies, scratch);
    auto schema = output.run();
    if (!schema) {
        return schema.error();
    }
    out.schema = std::move(*schema);
    out.components = output.take_components();
    return out;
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
                                   const basic_emit_options<Traits>& options = {}) {
    return emit(doc, doc.root(), target, options);
}

}  // namespace webcpp::json_schema

#endif  // WEBCPP_JSON_SCHEMA_EMITTER_EMIT_HPP
