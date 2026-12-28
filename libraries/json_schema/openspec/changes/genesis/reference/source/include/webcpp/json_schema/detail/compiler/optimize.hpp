// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_JSON_SCHEMA_DETAIL_COMPILER_OPTIMIZE_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_COMPILER_OPTIMIZE_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/compiler/enum_table.hpp>
#include <webcpp/json_schema/detail/compiler/loop_merger.hpp>
#include <webcpp/json_schema/detail/compiler/name_table.hpp>
#include <webcpp/json_schema/detail/compiler/opcode.hpp>
#include <webcpp/json_schema/detail/compiler/plan.hpp>
#include <webcpp/json_schema/detail/memory/resource.hpp>
#include <webcpp/json_schema/ir/document.hpp>
#include <webcpp/json_schema/ir/ids.hpp>
#include <webcpp/json_schema/ir/keyword.hpp>
#include <webcpp/json_schema/traits.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <memory_resource>
#include <optional>
#include <ranges>
#include <span>

namespace webcpp::json_schema::detail {

/** The most instructions the members of an `allOf` may hold for it to give place to them. */
inline constexpr std::uint32_t folded_block_size = 64;

/** The most instructions a block may hold for a `$ref` to it to give place to them. */
inline constexpr std::uint32_t inlined_block_size = 8;

/** The most words of a table that a block reads whole, or copies, of one it took in. */
inline constexpr std::uint32_t copied_table_size = 64;

/**
 Optimizes a plan as lowered, whose two lists of blocks are one.

 An optimization that changes nothing a run records is made in the instructions both lists share:
 an `enum` of @ref hashed_enum_size values or more is looked up by its hash. The others are made in
 the list `is_valid` runs alone, block by block, each block after those it names wherever they were
 lowered after it:

 1. What only annotates is left out. A member of `allOf` that is `true` is left out, and an `allOf`
    without one, a `not` of `false`, and an `anyOf` that holds `true` and marks nothing. An `allOf`
    gives place to its members' instructions, and a `$ref` to its target's, when they are few; each
    does once, so a target that reaches itself ends too.
 2. The property loops of one object that meet in a block then are made one (@ref loop_merger), but
    where failing is an instance's way to be valid, as in an alternative of `oneOf`.
 3. An `unevaluated*` is left out after a loop that evaluates every member or item; and one that
    reads one loop alone is what that loop applies to the members or items it lists none for, as
    `additionalProperties` and `items` are. Neither leaves a mark to read. Every other reads marks,
    since only a run knows which branch passed.
 4. The names of `required` that the node's `properties` lists too are counted by the property loop,
    but where the loops are not made one.
 5. The cheapest checks come first: `type`, the constants, the bounds, the sizes, then the rest, in
    the order they stand. An `unevaluated*` is the last of its block still, after the loops whose
    marks it reads.
 6. Keywords of one type side by side have one guard, and that of the type `type` asks for is one
    check with it.

 A rewritten block is new instructions beside the old, and its namesake in the list of `validate`
 keeps the old ones; one that nothing reaches any more is empty. No pass recurses, and the time they
 take and what they add to the plan are linear in it. A rewrite that would not fit a table is not
 made.

 @tparam Traits The traits of the document and the plan.
*/
template <traits Traits>
class optimizer {
public:
    /** The allocator of the plan and of the scratch. */
    using allocator_type = Traits::allocator_type;

    /**
     An optimizer of `compiled`, lowered from `document`.

     @param document The document; it must outlive the optimizer.
     @param compiled The plan, changed in place; it must outlive the optimizer.
     @param allocator The allocator of the scratch.
    */
    optimizer(const ir::basic_document<Traits>& document, plan<Traits>& compiled,
              allocator_type allocator)
        : document_(document),
          plan_(compiled),
          resource_(allocator),
          merger_(document, compiled, allocator),
          steps_(rebind<step>(allocator)),
          ordered_(rebind<step>(allocator)),
          written_(rebind<instruction>(allocator)),
          queue_(rebind<std::uint32_t>(allocator)),
          tentative_(compiled.blocks.size(), false, rebind<bool>(allocator)),
          reached_(compiled.blocks.size(), false, rebind<bool>(allocator)),
          read_(rebind<bool>(allocator)) {}

    /** Optimizes the plan. */
    void run() {
        for (instruction& in : plan_.code) {
            if (in.op == opcode::assert_enum && in.b >= hashed_enum_size) {
                hash_enum(in);
            }
        }
        find_tentative();
        for (std::size_t i = plan_.blocks.size(); i-- > 0;) {
            rewrite(static_cast<std::uint32_t>(i));
        }
        empty_unreached();
    }

private:
    template <class T>
    using rebind = std::allocator_traits<allocator_type>::template rebind_alloc<T>;

    template <class T>
    using table = plan<Traits>::template table<T>;

    /** An instruction, with the guard before it as a part of it. */
    struct step {
        /** The instruction, never a guard. */
        instruction in{};

        /** The type of instance it applies to, or 0 for any. */
        std::uint16_t guard = 0;

        /** Whether it was lowered in the block, and not taken in from another. */
        bool own = false;
    };

    // ---- the plan's tables

    /** The `count` operands from `first` on. */
    [[nodiscard]] std::span<const std::uint32_t> operands(std::uint32_t first,
                                                          std::uint32_t count) const noexcept {
        return std::span<const std::uint32_t>(plan_.operands).subspan(first, count);
    }

    /** The instructions of `b`. */
    [[nodiscard]] std::span<const instruction> code_of(const block& b) const noexcept {
        return std::span<const instruction>(plan_.code).subspan(b.first, b.count);
    }

    // ---- both lists

    /** Makes the `assert_enum` `in` an `assert_enum_hash`. */
    void hash_enum(instruction& in) {
        const std::uint64_t words = enum_table_size(in.b);
        if (!fits(plan_.operands, words)) {
            return;
        }
        const auto at = static_cast<std::uint32_t>(plan_.operands.size());
        plan_.operands.resize(at + static_cast<std::size_t>(words));
        const std::span<std::uint32_t> all(plan_.operands);
        const bool whole = fill_enum_table(
            all.subspan(at), in.a, all.subspan(in.a, in.b),
            [&](std::uint32_t id) -> const boost::json::value& {
                return document_.value(ir::value_id{id});
            },
            resource_.get());
        if (!whole) {
            plan_.operands.resize(at);
            return;
        }
        in.op = opcode::assert_enum_hash;
        in.a = at;
    }

    // ---- the list of is_valid

    /** Rewrites the block `index`, and the blocks that merging its loops adds. */
    void rewrite(std::uint32_t index) {
        read(index, plan_.blocks[index]);
        const std::size_t blocks = plan_.flag_blocks.size();
        merge_loops(index);
        fold_unevaluated(opcode::loop_unevaluated_properties, opcode::loop_properties);
        fold_unevaluated(opcode::loop_unevaluated_items, opcode::loop_items);
        count_required(index);
        finish(index);
        for (std::size_t i = blocks; i < plan_.flag_blocks.size(); ++i) {
            const auto added = static_cast<std::uint32_t>(i);
            read(added, plan_.flag_blocks[added]);
            finish(added);
        }
    }

    /** Reads the steps of `b`, for the block `index`, folded. */
    void read(std::uint32_t index, block b) {
        steps_.clear();
        for_each_step(b, [&](const step& s) { fold(index, s); });
    }

    /** Writes the steps as the block `index`, unless it holds the same. */
    void finish(std::uint32_t index) {
        order();
        write();
        block& b = plan_.flag_blocks[index];
        if (std::ranges::equal(written_, code_of(b)) || !fits(plan_.code, written_.size())) {
            return;
        }
        b.first = static_cast<std::uint32_t>(plan_.code.size());
        b.count = static_cast<std::uint32_t>(written_.size());
        plan_.code.insert(plan_.code.end(), written_.begin(), written_.end());
    }

    /**
     Calls `visit` with each step of `b` but its `ret` and its annotations, which a run without
     records has no use for.
    */
    template <class Visit>
    void for_each_step(const block& b, Visit visit) {
        std::uint16_t guard = 0;
        std::uint32_t guarded = 0;
        for (std::uint32_t j = 0; j < b.count; ++j) {
            const instruction in = plan_.code[b.first + j];  // a copy: the pool may grow
            if (in.op == opcode::type_guard) {
                guard = in.small;
                guarded = in.a;
                continue;
            }
            if (in.op == opcode::assert_type_and_guard) {
                visit(step{.in = type_of(in), .guard = 0, .own = true});
                guard = static_cast<std::uint16_t>(in.b);
                guarded = in.a;
                continue;
            }
            const bool under = guarded != 0;
            guarded -= under ? 1 : 0;
            if (in.op != opcode::ret && in.op != opcode::annotate) {
                visit(step{.in = in, .guard = under ? guard : std::uint16_t{0}, .own = true});
            }
        }
    }

    /** The `assert_type` in an `assert_type_and_guard`. */
    static instruction type_of(const instruction& in) noexcept {
        return {
            .op = opcode::assert_type,
            .flags = in.flags,
            .small = in.small,
            .a = 0,
            .b = 0,
            .location = in.location,
        };
    }

    /** Appends `s`, of the block `index`, to the steps, folded. */
    void fold(std::uint32_t index, step s) {
        switch (s.in.op) {
            case opcode::all_of: fold_all_of(index, s); return;
            case opcode::not_:
                if (fails_all(plan_, s.in.a)) {
                    return;
                }
                break;
            case opcode::any_of:
                if ((s.in.flags & flag_bit) == 0 &&
                    std::ranges::any_of(operands(s.in.a, s.in.b),
                                        [&](std::uint32_t b) { return passes_all(plan_, b); })) {
                    return;
                }
                break;
            case opcode::jump:
                if (takes_in(index, s.in.a, inlined_block_size)) {
                    take_in(s.in.a);
                    return;
                }
                break;
            default: break;
        }
        steps_.push_back(s);
    }

    /** An `allOf` without its members that are `true`; or the steps of those left. */
    void fold_all_of(std::uint32_t index, step s) {
        const auto members = operands(s.in.a, s.in.b);
        const auto checks = [&](std::uint32_t b) { return !passes_all(plan_, b); };
        const auto left = static_cast<std::uint32_t>(std::ranges::count_if(members, checks));
        if (left == 0) {
            return;
        }
        std::uint32_t room = folded_block_size;
        const bool all = std::ranges::all_of(members, [&](std::uint32_t b) {
            if (!checks(b)) {
                return true;
            }
            const bool taken = takes_in(index, b, room);
            room -= taken ? plan_.flag_blocks[b].count : 0;
            return taken;
        });
        if (all) {
            std::ranges::for_each(members | std::views::filter(checks),
                                  [&](std::uint32_t b) { take_in(b); });
            return;
        }
        if (left != s.in.b && fits(plan_.operands, left)) {
            const auto first = static_cast<std::uint32_t>(plan_.operands.size());
            for (std::uint32_t i = 0; i < s.in.b; ++i) {
                const std::uint32_t member = plan_.operands[s.in.a + i];
                if (checks(member)) {
                    plan_.operands.push_back(member);
                }
            }
            s.in.a = first;
            s.in.b = left;
        }
        steps_.push_back(s);
    }

    /**
     Whether the block `index` may hold the instructions of `other`, applied to the same instance,
     in place of the instruction that applies it: when they are at most `most`; when none reads what
     its own frame's keywords evaluated, as an `unevaluated*` does; and when `other` enters no
     resource into the dynamic scope that `index` does not.
    */
    [[nodiscard]] bool takes_in(std::uint32_t index, std::uint32_t other,
                                std::uint32_t most) const noexcept {
        const block& b = plan_.flag_blocks[other];
        if (b.count > most ||
            (b.flags != 0 && document_.at(b.node).resource !=
                                 document_.at(plan_.flag_blocks[index].node).resource)) {
            return false;
        }
        return std::ranges::none_of(code_of(b), [](const instruction& in) {
            return in.op == opcode::loop_unevaluated_properties ||
                   in.op == opcode::loop_unevaluated_items;
        });
    }

    /** Appends the steps of the block `other`. */
    void take_in(std::uint32_t other) {
        for_each_step(plan_.flag_blocks[other], [&](step s) {
            s.own = false;
            steps_.push_back(s);
        });
    }

    /**
     Whether a block may read whole, or copy, a table of `words` words that its step `s` names:
     always one of its own; one it took in only when it is small, or the passes would not be linear,
     since any number of blocks take in the same.
    */
    static bool copies(const step& s, std::uint64_t words) noexcept {
        return s.own || words <= copied_table_size;
    }

    // ---- the property loops of one object, in one

    /**
     Makes one loop of the property loops of the block `index`, the first few of them.

     Tip: not in a tentative block, where a loop that fails spares a run the next: the alternatives
     of a `oneOf` that fail do so by a member of one loop, as a rule.
    */
    void merge_loops(std::uint32_t index) {
        const auto first = std::ranges::find_if(steps_, [&](const step& s) { return merges(s); });
        if (tentative_[index] || first == steps_.end()) {
            return;
        }
        merger_.start(plan_.flag_blocks[index].node);
        std::uint32_t merged = 1;
        for (auto other = std::next(first); other != steps_.end() && merged < merged_loops;
             ++other) {
            if (merges(*other) && merger_.merge(first->in, other->in)) {
                first->own = true;
                other->in.op = opcode::ret;  // no step is one: left out below
                ++merged;
            }
        }
        std::erase_if(steps_, [](const step& s) { return s.in.op == opcode::ret; });
    }

    /** Whether `s` is a property loop whose tables the block may copy. */
    [[nodiscard]] bool merges(const step& s) const noexcept {
        return s.in.op == opcode::loop_properties &&
               copies(s, name_table<Traits>::size_with_required(plan_.operands[s.in.a])) &&
               copies(s, 2 + (2 * std::uint64_t{plan_.operands[s.in.b + 1]}));
    }

    // ---- unevaluated*, in the loop it reads

    /**
     Leaves out the `unevaluated` of the steps when its verdict is known without marks: every member
     or item was evaluated by a loop of the opcode `loop`, or one such loop is all that it reads.
    */
    void fold_unevaluated(opcode unevaluated, opcode loop) {
        const auto reader =
            std::ranges::find(steps_, unevaluated, [](const step& s) { return s.in.op; });
        if (reader == steps_.end()) {
            return;
        }
        step* only = nullptr;
        std::size_t loops = 0;
        bool evaluates_all = false;
        bool others = false;
        for (step& s : steps_) {
            if (s.in.op == loop) {
                only = &s;
                ++loops;
                evaluates_all = evaluates_all || rest_of(s.in) != no_block;
            } else if (s.in.op != unevaluated) {
                others = others || leaves_marks(s, loop);
            }
        }
        if (!evaluates_all && (loops != 1 || others || !apply_to_rest(*only, reader->in.a))) {
            return;
        }
        if ((reader->in.flags & flag_bit) == 0) {  // no node around it reads them either
            for (step& s : steps_) {
                if (s.in.op == loop) {
                    s.in.flags = static_cast<std::uint8_t>(s.in.flags & ~unsigned{flag_bit});
                }
            }
        }
        steps_.erase(reader);
    }

    /** The block a loop applies to what it lists no other for, or @ref no_block. */
    [[nodiscard]] std::uint32_t rest_of(const instruction& in) const noexcept {
        return in.op == opcode::loop_properties ? plan_.operands[in.b] : in.b;
    }

    /** Makes `rest` the block @ref rest_of gives for `loop`, if its table may be copied. */
    bool apply_to_rest(step& loop, std::uint32_t rest) {
        if (loop.in.op != opcode::loop_properties) {
            loop.in.b = rest;
            return true;
        }
        const std::uint64_t words = 2 + (2 * std::uint64_t{plan_.operands[loop.in.b + 1]});
        if (!copies(loop, words) || !fits(plan_.operands, words)) {
            return false;
        }
        const auto at = static_cast<std::uint32_t>(plan_.operands.size());
        plan_.operands.push_back(rest);
        for (std::uint32_t i = 1; i < words; ++i) {
            const std::uint32_t word = plan_.operands[loop.in.b + i];
            plan_.operands.push_back(word);
        }
        loop.in.b = at;
        return true;
    }

    /**
     Whether `s` may leave marks of what a loop of the opcode `loop` evaluates, on its own or in a
     block it applies to the same instance.

     Tip: one level down, and a block that applies others in turn, or a long one, is said to, as a
     dynamic reference is and a long list the block took in: the answer costs little wherever it is
     asked, and a wrong yes leaves the marks as they were.
    */
    [[nodiscard]] bool leaves_marks(const step& s, opcode loop) const {
        if (!applies_in_place(s.in.op)) {
            return marks(s.in, loop);
        }
        if (s.in.op == opcode::dynamic_jump || !copies(s, listed_by(s.in))) {
            return true;
        }
        bool found = false;
        for_each_block(
            s.in,
            [&](std::uint32_t b) {
                found = found || (b != no_block && may_mark(plan_.flag_blocks[b], loop));
            },
            [](std::uint32_t) { return true; });
        return found;
    }

    /** How many blocks an applicator to the same instance names in a list. */
    static std::uint32_t listed_by(const instruction& in) noexcept {
        switch (in.op) {
            case opcode::all_of:
            case opcode::any_of:
            case opcode::one_of:
            case opcode::loop_dependent_schemas: return in.b;
            default: return 0;
        }
    }

    /** Whether a run of `b` may leave such marks, as far as @ref leaves_marks looks. */
    [[nodiscard]] bool may_mark(const block& b, opcode loop) const {
        return b.count > folded_block_size ||
               std::ranges::any_of(code_of(b), [&](const instruction& in) {
                   return marks(in, loop) || applies_in_place(in.op);
               });
    }

    /** Whether `in` marks what it evaluates, as a loop of the opcode `loop` does. */
    static bool marks(const instruction& in, opcode loop) noexcept {
        if (in.op == opcode::loop_contains) {
            return loop == opcode::loop_items && (in.flags & third_flag_bit) != 0;
        }
        const opcode reader = loop == opcode::loop_items ? opcode::loop_unevaluated_items
                                                         : opcode::loop_unevaluated_properties;
        return (in.op == loop || in.op == reader) && (in.flags & flag_bit) != 0;
    }

    /** Whether an instruction applies blocks to its own instance, whose marks it leaves. */
    static bool applies_in_place(opcode op) noexcept {
        switch (op) {
            case opcode::all_of:
            case opcode::any_of:
            case opcode::one_of:
            case opcode::if_then_else:
            case opcode::loop_dependent_schemas:
            case opcode::jump:
            case opcode::dynamic_jump: return true;
            default: return false;
        }
    }

    // ---- required, in the property loop

    /**
     Moves the names of each `assert_required` that the own property loop of the block `index` lists
     to that loop's table, which a run then counts as it meets them.

     Tip: not in a tentative block. A valid object is read once then, but one that lacks a name is
     found out after its members, where asking for the name first costs a look; and the alternatives
     of a `oneOf` that fail do so by such a name, as a rule.
    */
    void count_required(std::uint32_t index) {
        const auto loop = std::ranges::find_if(
            steps_, [](const step& s) { return s.own && s.in.op == opcode::loop_properties; });
        if (tentative_[index] || loop == steps_.end()) {
            return;
        }
        const std::uint32_t names = plan_.operands[loop->in.a];
        const std::uint64_t words = name_table<Traits>::size_with_required(names);
        std::uint64_t asked = 0;
        bool listed = false;
        for (const step& s : steps_) {
            if (is_movable(s)) {
                asked += s.in.b;
                listed = listed || std::ranges::any_of(operands(s.in.a, s.in.b), [&](auto id) {
                             return place_of(id, loop->in.a).has_value();
                         });
            }
        }
        if (!listed || !fits(plan_.operands, words + asked)) {
            return;
        }
        const auto at = static_cast<std::uint32_t>(plan_.operands.size());
        plan_.operands.resize(at + static_cast<std::size_t>(words), 0);
        // the loop of a member taken in and merged may ask for names already
        const bool asks = (loop->in.flags & second_flag_bit) != 0;
        std::copy_n(plan_.operands.begin() + loop->in.a,
                    asks ? static_cast<std::size_t>(words) : name_table<Traits>::required_at(names),
                    plan_.operands.begin() + at);
        for (step& s : steps_) {
            if (is_movable(s)) {
                move_required(s.in, at, names);
            }
        }
        loop->in.a = at;
        loop->in.flags |= second_flag_bit;
        std::erase_if(steps_, [](const step& s) {
            return s.in.op == opcode::assert_required && s.in.b == 0;
        });
    }

    /** Whether `s` is an `assert_required` whose names the block may look at, one by one. */
    static bool is_movable(const step& s) noexcept {
        return s.in.op == opcode::assert_required && copies(s, s.in.b);
    }

    /** The place of the name `id` in the name table at `table` in the operands. */
    [[nodiscard]] std::optional<std::uint32_t> place_of(std::uint32_t id,
                                                        std::uint32_t table) const noexcept {
        const auto words = std::span<const std::uint32_t>(plan_.operands).subspan(table);
        return name_table<Traits>(document_, words).find(document_.string(ir::string_id{id}));
    }

    /** Leaves in `in` the names that the table at `table`, of `names`, does not list. */
    void move_required(instruction& in, std::uint32_t table, std::uint32_t names) {
        const std::size_t required = table + name_table<Traits>::required_at(names);
        const auto first = static_cast<std::uint32_t>(plan_.operands.size());
        for (std::uint32_t i = 0; i < in.b; ++i) {
            const std::uint32_t id = plan_.operands[in.a + i];
            const auto place = place_of(id, table);
            if (!place) {
                plan_.operands.push_back(id);
                continue;
            }
            std::uint32_t& bits = plan_.operands[required + 1 + (*place / 32)];
            const std::uint32_t bit = 1U << (*place % 32);
            plan_.operands[required] += (bits & bit) == 0 ? 1 : 0;  // a name asked for twice is one
            bits |= bit;
        }
        in.a = first;
        in.b = static_cast<std::uint32_t>(plan_.operands.size() - first);
    }

    // ---- the order, and the guards

    /**
     Puts the cheapest steps first, those of one cost as they stand.

     Tip: by hand, since `std::stable_sort` may allocate, and not through the plan's allocator.
    */
    void order() {
        ordered_.clear();
        for (int cost = 0; cost <= dearest; ++cost) {
            std::ranges::copy_if(steps_, std::back_inserter(ordered_),
                                 [&](const step& s) { return cost_of(s.in.op) == cost; });
        }
        steps_.swap(ordered_);
    }

    /** The highest cost. */
    static constexpr int dearest = 4;

    /** What a check costs, by its rank: a lower one runs first. */
    static int cost_of(opcode op) noexcept {
        switch (op) {
            case opcode::fail:
            case opcode::assert_type: return 0;
            case opcode::assert_const:
            case opcode::assert_enum:
            case opcode::assert_enum_hash: return 1;
            case opcode::assert_multiple_of:
            case opcode::assert_maximum:
            case opcode::assert_exclusive_maximum:
            case opcode::assert_minimum:
            case opcode::assert_exclusive_minimum: return 2;
            case opcode::assert_length:
            case opcode::assert_item_count:
            case opcode::assert_property_count:
            case opcode::assert_required:
            case opcode::assert_dependent_required: return 3;
            default: return dearest;
        }
    }

    /** Whether a value of the types of the `assert_type` `in` may be of the type `guard`. */
    static bool may_be(const instruction& in, std::uint16_t guard) noexcept {
        const unsigned integer =
            guard == ir::type_set::number ? unsigned{ir::type_set::integer} : 0U;
        return (in.small & (guard | integer)) != 0;
    }

    /** Writes the steps as instructions, those of one guard side by side under one. */
    void write() {
        written_.clear();
        for (std::size_t i = 0; i < steps_.size();) {
            const std::uint16_t guard = steps_[i].guard;
            std::size_t end = i + 1;
            while (guard != 0 && end < steps_.size() && steps_[end].guard == guard) {
                ++end;
            }
            if (guard != 0) {
                write_guard(guard, static_cast<std::uint32_t>(end - i), steps_[i].in.location);
            }
            for (; i < end; ++i) {
                written_.push_back(steps_[i].in);
            }
        }
        written_.push_back({.op = opcode::ret});
    }

    /** The guard of the next `count` instructions, as a part of the `type` right before it. */
    void write_guard(std::uint16_t guard, std::uint32_t count, std::uint32_t location) {
        if (!written_.empty() && written_.back().op == opcode::assert_type &&
            may_be(written_.back(), guard)) {
            instruction& type = written_.back();
            type.op = opcode::assert_type_and_guard;
            type.a = count;
            type.b = guard;
            return;
        }
        written_.push_back({
            .op = opcode::type_guard,
            .small = guard,
            .a = count,
            .location = location,
        });
    }

    // ---- what is reached

    /**
     Finds the tentative blocks: those applied where failing is one way for the instance to be
     valid, by `anyOf`, `oneOf`, `not`, `if` or `contains`, and all that these reach.
    */
    void find_tentative() {
        const auto reach = reaches_into(tentative_);
        for (const instruction& in : plan_.code) {
            switch (in.op) {
                case opcode::any_of:
                case opcode::one_of:
                case opcode::not_:
                case opcode::loop_contains:
                    for_each_block(in, reach, [](std::uint32_t) { return true; });
                    break;
                case opcode::if_then_else: reach(in.a); break;
                default: break;
            }
        }
        follow(reach, plan_.blocks);
    }

    /** Empties the blocks that no instruction names any more. */
    void empty_unreached() {
        reached_.resize(plan_.flag_blocks.size(), false);
        const auto reach = reaches_into(reached_);
        reach(plan_.root_block);
        follow(reach, plan_.flag_blocks);
        for (std::size_t i = 0; i < reached_.size(); ++i) {
            if (!reached_[i]) {
                plan_.flag_blocks[i].count = 0;
            }
        }
    }

    /** What puts a block in `set`, and queues it, the first time. */
    auto reaches_into(table<bool>& set) {
        return [this, &set](std::uint32_t b) {
            if (b != no_block && !set[b]) {
                set[b] = true;
                queue_.push_back(b);
            }
        };
    }

    /**
     Reaches all that the queued blocks of `blocks` name, and those in turn.

     Tip: each list once, though the blocks that took one in all name it; and with one dynamic
     reference every dynamic anchor, whatever its name, so that no two walks of them are made.
    */
    template <class Reach>
    void follow(Reach reach, const table<block>& blocks) {
        read_.assign(plan_.operands.size(), false);
        const auto first_time = [this](std::uint32_t list) {
            const bool first = !read_[list];
            read_[list] = true;
            return first;
        };
        bool dynamic = false;
        while (!queue_.empty()) {
            const std::uint32_t b = queue_.back();
            queue_.pop_back();
            for (const instruction& in : code_of(blocks[b])) {
                for_each_block(in, reach, first_time);
                if (in.op == opcode::dynamic_jump && !dynamic) {
                    dynamic = true;
                    std::ranges::for_each(plan_.dynamic_targets, reach, &dynamic_target::block);
                }
            }
        }
    }

    /**
     Calls `visit` with each block `in` names, and with @ref no_block for one it lacks, but for what
     a dynamic reference finds. It reads a list, which is not empty, when `reads` answers so for the
     index of its first word in the operands.
    */
    template <class Visit, class Reads>
    void for_each_block(const instruction& in, Visit visit, Reads reads) const {
        switch (in.op) {
            case opcode::not_:
            case opcode::jump:
            case opcode::loop_property_names:
            case opcode::loop_contains:
            case opcode::loop_unevaluated_properties:
            case opcode::loop_unevaluated_items:
            case opcode::assert_content: visit(in.a); return;
            case opcode::dynamic_jump: visit(in.b); return;
            case opcode::all_of:
            case opcode::any_of:
            case opcode::one_of:
                if (in.b != 0 && reads(in.a)) {
                    std::ranges::for_each(operands(in.a, in.b), visit);
                }
                return;
            case opcode::if_then_else:
                visit(in.a);
                std::ranges::for_each(operands(in.b, 2), visit);
                return;
            case opcode::loop_dependent_schemas:
                if (in.b != 0 && reads(in.a)) {
                    for_each_second(in.a, in.b, visit);
                }
                return;
            case opcode::loop_properties:
                if (reads(in.a)) {
                    for_each_second(in.a + 1, plan_.operands[in.a], visit);
                }
                if (reads(in.b)) {
                    visit(plan_.operands[in.b]);
                    for_each_second(in.b + 2, plan_.operands[in.b + 1], visit);
                }
                return;
            case opcode::loop_items:
                if (reads(in.a)) {
                    std::ranges::for_each(operands(in.a + 1, plan_.operands[in.a]), visit);
                }
                visit(in.b);
                return;
            default: return;
        }
    }

    /** Calls `visit` with the second word of each of the `count` pairs from `first` on. */
    template <class Visit>
    void for_each_second(std::uint32_t first, std::uint32_t count, Visit visit) const {
        for (std::uint32_t i = 0; i < count; ++i) {
            visit(plan_.operands[first + (2 * std::size_t{i}) + 1]);
        }
    }

    const ir::basic_document<Traits>& document_;
    plan<Traits>& plan_;
    resource_of<allocator_type> resource_;
    /** What makes one loop of several. */
    loop_merger<Traits> merger_;
    /** The steps of the block being rewritten. */
    table<step> steps_;
    /** The same, in their new order. */
    table<step> ordered_;
    /** The instructions they are written as. */
    table<instruction> written_;
    /** The blocks reached and not followed yet. */
    table<std::uint32_t> queue_;
    /** Whether each block is one whose failure may leave the instance valid. */
    table<bool> tentative_;
    /** Whether each block is one that the list of `is_valid` still names. */
    table<bool> reached_;
    /** Whether the list that begins at each operand was followed. */
    table<bool> read_;
};

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_COMPILER_OPTIMIZE_HPP
