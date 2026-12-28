// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** The documents a `contentSchema` is applied to, each freed as soon as no error points into it. */
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_CONTENT_DOCUMENT_STACK_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_CONTENT_DOCUMENT_STACK_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/content/read_json.hpp>

#include <boost/assert.hpp>
#include <boost/json/value.hpp>

#include <cstddef>
#include <forward_list>
#include <memory_resource>

namespace webcpp::json_schema::detail {

/**
 The documents of a run, the last one opened first: those a `contentSchema` is being applied to,
 which are open, and the closed ones that errors point into.

 The errors of a run are a stack too, since what is discarded is always the last ones. So a document
 knows its errors by how many there were when it opened: while there are more, some are its own, and
 when there are not, none is. Each function that may free takes that count.

 Each document has an arena of its own in the resource, which frees it whole, however deep.
*/
class document_stack {
public:
    /** An empty stack, whose documents live in `resource`. */
    explicit document_stack(std::pmr::memory_resource& resource)
        : resource_(&resource), documents_(&resource) {}

    /**
     Opens a document, to be closed before those already open.

     @param errors How many errors there are.
     @return Its value, null, at an address that stays until it is freed.
     @throws std::bad_alloc When the resource throws it; without exceptions, the program ends.
    */
    boost::json::value& open(std::size_t errors) {
        return documents_.emplace_front(*resource_, errors).document.value;
    }

    /**
     Closes the last open document, and frees it unless an error points into it.

     @param errors How many errors there are.
    */
    void close(std::size_t errors) noexcept {
        auto before = documents_.before_begin();
        auto last = documents_.begin();
        while (last != documents_.end() && !last->open) {  // the ones it holds, which stay
            before = last++;
        }
        BOOST_ASSERT(last != documents_.end());
        last->open = false;
        if (last->is_free(errors)) {
            documents_.erase_after(before);
        }
    }

    /**
     Frees the closed documents whose errors were all discarded.

     @param errors How many errors are left.
    */
    void discard(std::size_t errors) noexcept {
        auto before = documents_.before_begin();
        auto next = documents_.begin();
        // Below an open one, or one that has errors, each has its own.
        while (next != documents_.end() && !next->open && errors <= next->errors) {
            if (next->is_free(errors)) {
                next = documents_.erase_after(before);
            } else {
                before = next++;
            }
        }
    }

    /** Keeps the last open document, if any, as long as the stack, whatever its errors. */
    void pin() noexcept {
        for (entry& e : documents_) {
            if (e.open) {
                e.pinned = true;
                return;
            }
        }
    }

    /** Frees every document. */
    void clear() noexcept { documents_.clear(); }

    /** Exchanges the documents with those of `other`, a stack of the same resource. */
    void swap(document_stack& other) noexcept {
        BOOST_ASSERT(resource_ == other.resource_);
        documents_.swap(other.documents_);
    }

private:
    /** A document and what it takes to know whether an error points into it. */
    struct entry {
        entry(std::pmr::memory_resource& resource, std::size_t errors)
            : document(resource), errors(errors) {}

        /** Whether no error points into it, when there are `now`. */
        [[nodiscard]] bool is_free(std::size_t now) const noexcept {
            return !pinned && now <= errors;
        }

        decoded_document document;
        /** How many errors there were when it was opened. */
        std::size_t errors;
        /** Whether its schema is still being applied. */
        bool open = true;
        /** Whether something else points into it. */
        bool pinned = false;
    };

    std::pmr::memory_resource* resource_;
    std::pmr::forward_list<entry> documents_;
};

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_CONTENT_DOCUMENT_STACK_HPP
