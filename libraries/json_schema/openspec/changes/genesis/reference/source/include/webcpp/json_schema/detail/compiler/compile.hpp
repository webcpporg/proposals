// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The compiler: lowers a document of the IR into a plan, one block per node it reaches, walking the
 nodes breadth first from the root, without recursion.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_COMPILER_COMPILE_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_COMPILER_COMPILE_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/compiler/cycles.hpp>
#include <webcpp/json_schema/detail/compiler/evaluated.hpp>
#include <webcpp/json_schema/detail/compiler/opcode.hpp>
#include <webcpp/json_schema/detail/compiler/optimize.hpp>
#include <webcpp/json_schema/detail/compiler/plan.hpp>
#include <webcpp/json_schema/detail/content/asserted.hpp>
#include <webcpp/json_schema/detail/json/pointer.hpp>
#include <webcpp/json_schema/detail/regex/both.hpp>
#include <webcpp/json_schema/detail/regex/judge.hpp>
#include <webcpp/json_schema/detail/regex/walk_work.hpp>
#include <webcpp/json_schema/detail/user_keyword.hpp>
#include <webcpp/json_schema/detail/vm/work.hpp>
#include <webcpp/json_schema/errors.hpp>
#include <webcpp/json_schema/formats/format_set.hpp>
#include <webcpp/json_schema/ir/document.hpp>
#include <webcpp/json_schema/ir/ids.hpp>
#include <webcpp/json_schema/ir/keyword.hpp>
#include <webcpp/json_schema/ir/node.hpp>
#include <webcpp/json_schema/regex/regex_policy.hpp>
#include <webcpp/json_schema/traits.hpp>
#include <webcpp/json_schema/validator/options.hpp>
#include <webcpp/json_schema/vocabulary/vocabulary.hpp>

#include <webcpp/lexical/regex/features.hpp>
#include <webcpp/lexical/regex/walk.hpp>

#include <boost/container/map.hpp>
#include <boost/system/error_code.hpp>
#include <boost/throw_exception.hpp>

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>

namespace webcpp::json_schema::detail {

/**
 The index of the first of `added` entries appended to a table of the plan that holds `size`.

 A table holds at most 2^32 - 1 entries, since 2^32 - 1 is never an index (it is @ref no_block and
 @ref no_location), and never more than `max_size`, its vector's `max_size()`, which is the
 smaller of the two on a 32-bit target such as wasm32.

 @param size The entries the table holds.
 @param added The entries to append.
 @param max_size The most entries the table's vector can hold.
 @return `size`, as an index.
 @throws std::length_error When the table would pass either limit; without exceptions, the
 program ends.
*/
[[nodiscard]] inline std::uint32_t plan_index(std::size_t size, std::size_t added,
                                              std::size_t max_size) {
    const std::size_t limit = std::min<std::size_t>(0xFFFF'FFFFU, max_size);
    if (added > limit || size > limit - added) {
        boost::throw_exception(std::length_error("webcpp::json_schema: a plan is full"));
    }
    return static_cast<std::uint32_t>(size);
}

/**
 Lowers the nodes of a document into a plan, a block per node, as the walk reaches them.

 A node's block is reserved the first time an instruction names it, and the blocks are lowered in
 the order they were reserved, so the plan's blocks follow a breadth-first walk from the root, and
 its block table is the walk's queue. Each keyword that applies to one type of instance opens
 with a `type_guard`. The keywords that one instruction serves (`properties`, `patternProperties`
 and `additionalProperties`; `prefixItems` and `items`; `if`, `then` and `else`; `contains`,
 `minContains` and `maxContains`; the content keywords) are lowered together, where the first of
 them stands, and their subschemas reach their blocks in the order the keywords stand.
 `unevaluatedProperties` and `unevaluatedItems` are lowered after every other keyword of their
 node, since they read what the others evaluated; a node in their scope (@ref evaluated_scopes)
 gets loops that mark what they evaluate and an `anyOf` that runs every alternative.

 Every table, and every scratch one, is allocated through the traits' allocator; a pattern is
 compiled once for each distinct text, looked up by an ordered map, never a hash.

 @tparam Traits The traits of the document and of the plan.
*/
template <traits Traits>
class lowering {
public:
    /** The allocator of the plan and of the scratch tables. */
    using allocator_type = Traits::allocator_type;

    /** The document lowered. */
    using document_type = ir::basic_document<Traits>;

    /** The plan built. */
    using plan_type = plan<Traits>;

    /**
     An empty plan for `document`, in `allocator`.

     @param document The document, checked; it must outlive the lowering.
     @param allocator The allocator of the plan and of the scratch tables.
     @param options The options: the patterns' step budget, limits and accepted dangers, whether
     formats assert, by which checks, whether content does, and the user vocabularies; the set and
     the vocabularies must outlive the lowering.
    */
    lowering(const document_type& document, allocator_type allocator,
             const basic_compile_options<Traits>& options)
        : document_(document),
          allocator_(allocator),
          regex_step_budget_(options.regex_step_budget),
          regex_limits_(options.regex_limits),
          pattern_steps_left_(options.work_budget != 0 ? options.work_budget : default_work),
          accepted_dangers_(options.accept_dangerous_regex),
          format_assertion_(options.format_assertion),
          formats_(options.formats),
          content_assertion_(options.content_assertion),
          vocabularies_(options.vocabularies),
          plan_{
              .code = table<instruction>(rebind<instruction>(allocator)),
              .blocks = table<block>(rebind<block>(allocator)),
              .flag_blocks = table<block>(rebind<block>(allocator)),
              .locations = table<keyword_location>(rebind<keyword_location>(allocator)),
              .operands = table<std::uint32_t>(rebind<std::uint32_t>(allocator)),
              .dynamic_targets = table<dynamic_target>(rebind<dynamic_target>(allocator)),
              .regexes = table<regex_type>(rebind<regex_type>(allocator)),
              .formats = table<format_check>(rebind<format_check>(allocator)),
              .user_checks = table<user_check>(rebind<user_check>(allocator)),
              .accepted_regexes = table<accepted_regex>(rebind<accepted_regex>(allocator)),
              .clamped_nesting =
                  options.regex_limits.max_nesting > json_schema::regex_limits::nesting_ceiling
                      ? options.regex_limits.max_nesting
                      : 0,
              .root_block = 0,
          },
          block_of_node_(document.size(), no_block, rebind<std::uint32_t>(allocator)),
          regex_of_text_(std::less<>(),
                         rebind<std::pair<const ir::string_id, std::uint32_t>>(allocator)),
          names_(rebind<std::pair<std::uint32_t, std::uint32_t>>(allocator)),
          patterns_(rebind<std::pair<std::uint32_t, std::uint32_t>>(allocator)),
          dynamic_anchors_(rebind<dynamic_anchor>(allocator)),
          scopes_(document, allocator),
          where_(rebind<char>(allocator)) {}

    /**
     The block of `node`, reserved and queued the first time the node is reached.

     @param node The node.
     @return Its block's index.
    */
    std::uint32_t block_of(ir::node_id node) {
        std::uint32_t& known = block_of_node_[static_cast<std::size_t>(node)];
        if (known != no_block) {
            return known;
        }
        known = next_index(plan_.blocks, 1);
        plan_.blocks.push_back({.first = 0, .count = 0, .node = node, .flags = 0});
        return known;
    }

    /**
     The next block reserved and not lowered yet.

     @return Its index, or nothing when every block reserved is lowered.
    */
    std::optional<std::uint32_t> next_queued() noexcept {
        if (lowered_ == plan_.blocks.size()) {
            return std::nullopt;
        }
        return lowered_++;
    }

    /**
     Lowers the node of the block `index`: `fail` for the schema `false`, each keyword in IR order,
     but `unevaluatedProperties` and `unevaluatedItems`, which follow them, the annotations that
     are constants, in IR order, then `ret`.

     @param index The block, reserved.
     @return Nothing, or @ref errc::invalid_regex for a pattern the regex policy refuses, `where`
     its keyword's pointer and `what` the pattern; or the refusal of a user keyword that the
     options do not have (@ref errc::unknown_vocabulary) or that has no value (@ref
     errc::invalid_ir); or @ref errc::unsupported_encoding, as @ref lower_content.
    */
    result<void> lower_block(std::uint32_t index) {
        const ir::node_id node = plan_.blocks[index].node;
        const std::uint32_t first = next_index(plan_.code, 0);
        lowered_groups_ = {};
        lowered_format_.reset();
        lowered_content_ = {};
        scope_ = scopes_.of(node);
        if (document_.at(node).kind == ir::node_kind::never_valid) {
            emit({.op = opcode::fail});
        }
        const std::span<const ir::keyword> keywords = document_.keywords(node);
        for (const ir::keyword& k : keywords) {
            if (auto r = lower_keyword(node, k); !r) {
                return r;
            }
        }
        for (const ir::keyword& k : keywords) {
            lower_unevaluated(node, k);
        }
        for (const ir::keyword& k : keywords) {
            lower_annotation(node, k);
        }
        emit({.op = opcode::ret});
        plan_.blocks[index].first = first;
        plan_.blocks[index].count = static_cast<std::uint32_t>(plan_.code.size() - first);
        return {};
    }

    /**
     Refuses a document with a chain of schemas applied to one value that never ends, or longer
     than `longest` steps.

     @return Nothing, or, `where` the chain's first keyword, @ref errc::reference_cycle, `what` the
     locations of the cycle's keywords, joined by ` -> `, or @ref errc::schema_too_deep. If the
     scope analysis exhausts `steps`, @ref errc::schema_analysis_limit.
    */
    result<void> refuse_endless(std::size_t longest, std::size_t steps) {
        const auto fault =
            cycle_search<Traits>(document_, longest, content_assertion_, allocator_).find(steps);
        if (!fault) {
            return {};
        }
        if (fault->code == errc::schema_analysis_limit) {
            return make_diagnostic(fault->code, "options", "max_schema_analysis_steps");
        }
        const keyword_location& first = fault->keywords.front();
        if (fault->code != errc::reference_cycle) {
            spell(first.node, keyword_at(first));
            return make_diagnostic(fault->code, where_, "");
        }
        auto around = basic_string<Traits>(rebind<char>(allocator_));
        for (const keyword_location& at : fault->keywords) {
            if (around.size() > decltype(diagnostic::what)::static_capacity) {
                break;  // the diagnostic holds no more, however long the cycle
            }
            if (!around.empty()) {
                around.append(" -> ");
            }
            spell(at.node, keyword_at(at));
            around.append(where_);
        }
        spell(first.node, keyword_at(first));
        return make_diagnostic(errc::reference_cycle, where_, around);
    }

    /**
     Writes the plan's `dynamic_targets`, and flags the blocks of each resource in them, once every
     block is lowered: no block is flagged in a plan that looks nothing up.
    */
    void finish_dynamic_scope() {
        table<bool> kept(document_.resources().size(), false, rebind<bool>(allocator_));
        for (const dynamic_anchor& a : dynamic_anchors_) {
            if (a.target.block != no_block) {
                plan_.dynamic_targets.push_back(a.target);
                kept[static_cast<std::size_t>(a.target.resource)] = true;
            }
        }
        if (plan_.dynamic_targets.empty()) {
            return;
        }
        for (block& b : plan_.blocks) {
            if (kept[static_cast<std::size_t>(document_.at(b.node).resource)]) {
                b.flags = flag_bit;
            }
        }
    }

    /**
     Takes the plan.

     @return The plan; the lowering holds none after.
    */
    plan_type release() noexcept { return std::move(plan_); }

private:
    template <class T>
    using rebind = std::allocator_traits<allocator_type>::template rebind_alloc<T>;

    template <class T>
    using table = plan_type::template table<T>;

    using regex_type = plan_type::regex_type;

    using regex_policy = Traits::regex_policy;

    using user_check = detail::user_check<Traits>;

    /** The fused instructions lowered in the current node, each where its first keyword stands. */
    struct groups {
        /** `loop_properties`. */
        bool properties = false;
        /** `loop_items`. */
        bool items = false;
        /** `if_then_else`. */
        bool conditional = false;
        /** `loop_contains`. */
        bool contains = false;
        /** `assert_content`. */
        bool content = false;
    };

    /** A dynamic anchor: what a jump to it finds, its block reserved with its name's, and its node.
     */
    struct dynamic_anchor {
        /** What the plan keeps of it. */
        dynamic_target target{};
        /** Its node. */
        ir::node_id node{};
    };

    /** The index of the first of `added` entries appended to `t`, as @ref plan_index checks it. */
    template <class T>
    static std::uint32_t next_index(const table<T>& t, std::size_t added) {
        return plan_index(t.size(), added, t.max_size());
    }

    /** The id of the keyword `k`, which belongs to `node`. */
    [[nodiscard]] ir::keyword_id id_of(ir::node_id node, const ir::keyword& k) const noexcept {
        const std::span<const ir::keyword> keywords = document_.keywords(node);
        const std::uint32_t index =
            document_.at(node).keywords.first + static_cast<std::uint32_t>(&k - keywords.data());
        return ir::keyword_id{index};
    }

    void emit(const instruction& in) {
        (void)next_index(plan_.code, 1);
        plan_.code.push_back(in);
    }

    /** Adds the location of `k`, in `node`, and returns its index. */
    std::uint32_t locate(ir::node_id node, const ir::keyword& k) {
        const std::uint32_t at = next_index(plan_.locations, 1);
        plan_.locations.push_back({.keyword = id_of(node, k), .node = node});
        return at;
    }

    /** Emits `in`, after the `type_guard` that skips it when the instance is not of `type`. */
    void emit_guarded(ir::type_set::bit type, const instruction& in) {
        emit({.op = opcode::type_guard, .small = type, .a = 1, .location = in.location});
        emit(in);
    }

    /** Appends `words` to the operands, and returns the index of the first. */
    std::uint32_t append(std::span<const std::uint32_t> words) {
        const std::uint32_t first = next_index(plan_.operands, words.size());
        plan_.operands.insert(plan_.operands.end(), words.begin(), words.end());
        return first;
    }

    /** Appends one word to the operands, and returns its index. */
    std::uint32_t append(std::uint32_t word) { return append(std::span(&word, 1)); }

    /** The low word of a count. */
    static std::uint32_t low(std::uint64_t n) noexcept {
        return static_cast<std::uint32_t>(n & 0xFFFF'FFFFU);
    }

    /** The high word of a count. */
    static std::uint32_t high(std::uint64_t n) noexcept {
        return static_cast<std::uint32_t>(n >> 32U);
    }

    /**
     Lowers one keyword by its kind; a kind that only annotates, or with no instruction yet, lowers
     to nothing.
    */
    result<void> lower_keyword(ir::node_id node, const ir::keyword& k) {
        using kind = ir::keyword_kind;
        switch (k.kind) {
            case kind::type: lower_type(node, k); return {};
            case kind::const_:
            case kind::enum_: lower_constants(node, k); return {};
            case kind::multiple_of:
            case kind::maximum:
            case kind::exclusive_maximum:
            case kind::minimum:
            case kind::exclusive_minimum: lower_bound(node, k); return {};
            case kind::max_length:
            case kind::min_length:
            case kind::max_items:
            case kind::min_items:
            case kind::max_properties:
            case kind::min_properties: lower_count(node, k); return {};
            case kind::unique_items: lower_unique(node, k); return {};
            case kind::pattern: return lower_pattern(node, k);
            case kind::format: lower_format(node, k); return {};
            case kind::user: return lower_user(node, k);
            case kind::required:
            case kind::dependent_required: lower_required(node, k); return {};
            case kind::all_of:
            case kind::any_of:
            case kind::one_of: lower_list(node, k); return {};
            case kind::not_:
            case kind::property_names:
            case kind::dependent_schemas: lower_subschemas(node, k); return {};
            case kind::ref: lower_jump(node, k, std::get<ir::reference>(k.data).target); return {};
            case kind::dynamic_ref: lower_dynamic_reference(node, k); return {};
            case kind::if_:
            case kind::then_:
            case kind::else_: lower_conditional(node); return {};
            case kind::properties:
            case kind::pattern_properties:
            case kind::additional_properties: return lower_properties(node);
            case kind::prefix_items:
            case kind::items: lower_items(node); return {};
            case kind::contains:
            case kind::min_contains:
            case kind::max_contains: lower_contains(node); return {};
            case kind::content_encoding:
            case kind::content_media_type:
            case kind::content_schema: return lower_content(node);
            default: return {};
        }
    }

    /**
     The annotation of a keyword whose value is the schema's: the meta-data, OpenAPI 3.0's, a
     keyword nothing knows, `format` and the content keywords, which annotate strings alone.

     `contentSchema` annotates beside `contentMediaType` only (validation, section 8.5), and not
     when it was built in code, where nothing wrote its value.
    */
    void lower_annotation(ir::node_id node, const ir::keyword& k) {
        using kind = ir::keyword_kind;
        switch (k.kind) {
            case kind::title:
            case kind::description:
            case kind::default_:
            case kind::deprecated:
            case kind::read_only:
            case kind::write_only:
            case kind::examples:
            case kind::discriminator:
            case kind::example:
            case kind::xml:
            case kind::external_docs:
            case kind::unknown:
                emit_annotation(node, k, 0, std::get<ir::constant>(k.data).value);
                return;
            case kind::format: {
                const std::uint8_t asserts = lowered_format_ ? third_flag_bit : std::uint8_t{0};
                emit_annotation(node, k, second_flag_bit | asserts,
                                std::get<ir::format_payload>(k.data).name,
                                lowered_format_.value_or(0));
                return;
            }
            case kind::content_encoding:
                emit_annotation(
                    node, k, flag_bit | second_flag_bit, std::get<ir::text>(k.data).value,
                    lowered_content_.encoding == nullptr ? content_holds : content_decodes);
                return;
            case kind::content_media_type:
                emit_annotation(
                    node, k, flag_bit | second_flag_bit, std::get<ir::text>(k.data).value,
                    lowered_content_.media_type == nullptr ? content_holds : content_parses);
                return;
            case kind::content_schema:
                if (k.source != ir::no_value &&
                    document_.find(node, kind::content_media_type) != nullptr) {
                    emit_annotation(
                        node, k, flag_bit, k.source,
                        lowered_content_.schema == nullptr ? content_holds : content_conforms);
                }
                return;
            default: return;
        }
    }

    /**
     `unevaluatedProperties` and `unevaluatedItems`: their loop, guarded by `object` or `array`,
     which marks every member or item after it when the node is reached from the scope of another
     of its kind.
    */
    void lower_unevaluated(ir::node_id node, const ir::keyword& k) {
        const bool properties = k.kind == ir::keyword_kind::unevaluated_properties;
        if (!properties && k.kind != ir::keyword_kind::unevaluated_items) {
            return;
        }
        const std::uint32_t at = locate(node, k);
        const std::uint32_t b = block_of(child_of(k));
        const std::uint8_t scope = properties ? properties_scope : items_scope;
        emit_guarded(properties ? ir::type_set::object : ir::type_set::array,
                     {
                         .op = properties ? opcode::loop_unevaluated_properties
                                          : opcode::loop_unevaluated_items,
                         .flags = nested(scope),
                         .a = b,
                         .location = at,
                     });
    }

    /**
     @ref flag_bit when the node being lowered is reached from another node's scope of `scope`'s
     kind; else 0.
    */
    [[nodiscard]] std::uint8_t nested(std::uint8_t scope) const noexcept {
        const unsigned shifted = static_cast<unsigned>(scope) << nested_shift;
        return (static_cast<unsigned>(scope_) & shifted) != 0 ? flag_bit : std::uint8_t{0};
    }

    /** @ref flag_bit when the node being lowered is in a scope of `scope`'s kind; else 0. */
    [[nodiscard]] std::uint8_t marks(std::uint8_t scope) const noexcept {
        return (scope_ & scope) != 0 ? flag_bit : std::uint8_t{0};
    }

    /**
     Emits the `annotate` of `k` with `flags`, its value the id `value`, `check` what it asserted: a
     format's check, or a @ref content_step.
    */
    template <class Id>
    void emit_annotation(ir::node_id node, const ir::keyword& k, std::uint8_t flags, Id value,
                         std::uint32_t check = 0) {
        emit({
            .op = opcode::annotate,
            .flags = flags,
            .a = static_cast<std::uint32_t>(value),
            .b = check,
            .location = locate(node, k),
        });
    }

    /** `type`: `assert_type`, unguarded. */
    void lower_type(ir::node_id node, const ir::keyword& k) {
        const auto& t = std::get<ir::types>(k.data);
        emit({
            .op = opcode::assert_type,
            .flags = t.integer_by_value ? flag_bit : std::uint8_t{0},
            .small = t.set.bits,
            .location = locate(node, k),
        });
    }

    /** `const` and `enum`: the value, or the values in the operands. */
    void lower_constants(ir::node_id node, const ir::keyword& k) {
        if (k.kind == ir::keyword_kind::const_) {
            const auto value = static_cast<std::uint32_t>(std::get<ir::constant>(k.data).value);
            emit({.op = opcode::assert_const, .a = value, .location = locate(node, k)});
            return;
        }
        const std::span<const ir::value_id> values =
            document_.values(std::get<ir::constants>(k.data).values);
        const std::uint32_t first = next_index(plan_.operands, values.size());
        for (const ir::value_id v : values) {
            plan_.operands.push_back(static_cast<std::uint32_t>(v));
        }
        emit({
            .op = opcode::assert_enum,
            .a = first,
            .b = static_cast<std::uint32_t>(values.size()),
            .location = locate(node, k),
        });
    }

    /** The opcode of `multipleOf` or of one of the four bounds. */
    static opcode bound_opcode(ir::keyword_kind kind) noexcept {
        switch (kind) {
            case ir::keyword_kind::multiple_of: return opcode::assert_multiple_of;
            case ir::keyword_kind::maximum: return opcode::assert_maximum;
            case ir::keyword_kind::exclusive_maximum: return opcode::assert_exclusive_maximum;
            case ir::keyword_kind::minimum: return opcode::assert_minimum;
            default: return opcode::assert_exclusive_minimum;
        }
    }

    /** `multipleOf` and the four bounds: the number, guarded by `number`. */
    void lower_bound(ir::node_id node, const ir::keyword& k) {
        const opcode op = bound_opcode(k.kind);
        const auto value = static_cast<std::uint32_t>(std::get<ir::bound>(k.data).value);
        emit_guarded(ir::type_set::number, {.op = op, .a = value, .location = locate(node, k)});
    }

    /** The limits on a size: the count's two words, `flags` set for a maximum. */
    void lower_count(ir::node_id node, const ir::keyword& k) {
        using kind = ir::keyword_kind;
        const bool maximum = k.kind == kind::max_length || k.kind == kind::max_items ||
                             k.kind == kind::max_properties;
        ir::type_set::bit type = ir::type_set::object;
        opcode op = opcode::assert_property_count;
        if (k.kind == kind::max_length || k.kind == kind::min_length) {
            type = ir::type_set::string;
            op = opcode::assert_length;
        } else if (k.kind == kind::max_items || k.kind == kind::min_items) {
            type = ir::type_set::array;
            op = opcode::assert_item_count;
        }
        const std::uint64_t n = std::get<ir::count>(k.data).value;
        emit_guarded(type, {
                               .op = op,
                               .flags = maximum ? flag_bit : std::uint8_t{0},
                               .a = low(n),
                               .b = high(n),
                               .location = locate(node, k),
                           });
    }

    /** `uniqueItems`: `assert_unique` when it is `true`, else nothing. */
    void lower_unique(ir::node_id node, const ir::keyword& k) {
        const boost::json::value& v = document_.value(std::get<ir::constant>(k.data).value);
        if (!v.is_bool() || !v.get_bool()) {
            return;
        }
        emit_guarded(ir::type_set::array,
                     {.op = opcode::assert_unique, .location = locate(node, k)});
    }

    /** `pattern`: the regex, compiled, guarded by `string`. */
    result<void> lower_pattern(ir::node_id node, const ir::keyword& k) {
        const ir::string_id text = std::get<ir::text>(k.data).value;
        const auto regex = regex_of(node, k, text, false);
        if (!regex) {
            return regex.error();
        }
        emit_guarded(ir::type_set::string,
                     {.op = opcode::assert_pattern, .a = *regex, .location = locate(node, k)});
        return {};
    }

    /**
     `format`, when the options or its vocabulary make it assert: the check the set has under its
     name, guarded by `string`; else nothing, a name the set does not hold too.
    */
    void lower_format(ir::node_id node, const ir::keyword& k) {
        const auto& format = std::get<ir::format_payload>(k.data);
        if (!format.assertion && !format_assertion_) {
            return;
        }
        const auto entry =
            std::ranges::find(formats_, document_.string(format.name), &format_entry::name);
        if (entry == formats_.end()) {
            return;
        }
        const std::uint32_t check = next_index(plan_.formats, 1);
        plan_.formats.push_back(
            {.check = entry->check, .check_in = entry->check_in, .work = entry->work});
        lowered_format_ = check;
        emit_guarded(ir::type_set::string,
                     {.op = opcode::assert_format, .a = check, .location = locate(node, k)});
    }

    /**
     The content keywords, when the options make them assert: one `assert_content`, guarded by
     `string`, located at the first of its steps, where the first of them stands; nothing for a
     media type that nothing here reads, and @ref errc::unsupported_encoding for such an encoding.
    */
    result<void> lower_content(ir::node_id node) {
        if (!content_assertion_ || std::exchange(lowered_groups_.content, true)) {
            return {};
        }
        const asserted_content c = content_of(document_, node);
        if (c.unsupported != nullptr) {
            spell(node, *c.unsupported);
            return make_diagnostic(errc::unsupported_encoding, where_,
                                   text_of(document_, *c.unsupported));
        }
        const ir::keyword* const first = c.encoding != nullptr ? c.encoding : c.media_type;
        if (first == nullptr) {
            return {};
        }
        lowered_content_ = c;
        const std::uint32_t at = locate(node, *first);
        const std::uint8_t base64 = c.encoding != nullptr ? flag_bit : std::uint8_t{0};
        const std::uint8_t json = c.media_type != nullptr ? second_flag_bit : std::uint8_t{0};
        emit_guarded(ir::type_set::string,
                     {
                         .op = opcode::assert_content,
                         .flags = static_cast<std::uint8_t>(base64 | json),
                         .a = c.schema != nullptr ? block_of(child_of(*c.schema)) : no_block,
                         .location = at,
                     });
        return {};
    }

    /**
     A user keyword: a call of its function, which asks the types it applies to itself, since they
     are a set, and annotates, since it alone knows whether the keyword passed.
    */
    result<void> lower_user(ir::node_id node, const ir::keyword& k) {
        const std::string_view name = document_.string(k.name);
        const auto* user = user_keyword_at(vocabularies_, std::get<ir::user_payload>(k.data), name);
        if (user == nullptr || k.source == ir::no_value) {
            spell(node, k);
            return make_diagnostic(user == nullptr ? errc::unknown_vocabulary : errc::invalid_ir,
                                   where_, name);
        }
        const std::uint32_t check = next_index(plan_.user_checks, 1);
        plan_.user_checks.push_back({.validate = user->validate, .work = user->work});
        emit({
            .op = opcode::call_user,
            .flags = user->annotates ? std::uint8_t{flag_bit | second_flag_bit} : flag_bit,
            .small = user->applies_to.bits,
            .a = check,
            .location = locate(node, k),
        });
        return {};
    }

    /** `required`, the names in the operands, and `dependentRequired`, the IR's range. */
    void lower_required(ir::node_id node, const ir::keyword& k) {
        if (k.kind == ir::keyword_kind::dependent_required) {
            const ir::range r = std::get<ir::dependencies>(k.data).entries;
            emit_guarded(ir::type_set::object, {
                                                   .op = opcode::assert_dependent_required,
                                                   .a = r.first,
                                                   .b = r.count,
                                                   .location = locate(node, k),
                                               });
            return;
        }
        const std::span<const ir::string_id> names =
            document_.strings(std::get<ir::names>(k.data).strings);
        const std::uint32_t first = next_index(plan_.operands, names.size());
        for (const ir::string_id name : names) {
            plan_.operands.push_back(static_cast<std::uint32_t>(name));
        }
        emit_guarded(ir::type_set::object, {
                                               .op = opcode::assert_required,
                                               .a = first,
                                               .b = static_cast<std::uint32_t>(names.size()),
                                               .location = locate(node, k),
                                           });
    }

    /**
     `allOf`, `anyOf` and `oneOf`: the children's blocks in the operands; an `anyOf` in the scope
     of an `unevaluated*` runs every alternative.
    */
    void lower_list(ir::node_id node, const ir::keyword& k) {
        using kind = ir::keyword_kind;
        opcode op = opcode::one_of;
        if (k.kind == kind::all_of) {
            op = opcode::all_of;
        } else if (k.kind == kind::any_of) {
            op = opcode::any_of;
        }
        const std::span<const ir::node_id> children =
            document_.nodes(std::get<ir::subschema_list>(k.data).nodes);
        const std::uint32_t at = locate(node, k);
        const std::uint32_t first = reserve_blocks(children);
        emit({
            .op = op,
            .flags = op == opcode::any_of && scope_ != 0 ? flag_bit : std::uint8_t{0},
            .a = first,
            .b = static_cast<std::uint32_t>(children.size()),
            .location = at,
        });
    }

    /** Reserves the blocks of `children`, in order, in the operands; returns the first's index. */
    std::uint32_t reserve_blocks(std::span<const ir::node_id> children) {
        const std::uint32_t first = next_index(plan_.operands, children.size());
        for (const ir::node_id child : children) {
            const std::uint32_t b = block_of(child);
            plan_.operands.push_back(b);
        }
        return first;
    }

    /**
     `not`, `propertyNames` (guarded by `object`) and `dependentSchemas` (guarded by `object`, its
     (name, block) pairs in the operands).
    */
    void lower_subschemas(ir::node_id node, const ir::keyword& k) {
        const std::uint32_t at = locate(node, k);
        if (k.kind == ir::keyword_kind::not_) {
            const std::uint32_t b = block_of(std::get<ir::subschema>(k.data).schema);
            emit({.op = opcode::not_, .a = b, .location = at});
            return;
        }
        if (k.kind == ir::keyword_kind::property_names) {
            const std::uint32_t b = block_of(std::get<ir::subschema>(k.data).schema);
            emit_guarded(ir::type_set::object,
                         {.op = opcode::loop_property_names, .a = b, .location = at});
            return;
        }
        const std::span<const ir::named_subschema> entries =
            document_.entries(std::get<ir::named_subschemas>(k.data).entries);
        const std::uint32_t first = next_index(plan_.operands, 2 * entries.size());
        for (const ir::named_subschema& e : entries) {
            const std::uint32_t b = block_of(e.schema);
            plan_.operands.push_back(static_cast<std::uint32_t>(e.name));
            plan_.operands.push_back(b);
        }
        emit_guarded(ir::type_set::object, {
                                               .op = opcode::loop_dependent_schemas,
                                               .a = first,
                                               .b = static_cast<std::uint32_t>(entries.size()),
                                               .location = at,
                                           });
    }

    /** `$ref`: a jump to the target's block, lowered once however many jump to it. */
    void lower_jump(ir::node_id node, const ir::keyword& k, ir::node_id target) {
        const std::uint32_t at = locate(node, k);
        emit({.op = opcode::jump, .a = block_of(target), .location = at});
    }

    /**
     `$dynamicRef` and `$recursiveRef`: a lookup when it is bookended, else a jump.

     Tip: a `$recursiveAnchor` is a dynamic anchor without a name, which no `$dynamicAnchor` can
     be, so that both are looked up alike and neither finds the other's.
    */
    void lower_dynamic_reference(ir::node_id node, const ir::keyword& k) {
        const auto& r = std::get<ir::dynamic_reference>(k.data);
        if (!r.bookended) {
            lower_jump(node, k, r.initial_target);
            return;
        }
        const std::uint32_t at = locate(node, k);
        const std::uint32_t initial = block_of(r.initial_target);
        reserve_dynamic(r.anchor);
        emit({
            .op = opcode::dynamic_jump,
            .a = static_cast<std::uint32_t>(r.anchor),
            .b = initial,
            .location = at,
        });
    }

    /** Reserves the block of every dynamic anchor of `name`, the first time one is looked up. */
    void reserve_dynamic(ir::string_id name) {
        if (dynamic_anchors_.empty()) {
            for (const ir::anchor& a : document_.anchors()) {
                if (a.dynamic) {
                    dynamic_anchors_.push_back({
                        .target = {.name = a.name, .resource = a.resource, .block = no_block},
                        .node = a.target,
                    });
                }
            }
            std::ranges::sort(dynamic_anchors_, std::less<>(), &dynamic_anchor::target);
        }
        const auto name_of = [](const dynamic_anchor& a) { return a.target.name; };
        for (auto a = std::ranges::lower_bound(dynamic_anchors_, name, std::less<>(), name_of);
             a != dynamic_anchors_.end() && a->target.name == name && a->target.block == no_block;
             ++a) {
            a->target.block = block_of(a->node);
        }
    }

    /** The keywords of `node` of the kinds `kinds`, those it has, in the order they stand. */
    template <std::size_t N>
    [[nodiscard]] std::array<const ir::keyword*, N> in_order(
        ir::node_id node, const std::array<ir::keyword_kind, N>& kinds) const noexcept {
        std::array<const ir::keyword*, N> found{};
        std::ranges::transform(kinds, found.begin(),
                               [&](ir::keyword_kind kind) { return document_.find(node, kind); });
        // nullptr, for a keyword the node lacks, sorts last
        std::ranges::sort(found, [](const ir::keyword* x, const ir::keyword* y) {
            return y == nullptr ? x != nullptr : x != nullptr && std::less<>()(x, y);
        });
        return found;
    }

    /**
     The first keyword of `kinds`, taken in that order, that `node` has, or null: the keyword a
     fused instruction is located at, whatever order the members stand in.
    */
    template <std::size_t N>
    [[nodiscard]] const ir::keyword* first_present(
        ir::node_id node, const std::array<ir::keyword_kind, N>& kinds) const noexcept {
        for (const ir::keyword_kind kind : kinds) {
            if (const ir::keyword* k = document_.find(node, kind); k != nullptr) {
                return k;
            }
        }
        return nullptr;
    }

    /** The subschema of a keyword whose payload is one. */
    static ir::node_id child_of(const ir::keyword& k) {
        return std::get<ir::subschema>(k.data).schema;
    }

    /** `if`, `then` and `else`: one `if_then_else`, located at `if`; nothing without `if`. */
    void lower_conditional(ir::node_id node) {
        using kind = ir::keyword_kind;
        if (std::exchange(lowered_groups_.conditional, true)) {
            return;
        }
        const ir::keyword* condition = document_.find(node, kind::if_);
        if (condition == nullptr) {
            return;
        }
        std::array<std::uint32_t, 2> branches{no_block, no_block};
        std::uint32_t condition_block = no_block;
        for (const ir::keyword* k :
             in_order(node, std::array{kind::if_, kind::then_, kind::else_})) {
            if (k == nullptr) {
                break;
            }
            const std::uint32_t b = block_of(child_of(*k));
            if (k->kind == kind::if_) {
                condition_block = b;
            } else {
                branches[k->kind == kind::then_ ? 0 : 1] = b;
            }
        }
        const std::uint32_t at = locate(node, *condition);
        emit({
            .op = opcode::if_then_else,
            .a = condition_block,
            .b = append(branches),
            .location = at,
        });
    }

    /**
     `properties`, `patternProperties` and `additionalProperties`: one `loop_properties`, guarded
     by `object`, located at the first of them the node has in that order; their blocks are
     reserved in the order the members stand.
    */
    result<void> lower_properties(ir::node_id node) {
        using kind = ir::keyword_kind;
        if (std::exchange(lowered_groups_.properties, true)) {
            return {};
        }
        constexpr std::array row{
            kind::properties,
            kind::pattern_properties,
            kind::additional_properties,
        };
        const auto members = in_order(node, row);
        names_.clear();
        patterns_.clear();
        std::uint32_t additional = no_block;
        for (const ir::keyword* k : members) {
            if (k == nullptr) {
                break;
            }
            if (k->kind == kind::additional_properties) {
                additional = block_of(child_of(*k));
                continue;
            }
            if (auto r = reserve_entries(node, *k); !r) {
                return r;
            }
        }
        // a name is looked up among the names by their bytes; the patterns keep their order
        std::ranges::sort(names_, [&](const auto& x, const auto& y) {
            return document_.string(ir::string_id{x.first}) <
                   document_.string(ir::string_id{y.first});
        });
        const std::uint32_t at = locate(node, *first_present(node, row));
        const std::uint32_t name_table = append(static_cast<std::uint32_t>(names_.size()));
        append_pairs(names_);
        const std::uint32_t pattern_table = append(additional);
        (void)append(static_cast<std::uint32_t>(patterns_.size()));
        append_pairs(patterns_);
        emit_guarded(ir::type_set::object, {
                                               .op = opcode::loop_properties,
                                               .flags = marks(properties_scope),
                                               .a = name_table,
                                               .b = pattern_table,
                                               .location = at,
                                           });
        return {};
    }

    /** Reserves the blocks of the entries of `properties`, or of `patternProperties` with their
        regexes, into the scratch pairs. */
    result<void> reserve_entries(ir::node_id node, const ir::keyword& k) {
        const bool patterns = k.kind == ir::keyword_kind::pattern_properties;
        for (const ir::named_subschema& e :
             document_.entries(std::get<ir::named_subschemas>(k.data).entries)) {
            const std::uint32_t b = block_of(e.schema);
            if (!patterns) {
                names_.emplace_back(static_cast<std::uint32_t>(e.name), b);
                continue;
            }
            const auto regex = regex_of(node, k, e.name, true);
            if (!regex) {
                return regex.error();
            }
            patterns_.emplace_back(*regex, b);
        }
        return {};
    }

    /** Appends the pairs to the operands, flat. */
    void append_pairs(std::span<const std::pair<std::uint32_t, std::uint32_t>> pairs) {
        (void)next_index(plan_.operands, 2 * pairs.size());
        for (const auto& [first, second] : pairs) {
            plan_.operands.push_back(first);
            plan_.operands.push_back(second);
        }
    }

    /**
     `prefixItems` and `items`: one `loop_items`, guarded by `array`, located at `prefixItems` when
     the node has it, else at `items`; their blocks are reserved in the order the members stand.
    */
    void lower_items(ir::node_id node) {
        using kind = ir::keyword_kind;
        if (std::exchange(lowered_groups_.items, true)) {
            return;
        }
        constexpr std::array row{kind::prefix_items, kind::items};
        const auto members = in_order(node, row);
        std::uint32_t prefix = 0;
        std::uint32_t rest = no_block;
        bool counted = false;
        for (const ir::keyword* k : members) {
            if (k == nullptr) {
                break;
            }
            if (k->kind == kind::items) {
                rest = block_of(child_of(*k));
                continue;
            }
            const std::span<const ir::node_id> children =
                document_.nodes(std::get<ir::subschema_list>(k->data).nodes);
            prefix = append(static_cast<std::uint32_t>(children.size()));
            (void)reserve_blocks(children);
            counted = true;
        }
        if (!counted) {
            prefix = append(0U);
        }
        const std::uint32_t at = locate(node, *first_present(node, row));
        emit_guarded(ir::type_set::array, {
                                              .op = opcode::loop_items,
                                              .flags = marks(items_scope),
                                              .a = prefix,
                                              .b = rest,
                                              .location = at,
                                          });
    }

    /**
     `contains`, with `minContains` (1 when absent) and `maxContains`: one `loop_contains`,
     guarded by `array`, located at `contains`, where the first of them stands; nothing without
     `contains`.
    */
    void lower_contains(ir::node_id node) {
        using kind = ir::keyword_kind;
        if (std::exchange(lowered_groups_.contains, true)) {
            return;
        }
        const ir::keyword* contains = document_.find(node, kind::contains);
        if (contains == nullptr) {
            return;
        }
        const ir::keyword* minimum = document_.find(node, kind::min_contains);
        const ir::keyword* maximum = document_.find(node, kind::max_contains);
        const std::uint64_t min = minimum == nullptr ? 1 : std::get<ir::count>(minimum->data).value;
        const std::uint64_t max = maximum == nullptr ? 0 : std::get<ir::count>(maximum->data).value;
        const std::uint32_t at = locate(node, *contains);
        const auto& payload = std::get<ir::contains_payload>(contains->data);
        const std::uint32_t b = block_of(payload.schema);
        const std::array<std::uint32_t, 4> bounds{low(min), high(min), low(max), high(max)};
        std::uint8_t flags = maximum == nullptr ? std::uint8_t{0} : flag_bit;
        if (payload.annotates_items) {
            flags |= second_flag_bit;
            if (marks(items_scope) != 0) {
                flags |= third_flag_bit;
            }
        }
        emit_guarded(ir::type_set::array, {
                                              .op = opcode::loop_contains,
                                              .flags = flags,
                                              .a = b,
                                              .b = append(bounds),
                                              .location = at,
                                          });
    }

    /**
     The regex of the pattern `text`, compiled the first time it is met.

     lexical's walk judges it first, with the options' `regex_limits`, and its feature report finds
     its features, in one walk, whatever the backend; the backend's table, limits and thread
     strategy judge it next; the backend compiles it last.

     @param node The node of the keyword.
     @param k The keyword: `pattern`, or `patternProperties`, whose member `text` names.
     @param text The pattern.
     @param member Whether the pattern is a member's name, which the refusal's pointer ends with.
     @return Its index in the plan's regexes; or, `where` the pointer of the pattern and `what` the
     pattern, then why in parentheses but for the first: @ref errc::invalid_regex for a pattern
     ECMA-262 refuses, @ref errc::unsupported_regex for one past the limits, one using a feature
     the backend refuses or one its compile refuses, @ref errc::dangerous_regex for one the
     backend is not proven safe for, for a reason the options do not accept, and
     @ref errc::work_limit for one that the options' `work_budget` leaves no steps to read or to
     compile.
    */
    result<std::uint32_t> regex_of(ir::node_id node, const ir::keyword& k, ir::string_id text,
                                   bool member) {
        if (const auto found = regex_of_text_.find(text); found != regex_of_text_.end()) {
            return found->second;
        }
        const std::string_view pattern = document_.string(text);
        if (!spend(regex::walk_work(pattern, regex_limits_.max_length))) {
            return refuse(errc::work_limit, node, k, pattern, member, {});
        }
        if constexpr (regex::emits<regex_policy, allocator_type>) {
            // One walk feeds lexical's feature report and the backend's emitter.
            typename regex_policy::template emitter<allocator_type> written(pattern, allocator_);
            if constexpr (requires { written.end_after(pattern_steps_left_); }) {
                written.end_after(pattern_steps_left_);
            }
            const lexical::ecma262::report reported = report_features(pattern, &written);
            boost::system::error_code emission_error;
            if constexpr (requires {
                              {
                                  std::as_const(written).refusal()
                              } -> std::same_as<boost::system::error_code>;
                          }) {
                emission_error = std::as_const(written).refusal();
            }
            std::uint64_t emission_steps = 0;
            if constexpr (requires { std::uint64_t{std::as_const(written).work()}; }) {
                emission_steps = std::as_const(written).work();
            }
            return judge_and_compile(
                node, k, text, member, pattern, reported,
                [&](std::uint64_t& /*taken*/) {
                    return regex_policy::compile_emitted(written, allocator_, regex_step_budget_);
                },
                emission_steps, emission_error);
        } else {
            const lexical::ecma262::report reported = report_features<void>(pattern, nullptr);
            return judge_and_compile(node, k, text, member, pattern, reported,
                                     [&](std::uint64_t& taken) {
                                         return counted_compile<regex_policy>(
                                             pattern, allocator_, regex_step_budget_, taken);
                                     });
        }
    }

    /**
     What follows the walk of a new pattern: the verdict, the backend's refusals, the remaining
     judgment, then `compile` and the pattern's entry in the plan. `emission_steps`, those of what
     an emitter did, count before the backend reads it, and what `compile` says it took, after.
    */
    template <class Compile>
    result<std::uint32_t> judge_and_compile(ir::node_id node, const ir::keyword& k,
                                            ir::string_id text, bool member,
                                            std::string_view pattern,
                                            const lexical::ecma262::report& reported,
                                            Compile compile, std::uint64_t emission_steps = 0,
                                            boost::system::error_code emission_error = {}) {
        switch (reported.walk.verdict) {
            case lexical::ecma262::verdict::valid: break;
            case lexical::ecma262::verdict::invalid:
                return refuse(errc::invalid_regex, node, k, pattern, member, {});
            case lexical::ecma262::verdict::too_long:
            case lexical::ecma262::verdict::beyond_bounds:
                return refuse(errc::unsupported_regex, node, k, pattern, member,
                              regex::beyond_limits(reported.walk, regex_limits_));
        }
        if (!spend(emission_steps)) {
            return refuse(errc::work_limit, node, k, pattern, member, {});
        }
        const regex::judgment judged = regex::judge<regex_policy>(reported.found);
        if (!judged.refused.empty()) {
            regex::words why;
            regex::append_fitting(why, "the backend refuses ");
            regex::append_features(why, judged.refused);
            return refuse(errc::unsupported_regex, node, k, pattern, member, why);
        }
        const auto backend_refused = [&](boost::system::error_code error) {
            std::array<char, 128> buffer{};
            regex::words why;
            regex::append_fitting(why, error.message(buffer.data(), buffer.size()));
            return refuse(errc::unsupported_regex, node, k, pattern, member, why);
        };
        if (emission_error) {
            return backend_refused(emission_error);
        }
        if (const regex_danger refused = without(judged.dangers, accepted_dangers_);
            refused != regex_danger::none) {
            regex::words why;
            regex::append_fitting(why, "dangerous: ");
            regex::append_dangers(why, refused, judged.unverified);
            return refuse(errc::dangerous_regex, node, k, pattern, member, why);
        }
        std::uint64_t taken = 0;
        auto compiled = compile(taken);
        if (!compiled) {
            return backend_refused(compiled.error());
        }
        if (!spend(taken / regex_steps_per_step)) {
            return refuse(errc::work_limit, node, k, pattern, member, {});
        }
        const std::uint32_t index = next_index(plan_.regexes, 1);
        plan_.regexes.push_back(std::move(*compiled));
        regex_of_text_.emplace(text, index);
        if (judged.dangers != regex_danger::none) {
            plan_.accepted_regexes.push_back(accepted_regex{
                .regex = index,
                .text = text,
                .reasons = judged.dangers,
                .unverified = judged.unverified,
            });
        }
        return index;
    }

    /** Takes `steps` from those left for the patterns; false when there are fewer. */
    bool spend(std::uint64_t steps) noexcept {
        if (steps > pattern_steps_left_) {
            return false;
        }
        pattern_steps_left_ -= steps;
        return true;
    }

    /**
     lexical's walk of `pattern` with its feature report, and with `emitter` beside it when there
     is one, within the options' limits: its scratch, one entry per capturing group, in the plan's
     allocator, and none for a pattern too long to be read.
    */
    template <class Emitter>
    lexical::ecma262::report report_features(std::string_view pattern, Emitter* emitter) {
        const lexical::ecma262::limits bounds{
            .max_length = regex_limits_.max_length,
            .max_nesting = regex_limits_.max_nesting,
        };
        const std::size_t groups =
            pattern.size() > bounds.max_length ? 0 : lexical::ecma262::capturing_groups(pattern);
        table<lexical::ecma262::group_facts> scratch(
            groups, rebind<lexical::ecma262::group_facts>(allocator_));
        if constexpr (std::is_void_v<Emitter>) {
            return lexical::ecma262::report_features(pattern, scratch, bounds);
        } else {
            lexical::ecma262::feature_report found;
            regex::both<lexical::ecma262::feature_report, Emitter> each{
                .first = &found,
                .second = emitter,
            };
            const lexical::ecma262::walk_result walked =
                lexical::ecma262::walk(pattern, each, scratch, bounds);
            return {
                .walk = walked,
                .found = walked.verdict == lexical::ecma262::verdict::valid
                             ? found.found
                             : lexical::ecma262::features{},
            };
        }
    }

    /**
     The refusal of `pattern`: `code`, `where` the pointer of the keyword (and of the member, for
     `patternProperties`), after its resource's URI and a `#` in any but the root's, `what` the
     pattern and, when `why` is not empty, why in parentheses.
    */
    diagnostic refuse(errc code, ir::node_id node, const ir::keyword& k, std::string_view pattern,
                      bool member, const regex::words& why) {
        spell(node, k, member ? std::optional(pattern) : std::nullopt);
        return make_diagnostic(code, where_, regex::pattern_and_reason(pattern, why));
    }

    /** The keyword `at` names. */
    [[nodiscard]] const ir::keyword& keyword_at(const keyword_location& at) const noexcept {
        const std::uint32_t first = document_.at(at.node).keywords.first;
        return document_.keywords(at.node)[static_cast<std::uint32_t>(at.keyword) - first];
    }

    /**
     Spells into `where_` the location of `k`, a keyword of `node`, or of its member: a pointer in
     the root's resource, and after its resource's URI and a `#` in another.
    */
    void spell(ir::node_id node, const ir::keyword& k,
               std::optional<std::string_view> member = std::nullopt) {
        where_.clear();
        document_.write_pointer(document_.at(node).pointer, where_);
        append_token(where_, document_.string(k.name));
        if (member) {
            append_token(where_, *member);
        }
        if (const ir::resource_id resource = document_.at(node).resource;
            resource != ir::resource_id{0}) {
            make_absolute(
                where_,
                document_.string(document_.resources()[static_cast<std::size_t>(resource)].uri));
        }
    }

    const document_type& document_;
    allocator_type allocator_;
    std::size_t regex_step_budget_;
    /** The bounds every pattern is walked within. */
    json_schema::regex_limits regex_limits_;
    /** The steps left for the walks of the patterns (walk_work.hpp) and their compiles. */
    std::uint64_t pattern_steps_left_;
    /** The reasons a dangerous pattern may have and still compile. */
    regex_danger accepted_dangers_;
    bool format_assertion_;
    format_set formats_;
    bool content_assertion_;
    std::span<const basic_vocabulary<Traits>> vocabularies_;
    plan_type plan_;
    /** Each node's block, or @ref no_block before it is reached: by node id. */
    table<std::uint32_t> block_of_node_;
    /** How many blocks are lowered: the walk's queue is the blocks after them. */
    std::uint32_t lowered_ = 0;
    groups lowered_groups_{};
    /** The check of the current node's `format`, when it asserts. */
    std::optional<std::uint32_t> lowered_format_{};
    /** The current node's content keywords that assert. */
    asserted_content lowered_content_{};
    /** Each pattern's regex, by its interned text, so a text is compiled once. */
    boost::container::map<ir::string_id, std::uint32_t, std::less<>,
                          rebind<std::pair<const ir::string_id, std::uint32_t>>>
        regex_of_text_;
    /** The (name, block) pairs of `properties`, sorted before they are appended. */
    table<std::pair<std::uint32_t, std::uint32_t>> names_;
    /** The (regex, block) pairs of `patternProperties`. */
    table<std::pair<std::uint32_t, std::uint32_t>> patterns_;
    /** The document's dynamic anchors, in the plan's order, once a reference looks one up. */
    table<dynamic_anchor> dynamic_anchors_;
    /** The nodes in the scope of an `unevaluated*`. */
    evaluated_scopes<Traits> scopes_;
    /** The scopes of the node being lowered. */
    std::uint8_t scope_ = 0;
    /** The location of what is refused, spelled. */
    basic_string<Traits> where_;
};

/**
 Compiles a document into a plan: a block for each node the walk from the root reaches, numbered
 breadth first, keywords in IR order.

 Nothing recurses on the schema's depth: the walk's queue is the plan's block table. The plan
 holds memory linear in the document; every allocation, scratch included, goes through
 `allocator`.

 @tparam Traits The traits of the document.
 @param document The document, which @ref ir::basic_document::check accepts.
 @param allocator The allocator of the plan, its compiled patterns and the scratch.
 @param options The options; the compiler reads `max_schema_depth`, `max_schema_analysis_steps`,
 `format_assertion`, `formats`, `content_assertion`, `regex_step_budget`, `regex_limits`,
 `accept_dangerous_regex` and `vocabularies`.
 @param optimize Whether to optimize the plan (@ref optimizer); without, its two lists are one.
 @return The plan; @ref errc::reference_cycle, the cycle's keywords in `what`, for a document with
 a reachable cycle of references that consumes no part of the instance, and
 @ref errc::schema_too_deep for a chain of schemas applied to one value of more than
 `max_schema_depth` steps; @ref errc::schema_analysis_limit for an exhausted recheck;
 or the refusal of the first pattern, user keyword or encoding, in the walk's order, that is
 refused:
 @ref errc::invalid_regex, @ref errc::unsupported_regex or @ref errc::dangerous_regex, `where` its
 pointer and `what` the pattern, then why in parentheses but for an invalid one;
 @ref errc::unknown_vocabulary for a user keyword that the options' vocabularies do not have at its
 place, or @ref errc::invalid_ir for one without a value, `what` its name; and
 @ref errc::unsupported_encoding for a `contentEncoding` that asserts and is not `base64`.
 @throws std::bad_alloc When the allocator throws it; without exceptions, the program ends.
 @throws std::length_error When a table of the plan would pass 2^32 - 1 entries, or the most its
 vector holds, which is fewer on a 32-bit target (@ref plan_index); without exceptions, the
 program ends.
*/
template <traits Traits>
result<plan<Traits>> compile_plan(
    const ir::basic_document<Traits>& document, typename Traits::allocator_type allocator,
    const basic_compile_options<Traits>& options = basic_compile_options<Traits>(),
    bool optimize = true) {
    lowering<Traits> lower(document, allocator, options);
    if (const auto r =
            lower.refuse_endless(options.max_schema_depth, options.max_schema_analysis_steps);
        !r) {
        return r.error();
    }
    (void)lower.block_of(document.root());
    while (const auto next = lower.next_queued()) {
        if (const auto r = lower.lower_block(*next); !r) {
            return r.error();
        }
    }
    lower.finish_dynamic_scope();
    plan<Traits> compiled = lower.release();
    compiled.flag_blocks = compiled.blocks;
    if (optimize) {
        optimizer<Traits>(document, compiled, allocator).run();
    }
    return compiled;
}

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_COMPILER_COMPILE_HPP
