// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_JSON_SCHEMA_DETAIL_COMPILER_NAME_TABLE_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_COMPILER_NAME_TABLE_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/ir/document.hpp>
#include <webcpp/json_schema/ir/ids.hpp>
#include <webcpp/json_schema/traits.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace webcpp::json_schema::detail {

/**
 The table of the names `properties` lists, words among a plan's operands: their count, then a
 (name, block) pair for each, sorted by the names' bytes; and, for a loop that checks `required`
 too, how many of them it asks for, then a bit for each name, set when it does.

 @tparam Traits The traits of the document.
*/
template <traits Traits>
class name_table {
public:
    /**
     The table that begins `words`, whose names are strings of `document`.

     @param document The document; it must outlive the table.
     @param words The plan's operands from the table's first word on.
    */
    name_table(const ir::basic_document<Traits>& document,
               std::span<const std::uint32_t> words) noexcept
        : document_(document), words_(words) {}

    /** The words of a table of `names` names that asks for some of them. */
    static constexpr std::uint64_t size_with_required(std::uint32_t names) noexcept {
        return 2 + (2 * std::uint64_t{names}) + ((std::uint64_t{names} + 31) / 32);
    }

    /** The index in the table of the word that says how many of `names` names are asked for. */
    static constexpr std::size_t required_at(std::uint32_t names) noexcept {
        return 1 + (2 * std::size_t{names});
    }

    /** How many names it lists. */
    [[nodiscard]] std::uint32_t size() const noexcept { return words_[0]; }

    /** The place of `key` among the names, or nothing. */
    [[nodiscard]] std::optional<std::uint32_t> find(std::string_view key) const noexcept {
        std::uint32_t low = 0;
        std::uint32_t high = size();
        while (low < high) {
            const std::uint32_t middle = low + ((high - low) / 2);
            const std::string_view name =
                document_.string(ir::string_id{words_[1 + (2 * std::size_t{middle})]});
            if (name < key) {
                low = middle + 1;
            } else if (key < name) {
                high = middle;
            } else {
                return middle;
            }
        }
        return std::nullopt;
    }

    /** The block of the `i`-th name. */
    [[nodiscard]] std::uint32_t block_at(std::uint32_t i) const noexcept {
        return words_[2 + (2 * std::size_t{i})];
    }

    /** How many names it asks for. */
    [[nodiscard]] std::uint32_t required() const noexcept { return words_[required_at(size())]; }

    /** Whether it asks for the `i`-th name. */
    [[nodiscard]] bool requires_at(std::uint32_t i) const noexcept {
        return ((words_[required_at(size()) + 1 + (i / 32)] >> (i % 32)) & 1U) != 0;
    }

private:
    const ir::basic_document<Traits>& document_;
    std::span<const std::uint32_t> words_;
};

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_COMPILER_NAME_TABLE_HPP
