// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Exact parsed numbers indexed by the values consulted during a meta-schema check. */
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_JSON_EXACT_VALUES_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_JSON_EXACT_VALUES_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/json/exact_handler.hpp>
#include <webcpp/json_schema/detail/json/pointer.hpp>
#include <webcpp/json_schema/errors.hpp>
#include <webcpp/json_schema/numbers/number.hpp>
#include <webcpp/json_schema/traits.hpp>

#include <boost/container/map.hpp>
#include <boost/json/value.hpp>

#include <cstddef>
#include <functional>
#include <memory>
#include <memory_resource>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace webcpp::json_schema::detail {

/** A number that differs from the double stored in the value. */
struct exact_value {
    /** Its supported decomposition, or nothing when the traits cannot represent it. */
    std::optional<decomposed> decimal;
    /** Whether its text has neither a fraction nor an exponent: draft 4's `integer`. */
    bool integer_literal;
    /** The source document's value, for finding an unsupported number's location. */
    const boost::json::value* root;
    /** The source document's retrieval URI, or empty for the schema being checked. */
    std::string_view uri;
};

/**
 The exceptions to reading numbers from a Boost.JSON value. Each entry owns its decomposition
 and borrows addresses and source URIs from the document that outlives the index. Moving that
 document into a compiled meta-schema preserves those addresses.

 @tparam Traits The number and allocator of the parsed document.
*/
template <traits Traits>
class exact_values {
public:
    /** An empty index in the schema allocator. */
    explicit exact_values(const Traits::allocator_type& allocator)
        : by_address_(std::less<>(), rebind<map_entry>(allocator)) {}

    /** Whether no usable table entries were found. */
    [[nodiscard]] bool empty() const noexcept { return by_address_.empty(); }

    /** The entry for `v`, or null when its stored number suffices. */
    [[nodiscard]] const exact_value* find(const boost::json::value& v) const noexcept {
        const auto found = by_address_.find(&v);
        return found == by_address_.end() ? nullptr : &found->second;
    }

    /**
     Attaches the parsed exceptions to the stable values in `root`, visiting only the paths the
     parsed table holds. An entry counts only when the double has the same value as when parsed.
    */
    void add(const boost::json::value& root, const exact_table<Traits>& parsed,
             std::string_view uri, std::pmr::memory_resource& scratch) {
        add_inside(root, root, exact_table<Traits>::root, parsed, uri, scratch);
    }

    /**
     Attaches those of the value `inside`, somewhere in `root`, alone: `place` is its node in the
     parsed table.
    */
    void add_inside(const boost::json::value& root, const boost::json::value& inside,
                    std::size_t place, const exact_table<Traits>& parsed, std::string_view uri,
                    std::pmr::memory_resource& scratch) {
        struct pending {
            const boost::json::value* value;
            std::size_t parsed_node;
        };

        if (parsed.empty()) {
            return;
        }
        std::pmr::vector<pending> work(&scratch);
        std::pmr::string key(&scratch);
        work.push_back({.value = &inside, .parsed_node = place});
        while (!work.empty()) {
            const pending current = work.back();
            work.pop_back();
            const auto* number = parsed.entry_at(current.parsed_node);
            const auto* real = current.value->if_double();
            if (number != nullptr && real != nullptr && number->read_as == *real) {
                by_address_.try_emplace(current.value,
                                        exact_value{.decimal = decompose(*number),
                                                    .integer_literal = number->integer_literal,
                                                    .root = &root,
                                                    .uri = uri});
            }
            parsed.for_each_child(current.parsed_node, [&](std::string_view token, std::size_t id) {
                if (const auto* child = child_at(*current.value, token, key)) {
                    work.push_back({.value = child, .parsed_node = id});
                }
            });
        }
    }

    /**
     Names an unsupported value in its own document `root`, retrieved by `uri`, without keeping
     paths for successful runs.
    */
    static diagnostic refusal(const boost::json::value& root, std::string_view uri,
                              const boost::json::value& bad, std::string_view keyword,
                              std::pmr::memory_resource& scratch) {
        auto where = pointer_to(root, bad, scratch);
        if (!uri.empty()) {
            make_absolute(where, uri);
        }
        return make_diagnostic(errc::invalid_number, where, keyword);
    }

private:
    template <class T>
    using rebind = std::allocator_traits<typename Traits::allocator_type>::template rebind_alloc<T>;

    using map_entry = std::pair<const boost::json::value* const, exact_value>;

    /** The number's decomposition, if the traits held its lexeme. */
    static std::optional<decomposed> decompose(const exact_table<Traits>::entry& number) {
        if (!number.representable) {
            return std::nullopt;
        }
        return number_traits<typename Traits::number_type>::decompose(number.value);
    }

    /** One path step during the search for the unsupported value. */
    struct path_step {
        /** The value reached by this step. */
        const boost::json::value* value = nullptr;
        /** Where its parent was recorded. The root's parent is itself. */
        std::size_t parent = 0;
        /** A member's key, engaged even when the key is empty. */
        std::optional<std::string_view> key;
        /** An item's index when this step has no key. */
        std::size_t index = 0;
    };

    /** Finds a value's pointer iteratively, only for an unsupported number used in an assertion. */
    static std::pmr::string pointer_to(const boost::json::value& root,
                                       const boost::json::value& bad,
                                       std::pmr::memory_resource& scratch) {
        std::pmr::vector<path_step> steps(&scratch);
        steps.push_back({.value = &root, .key = std::nullopt});
        for (std::size_t i = 0; i < steps.size(); ++i) {
            const auto* value = steps[i].value;
            if (value == &bad) {
                std::pmr::vector<std::size_t> path(&scratch);
                for (std::size_t j = i; j != 0; j = steps[j].parent) {
                    path.push_back(j);
                }
                std::pmr::string where(&scratch);
                for (const std::size_t at : std::views::reverse(path)) {
                    const auto& step = steps[at];
                    if (step.key) {
                        append_token(where, *step.key);
                    } else {
                        append_index(where, step.index);
                    }
                }
                return where;
            }
            if (const auto* object = value->if_object()) {
                for (const auto& member : *object) {
                    steps.push_back({.value = &member.value(), .parent = i, .key = member.key()});
                }
            } else if (const auto* array = value->if_array()) {
                for (std::size_t j = 0; j < array->size(); ++j) {
                    steps.push_back(
                        {.value = &(*array)[j], .parent = i, .key = std::nullopt, .index = j});
                }
            }
        }
        return std::pmr::string(&scratch);
    }

    /** The entries by the addresses of the values they describe. */
    boost::container::map<const boost::json::value*, exact_value, std::less<>, rebind<map_entry>>
        by_address_;
};

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_JSON_EXACT_VALUES_HPP
