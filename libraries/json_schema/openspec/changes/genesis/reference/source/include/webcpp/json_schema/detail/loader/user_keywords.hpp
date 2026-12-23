// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The keywords of the user vocabularies as a load finds them: by name, where their vocabulary is
 active.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_LOADER_USER_KEYWORDS_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_LOADER_USER_KEYWORDS_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/loader/resources.hpp>
#include <webcpp/json_schema/ir/keyword.hpp>
#include <webcpp/json_schema/traits.hpp>
#include <webcpp/json_schema/vocabulary/vocabulary.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <vector>

namespace webcpp::json_schema::detail {

/**
 The keywords of one load's user vocabularies, in the order of their names.

 Tip: a load without user vocabularies allocates nothing for them.

 @tparam Traits The traits of the load.
*/
template <class Traits>
class user_keywords {
public:
    /** The allocator of the load. */
    using allocator_type = Traits::allocator_type;

    /** The user vocabularies, as the options hold them. */
    using vocabulary_list = std::span<const basic_vocabulary<Traits>>;

    /** The keywords of `vocabularies`, which must outlive it. */
    user_keywords(vocabulary_list vocabularies, const allocator_type& allocator)
        : vocabularies_(vocabularies),
          entries_(rebind<entry>(allocator)),
          admitted_(rebind<const resource_dialect*>(allocator)) {
        for (std::size_t v = 0; v < vocabularies.size(); ++v) {
            for (std::size_t k = 0; k < vocabularies[v].keywords.size(); ++k) {
                entries_.push_back({
                    .name = vocabularies[v].keywords[k].name,
                    .place =
                        {
                            .vocabulary = static_cast<std::uint16_t>(v),
                            .keyword = static_cast<std::uint16_t>(k),
                        },
                });
            }
        }
        std::ranges::sort(entries_, {}, [](const entry& e) {
            return std::tuple(e.name, e.place.vocabulary, e.place.keyword);
        });
    }

    /** Whether the IR's indices can name every one of `vocabularies` and of their keywords. */
    [[nodiscard]] static bool can_name(vocabulary_list vocabularies) noexcept {
        constexpr std::size_t most = std::size_t{0xFFFF} + 1;
        return vocabularies.size() <= most &&
               std::ranges::all_of(vocabularies, [](const basic_vocabulary<Traits>& v) {
                   return v.keywords.size() <= most;
               });
    }

    /** The place of the keyword `name` in a resource read as `read`, or nothing. */
    [[nodiscard]] std::optional<ir::user_payload> find(const resource_dialect& read,
                                                       std::string_view name) const {
        const auto named = std::ranges::equal_range(entries_, name, {}, &entry::name);
        const auto found =
            std::ranges::find_if(named, [&](const entry& e) { return is_active(e, read); });
        return found == named.end() ? std::nullopt : std::optional(found->place);
    }

    /**
     The first name, in their order, that a keyword active in the resources read as `read` cannot
     have, or nothing: one that `is_taken` says the dialect has, or that another active one has.

     Tip: each `read` is looked at once, so that a schema of many resources costs no more.
    */
    template <class IsTaken>
    [[nodiscard]] std::optional<std::string_view> conflict(const resource_dialect& read,
                                                           IsTaken is_taken) {
        if (entries_.empty() || std::ranges::find(admitted_, &read) != admitted_.end()) {
            return std::nullopt;
        }
        const entry* last = nullptr;
        for (const entry& e : entries_) {
            if (!is_active(e, read)) {
                continue;
            }
            if ((last != nullptr && last->name == e.name) || is_taken(e.name)) {
                return e.name;
            }
            last = &e;
        }
        admitted_.push_back(&read);
        return std::nullopt;
    }

private:
    template <class T>
    using rebind = std::allocator_traits<allocator_type>::template rebind_alloc<T>;

    /** A keyword: its name, and its vocabulary's index with its own there. */
    struct entry {
        /** The name. */
        std::string_view name;
        /** Where it is in the options. */
        ir::user_payload place{};
    };

    [[nodiscard]] bool is_active(const entry& e, const resource_dialect& read) const {
        const basic_vocabulary<Traits>& v = vocabularies_[e.place.vocabulary];
        return v.active == activation::always ||
               (read.listed != nullptr && read.listed->contains(v.uri));
    }

    vocabulary_list vocabularies_;
    std::vector<entry, rebind<entry>> entries_;
    /** The ways of reading a resource that hold no conflict. */
    std::vector<const resource_dialect*, rebind<const resource_dialect*>> admitted_;
};

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_LOADER_USER_KEYWORDS_HPP
