// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_JSON_SCHEMA_DETAIL_COMPILER_LOOP_MERGER_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_COMPILER_LOOP_MERGER_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/compiler/name_table.hpp>
#include <webcpp/json_schema/detail/compiler/opcode.hpp>
#include <webcpp/json_schema/detail/compiler/plan.hpp>
#include <webcpp/json_schema/ir/document.hpp>
#include <webcpp/json_schema/ir/ids.hpp>
#include <webcpp/json_schema/traits.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

namespace webcpp::json_schema::detail {

/** The most property loops of a block that one is made of. */
inline constexpr std::uint32_t merged_loops = 8;

/** The most blocks added for a block whose property loops are merged. */
inline constexpr std::uint32_t joined_blocks = 8;

/**
 Makes one property loop of several that run over the members of one object, those of a schema and
 of the ones it extends, in the list of blocks `is_valid` runs, where nobody asks which of them
 failed. A run then looks each member up once.

 The loop made applies to a member what each of them did: the block of a name two loops list is a
 new one, which applies the two; and what a loop applies to the members it does not list goes with
 the names the other lists alone. Patterns only a run can match, so a loop that has some is merged
 with another when neither applies anything to the members it does not list.

 @tparam Traits The traits of the document and the plan.
*/
template <traits Traits>
class loop_merger {
public:
    /** The allocator of the plan and of the scratch. */
    using allocator_type = Traits::allocator_type;

    /**
     A merger of the loops of `compiled`, lowered from `document`.

     @param document The document; it must outlive the merger.
     @param compiled The plan, changed in place; it must outlive the merger.
     @param allocator The allocator of the scratch.
    */
    loop_merger(const ir::basic_document<Traits>& document, plan<Traits>& compiled,
                allocator_type allocator)
        : document_(document), plan_(compiled), asked_(rebind<bool>(allocator)) {}

    /**
     Begins with the loops of another block.

     @param node The node of the block.
    */
    void start(ir::node_id node) {
        node_ = node;
        first_operand_ = plan_.operands.size();
        first_block_ = plan_.flag_blocks.size();
    }

    /** The first of the blocks added since @ref start, the last ones of the list. */
    [[nodiscard]] std::size_t first_added() const noexcept { return first_block_; }

    /**
     Makes `in` do what `other` does too. Between @ref start and the last call nothing else may be
     added to the plan's operands.

     @param in The loop, a `loop_properties`.
     @param other Another, of the same object.
     @return Whether it did; when not, the plan is as it was.
    */
    [[nodiscard]] bool merge(instruction& in, const instruction& other) {
        const loop mine = read(in);
        const loop its = read(other);
        if (!may_merge(mine, its) || !has_room(mine, its)) {
            return false;
        }
        const std::size_t operands = plan_.operands.size();
        const std::size_t code = plan_.code.size();
        const std::size_t blocks = plan_.flag_blocks.size();
        write_names(mine, its);
        const std::uint32_t rest = joined(mine.rest, its.rest);
        if (plan_.flag_blocks.size() - first_block_ > joined_blocks) {
            plan_.operands.resize(operands);
            plan_.code.resize(code);
            plan_.flag_blocks.resize(blocks);
            return false;
        }
        const bool asks = mine.asks || its.asks;
        if (asks) {
            write_required();
        }
        const std::size_t second = plan_.operands.size() - operands;
        plan_.operands.push_back(rest);
        plan_.operands.push_back(mine.patterns + its.patterns);
        copy_patterns(mine);
        copy_patterns(its);
        // over the tables of the loop merged before, which nothing names now
        const auto begin = plan_.operands.begin();
        std::copy(begin + static_cast<std::ptrdiff_t>(operands), plan_.operands.end(),
                  begin + static_cast<std::ptrdiff_t>(first_operand_));
        plan_.operands.resize(first_operand_ + plan_.operands.size() - operands);
        in.a = static_cast<std::uint32_t>(first_operand_);
        in.b = static_cast<std::uint32_t>(first_operand_ + second);
        in.flags |= other.flags;  // a mark that nothing reads does no harm
        return true;
    }

private:
    template <class T>
    using rebind = std::allocator_traits<allocator_type>::template rebind_alloc<T>;

    /** A `loop_properties`, read. */
    struct loop {
        /** The index in the operands of its first (name, block) pair. */
        std::size_t names_at = 0;

        /** How many names it lists. */
        std::uint32_t names = 0;

        /** The index in the operands of its first (pattern, block) pair. */
        std::size_t patterns_at = 0;

        /** How many patterns it has. */
        std::uint32_t patterns = 0;

        /** The block it applies to the members it does not list, or @ref no_block. */
        std::uint32_t rest = no_block;

        /** Whether it asks for some of its names. */
        bool asks = false;
    };

    /** What `in` says. */
    [[nodiscard]] loop read(const instruction& in) const noexcept {
        return {
            .names_at = std::size_t{in.a} + 1,
            .names = plan_.operands[in.a],
            .patterns_at = std::size_t{in.b} + 2,
            .patterns = plan_.operands[in.b + 1],
            .rest = plan_.operands[in.b],
            .asks = (in.flags & second_flag_bit) != 0,
        };
    }

    /** Whether one loop may do what the two do. */
    static bool may_merge(const loop& mine, const loop& its) noexcept {
        const bool rests = mine.rest != no_block || its.rest != no_block;
        return !rests || mine.patterns + its.patterns == 0;
    }

    /** Whether the tables of the merged loop, and the blocks it adds, fit in the plan's. */
    [[nodiscard]] bool has_room(const loop& mine, const loop& its) const noexcept {
        const std::uint64_t names = std::uint64_t{mine.names} + its.names;
        const std::uint64_t patterns = std::uint64_t{mine.patterns} + its.patterns;
        return names < no_block && fits(plan_.flag_blocks, names + 1) &&
               fits(plan_.code, 3 * (names + 1)) &&
               fits(plan_.operands,
                    name_table<Traits>::size_with_required(static_cast<std::uint32_t>(names)) + 2 +
                        (2 * patterns));
    }

    /** Writes the count and the pairs of the names of both, and in `asked_` which are asked for. */
    void write_names(const loop& mine, const loop& its) {
        const std::size_t count = plan_.operands.size();
        plan_.operands.push_back(0);
        asked_.clear();
        for (std::uint32_t i = 0, j = 0; i < mine.names || j < its.names;) {
            const int order = compared(mine, i, its, j);
            const bool here = order <= 0;
            const bool there = order >= 0;
            const std::uint32_t name = plan_.operands[here ? mine.names_at + (2 * std::size_t{i})
                                                           : its.names_at + (2 * std::size_t{j})];
            const std::uint32_t block =
                joined(here ? block_at(mine, i) : mine.rest, there ? block_at(its, j) : its.rest);
            plan_.operands.push_back(name);
            plan_.operands.push_back(block);
            asked_.push_back((here && asks_for(mine, i)) || (there && asks_for(its, j)));
            i += here ? 1 : 0;
            j += there ? 1 : 0;
        }
        plan_.operands[count] = static_cast<std::uint32_t>(asked_.size());
    }

    /** Writes how many names are asked for, then their bits. */
    void write_required() {
        const std::size_t count = plan_.operands.size();
        plan_.operands.resize(count + 1 + ((asked_.size() + 31) / 32), 0);
        for (std::size_t i = 0; i < asked_.size(); ++i) {
            if (asked_[i]) {
                ++plan_.operands[count];
                plan_.operands[count + 1 + (i / 32)] |= 1U << (i % 32);
            }
        }
    }

    /** Appends the pattern pairs of `from`. */
    void copy_patterns(const loop& from) {
        for (std::size_t i = 0; i < 2 * std::size_t{from.patterns}; ++i) {
            const std::uint32_t word = plan_.operands[from.patterns_at + i];
            plan_.operands.push_back(word);
        }
    }

    /** The block of the `i`-th name of `of`. */
    [[nodiscard]] std::uint32_t block_at(const loop& of, std::uint32_t i) const noexcept {
        return plan_.operands[of.names_at + (2 * std::size_t{i}) + 1];
    }

    /** The bytes of the `i`-th name of `of`. */
    [[nodiscard]] std::string_view name_at(const loop& of, std::uint32_t i) const noexcept {
        return document_.string(ir::string_id{plan_.operands[of.names_at + (2 * std::size_t{i})]});
    }

    /** Whether `of` asks for its `i`-th name. */
    [[nodiscard]] bool asks_for(const loop& of, std::uint32_t i) const noexcept {
        const auto words = std::span<const std::uint32_t>(plan_.operands).subspan(of.names_at - 1);
        return of.asks && name_table<Traits>(document_, words).requires_at(i);
    }

    /**
     Which name comes next, by its bytes: negative when the `i`-th of `mine` does, positive when
     the `j`-th of `its` does, and 0 when they are one. A list at its end has none.
    */
    [[nodiscard]] int compared(const loop& mine, std::uint32_t i, const loop& its,
                               std::uint32_t j) const noexcept {
        if (i == mine.names) {
            return 1;
        }
        return j == its.names ? -1 : name_at(mine, i).compare(name_at(its, j));
    }

    /**
     The block that applies what `first` and `second` do, each of which may be @ref no_block.

     It is one of the two when that is enough, else a new one that jumps to each in turn.
    */
    std::uint32_t joined(std::uint32_t first, std::uint32_t second) {
        if (second == no_block || first == second) {
            return first;
        }
        if (first == no_block || passes_all(plan_, first) || fails_all(plan_, second)) {
            return second;
        }
        if (passes_all(plan_, second) || fails_all(plan_, first)) {
            return first;
        }
        const auto index = static_cast<std::uint32_t>(plan_.flag_blocks.size());
        plan_.flag_blocks.push_back({
            .first = static_cast<std::uint32_t>(plan_.code.size()),
            .count = 3,
            .node = node_,
            .flags = 0,
        });
        plan_.code.push_back({.op = opcode::jump, .a = first});
        plan_.code.push_back({.op = opcode::jump, .a = second});
        plan_.code.push_back({.op = opcode::ret});
        return index;
    }

    const ir::basic_document<Traits>& document_;
    plan<Traits>& plan_;
    /** Whether the loop being written asks for each of its names. */
    plan<Traits>::template table<bool> asked_;
    /** The node of the block whose loops are merged. */
    ir::node_id node_{};
    /** The operands of the plan at @ref start, where the tables of the loop made begin. */
    std::size_t first_operand_ = 0;
    /** The blocks of the plan at @ref start. */
    std::size_t first_block_ = 0;
};

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_COMPILER_LOOP_MERGER_HPP
