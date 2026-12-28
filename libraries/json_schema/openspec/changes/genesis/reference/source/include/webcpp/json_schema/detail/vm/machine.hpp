// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The machine: runs a compiled plan over an instance, iteratively, on an explicit stack of frames,
 and tells its sink what it evaluates.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_VM_MACHINE_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_VM_MACHINE_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/compiler/enum_table.hpp>
#include <webcpp/json_schema/detail/compiler/name_table.hpp>
#include <webcpp/json_schema/detail/compiler/opcode.hpp>
#include <webcpp/json_schema/detail/compiler/plan.hpp>
#include <webcpp/json_schema/detail/content/base64.hpp>
#include <webcpp/json_schema/detail/content/document_stack.hpp>
#include <webcpp/json_schema/detail/content/read_json.hpp>
#include <webcpp/json_schema/detail/json/equal.hpp>
#include <webcpp/json_schema/detail/json/exact_values.hpp>
#include <webcpp/json_schema/detail/json/hash.hpp>
#include <webcpp/json_schema/detail/json/json_resource.hpp>
#include <webcpp/json_schema/detail/json/pointer.hpp>
#include <webcpp/json_schema/detail/json/unique.hpp>
#include <webcpp/json_schema/detail/json/utf8.hpp>
#include <webcpp/json_schema/detail/memory/inline_stack.hpp>
#include <webcpp/json_schema/detail/numbers/arithmetic.hpp>
#include <webcpp/json_schema/detail/numbers/compare.hpp>
#include <webcpp/json_schema/detail/numbers/decompose.hpp>
#include <webcpp/json_schema/detail/numbers/multiple_of.hpp>
#include <webcpp/json_schema/detail/vm/event.hpp>
#include <webcpp/json_schema/detail/vm/sink.hpp>
#include <webcpp/json_schema/detail/vm/work.hpp>
#include <webcpp/json_schema/errors.hpp>
#include <webcpp/json_schema/ir/document.hpp>
#include <webcpp/json_schema/ir/ids.hpp>
#include <webcpp/json_schema/ir/keyword.hpp>
#include <webcpp/json_schema/ir/node.hpp>
#include <webcpp/json_schema/json/parse.hpp>
#include <webcpp/json_schema/output/error.hpp>
#include <webcpp/json_schema/regex/regex_policy.hpp>
#include <webcpp/json_schema/traits.hpp>
#include <webcpp/json_schema/vocabulary/vocabulary.hpp>

#include <boost/assert.hpp>
#include <boost/config.hpp>
#include <boost/json/array.hpp>
#include <boost/json/error.hpp>
#include <boost/json/object.hpp>
#include <boost/json/storage_ptr.hpp>
#include <boost/json/string.hpp>
#include <boost/json/value.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory_resource>
#include <new>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

namespace webcpp::json_schema::detail {

/**
 What a compiled schema shares between its handles: the document it was compiled from and its
 plan, both in the schema's allocator.

 @tparam Traits The traits of the document.
*/
template <traits Traits>
struct compiled_schema {
    /** The document, whose values the errors' `expected` point into. */
    ir::basic_document<Traits> document;

    /** The plan compiled from it. */
    plan<Traits> code;

    /** The exact numbers of the values that hold others, when the schema was read with them. */
    std::optional<exact_values<Traits>> numbers{};

    /** The `expected` of an error of the schema `false`, which no keyword holds. */
    boost::json::value false_schema{false};

    /** The `expected` of an error of a keyword built in code, which has no source value. */
    boost::json::value unwritten{};
};

/**
 One bit per evaluation of `anyOf` and `oneOf`, in the order a run meets them: whether its failed
 alternatives count (sink.hpp, P4). 256 bits live inline.
*/
using alternative_bits = inline_stack<std::uint64_t, 4>;

/**
 The bytes a `propertyNames` name takes before it reaches the validation's resource: a name up to
 about 240 bytes allocates nothing.
*/
inline constexpr std::size_t name_inline_bytes = 256;

/** Whether any bit of `bits` is set: an applicator whose failed alternatives count. */
inline bool any_bit(const alternative_bits& bits) noexcept {
    return std::ranges::any_of(bits, [](std::uint64_t word) { return word != 0; });
}

/** How a run of the machine goes. */
struct machine_options {
    /** The deepest nesting of the instance a run descends into. */
    std::size_t max_depth = 0;

    /** The deepest nesting of the JSON read from a string, on the parser's own recursion. */
    std::size_t max_content_depth = max_parse_depth;

    /** The most steps of the run (work.hpp); 0 for the default, which the instance's size raises.
     */
    std::uint64_t work_budget = 0;

    /** Whether the numbers are those of the texts read, the instance's and the schema's. */
    bool exact = false;

    /** On a first run of `validate`, the applicators whose failed alternatives count; else null. */
    alternative_bits* noted = nullptr;

    /** On a second run, the bits the first run noted; else null. */
    const alternative_bits* replayed = nullptr;

    /**
     With a recording sink, a storage that frees nothing and outlives what the sink records: the
     copy of a name `propertyNames` failed on, which an error points to, lives in it.
    */
    boost::json::storage_ptr names{};

    /**
     With a recording sink, whether a limit's error that no applicator kept is recorded again, at
     the root: the run before met it and the instance is invalid for it.
    */
    bool report_limit = false;
};

/**
 An assertion of a number that could not be evaluated, regardless of its applicators: one the traits
 cannot represent, or an infinity or a NaN, which say no number.
*/
struct number_fault {
    /**
     The unsupported number, in the instance or a meta-schema operand; of one in a content that
     asserts, the instance's string that holds it.
    */
    const boost::json::value* value = nullptr;
    /** Its source for the diagnostic; null when the value itself is no number, of the instance. */
    const exact_value* source = nullptr;
    /** The keyword that needed the number. */
    std::string_view keyword{};
};

/**
 The machine: runs a plan over an instance and tells `Sink` what it evaluates.

 It runs on an explicit stack of frames, one per block being run, and no depth of the schema or of
 the instance reaches the C++ stack: an applicator pushes its child's frame and waits, and gets the
 child's verdict when the child's block returns. Its frames, its two paths, its scope, its marks and
 its bits start in inline buffers (32 frames, 64 tokens, 16 resources, 16 marks, 256 bits), as
 does the one name
 `propertyNames` reads at a time (@ref name_inline_bytes), and grow in the validation's resource
 past them. A run that fits the inline storage needs no allocation for that scratch. An
 in-place applicator can add frames without descending into the instance.

 With a sink that does not record (`Sink::records` false), it calls none of the sink's members and
 short-circuits (P6), and pushes no path token, which only a recording sink renders. With one
 that records, it evaluates every branch and records each failed keyword's error after its
 subschemas'. It annotates after everything that can fail in a block, each loop the values it
 computed as it ends, and nothing where the sink has a `wants_annotations` that says it would keep
 none, nor on a name `propertyNames` reads, which is no value of the instance, nor inside one.

 In the scope of an `unevaluated*` (evaluated.hpp), a loop marks the members or items it evaluated,
 on a stack of marks that a frame ending invalid, a frame that descended into the instance, and
 `not` take back to where they began: so `unevaluatedProperties` and `unevaluatedItems` read the
 marks their own block left on their instance. A plan without them marks nothing.

 A `contentSchema` that asserts runs on the document read from its string, one level below it. The
 document is freed as its frame ends, or later when an error points into it: as the error is
 discarded, or with the machine, unless @ref take_documents took it.

 A run that reaches a limit, the depth of the instance or the steps of a pattern's search, cannot
 tell what is past it. Without records it ends there, the instance invalid. With records it goes on,
 the child past the limit failed, and @ref limited says that its verdict is not the one to keep:
 `validate` takes the other run's.

 A run out of work ends wherever it is, with records too, and @ref out_of_work says so: what its
 sink holds is then unfinished, for the caller to drop, and @ref conclude tells a sink of the root
 alone.

 @tparam Traits The traits of the compiled schema.
 @tparam Sink The sink, an @ref evaluation_sink. One that records says, with `pointing_errors()`,
 how many of the errors it holds point to the value they are about.
*/
template <traits Traits, class Sink>
    requires evaluation_sink<Sink>
class machine {
public:
    /** The validation's allocator, which a pattern's search gets. */
    using allocator_type = Traits::allocator_type;

    /**
     A machine for one run of `schema` over an instance.

     @param schema The compiled schema; it must outlive the machine.
     @param sink The sink; it must outlive the machine.
     @param allocator The validation's allocator, for the patterns' searches.
     @param resource The validation's resource, for the machine's stacks past their inline buffers,
     its scratch strings and the names `propertyNames` reads; it must outlive the machine.
     @param options The run's depth limit and its applicator bits.
     @param instance_numbers With `options.exact`, the numbers of the instance that its values do
     not hold; null when they hold every one.
    */
    machine(const compiled_schema<Traits>& schema, Sink& sink, allocator_type allocator,
            std::pmr::memory_resource& resource, machine_options options,
            const exact_values<Traits>* instance_numbers = nullptr) noexcept
        : schema_(schema),
          document_(schema.document),
          plan_(schema.code),
          blocks_(schema.code.list(Sink::records ? plan_list::record : plan_list::flag)),
          sink_(sink),
          allocator_(allocator),
          resource_(&resource),
          instance_numbers_(instance_numbers),
          schema_numbers_(options.exact && schema.numbers ? &*schema.numbers : nullptr),
          name_arena_(name_buffer_.data(), name_buffer_.size(), &resource),
          name_json_(name_arena_),
          name_(boost::json::storage_ptr(&name_json_)),
          options_(std::move(options)),
          frames_(std::pmr::polymorphic_allocator<frame>(&resource)),
          instance_path_(std::pmr::polymorphic_allocator<path_token>(&resource)),
          evaluation_path_(std::pmr::polymorphic_allocator<path_token>(&resource)),
          scope_(std::pmr::polymorphic_allocator<ir::resource_id>(&resource)),
          marks_(std::pmr::polymorphic_allocator<evaluated_mark>(&resource)),
          names_(std::pmr::polymorphic_allocator<std::string_view>(&resource)),
          name_kinds_(std::pmr::polymorphic_allocator<std::uint8_t>(&resource)),
          indices_(std::pmr::polymorphic_allocator<std::size_t>(&resource)),
          documents_(resource),
          budget_(options_.work_budget != 0 ? std::min(options_.work_budget, most_work_budget)
                                            : default_work),
          instance_location_(&resource),
          keyword_location_(&resource),
          absolute_location_(&resource),
          pointer_(&resource) {}

    /** Not copyable: its stacks and its sink belong to one run. */
    machine(const machine&) = delete;
    /** Not copyable: its stacks and its sink belong to one run. */
    machine& operator=(const machine&) = delete;
    /** Not movable: the name it gives a child is its own member. */
    machine(machine&&) = delete;
    /** Not movable: the name it gives a child is its own member. */
    machine& operator=(machine&&) = delete;

    /** Gives back what its stacks took past their inline buffers. */
    ~machine() = default;

    /**
     Runs the plan over `instance`, from the root's block.

     @param instance The instance; it must outlive the run, and the records the sink keeps.
     @return Whether the instance is valid.
     @throws std::bad_alloc When the resource throws it; without exceptions, the program ends.
    */
    bool run(const boost::json::value& instance) {
        root_ = &instance;
        push_frame(plan_.root_block, instance, 0, 0, 0);
        std::optional<bool> returned;
        while (!frames_.empty()) {
            ++steps_;
            if (spent()) {
                return false;
            }
            const std::size_t top = frames_.size() - 1;
            const block& b = blocks_[frames_[top].block];
            if (frames_[top].pc == b.first + b.count) {
                if (top == 0) {
                    report_limit();
                }
                returned = pop_frame();
                continue;
            }
            if (pending_) {  // a child past the depth limit, delivered as failed
                returned = std::exchange(pending_, std::nullopt);
            }
            const instruction& in = plan_.code[frames_[top].pc];
            switch (step(top, in, std::exchange(returned, std::nullopt))) {
                case next::advance: ++frames_[top].pc; break;
                case next::wait: break;  // a child was pushed, or one past the limit is pending
                case next::stop: frames_[top].pc = b.first + b.count; break;  // P6
                case next::fault: return false;
            }
            if (number_fault_.value != nullptr) {
                place_fault();
                return false;
            }
            if constexpr (!Sink::records) {
                if (limited_) {
                    return false;
                }
            }
        }
        return returned.value_or(false);
    }

    /**
     Tells the sink, which holds nothing, of the root alone: the outcome of a run out of work, in
     place of what that run recorded.

     @param instance The instance.
     @param valid The verdict: when it is not, the root has the one error of the budget.
    */
    void conclude(const boost::json::value& instance, bool valid) {
        root_ = &instance;
        push_frame(plan_.root_block, instance, 0, 0, 0);
        if (!valid) {
            weigh();
            frames_[0].valid = false;
            limit_at(0, nullptr, error_kind::work_limit, instance, {.value = budget_});
        }
        (void)pop_frame();
    }

    /**
     How many steps the run took (work.hpp).

     @return The steps.
    */
    [[nodiscard]] std::uint64_t steps() const noexcept { return steps_; }

    /**
     Whether the run reached a limit: the instance's depth, the steps of a pattern's search, a text
     that no pattern can search, or its own steps.

     @return Whether it did, in any branch.
    */
    [[nodiscard]] bool limited() const noexcept { return limited_; }

    /**
     Whether the run ended at its budget, wherever it was.

     @return Whether it did.
    */
    [[nodiscard]] bool out_of_work() const noexcept { return out_of_work_; }

    /**
     Whether the sink still holds a limit's error.

     @return Whether one was recorded and not discarded with its branch.
    */
    [[nodiscard]] bool limit_kept() const noexcept { return kept_limits_ != 0; }

    /** The number that an assertion needed and the traits cannot represent, if any. */
    [[nodiscard]] number_fault unsupported_number() const noexcept { return number_fault_; }

    /**
     The error a user keyword answered in place of a verdict, which ended the run.

     @return Nothing, or the keyword's own code, `where` its location, a pointer in the root's
     resource and after its resource's URI and a `#` in another, and `what` its name.
     @throws std::bad_alloc When the resource throws it; without exceptions, the program ends.
    */
    [[nodiscard]] std::optional<diagnostic> user_error() {
        if (!user_fault_) {
            return std::nullopt;
        }
        const keyword_location& at = plan_.locations[user_fault_->location];
        const std::string_view name = document_.string(keyword_of(user_fault_->location)->name);
        pointer_.clear();
        document_.write_pointer(document_.at(at.node).pointer, pointer_);
        append_token(pointer_, name);
        if (document_.at(at.node).resource != ir::resource_id{0}) {
            make_absolute(pointer_, resource_uri(at.node));
        }
        return make_diagnostic(user_fault_->code, pointer_, name);
    }

    /**
     Takes the documents that the sink's errors point into, which must outlive them.

     @param into A stack of the machine's resource, whose own documents are freed.
    */
    void take_documents(document_stack& into) noexcept {
        into.clear();
        into.swap(documents_);
    }

private:
    using document_type = ir::basic_document<Traits>;
    using regex_policy = Traits::regex_policy;

    /** What the run does after a step. */
    enum class next : std::uint8_t {
        /** The instruction is done: run the next. */
        advance,
        /** It pushed a child, or one is past the depth limit: run the top frame again. */
        wait,
        /** The block is decided: return from it. */
        stop,
        /** A user keyword erred: the run is over, without a verdict. */
        fault,
    };

    /** What a user keyword answered in place of a verdict. */
    struct user_fault {
        /** Its error. */
        boost::system::error_code code;
        /** The keyword's location, in the plan's `locations`. */
        std::uint32_t location = no_location;
    };

    /** Which keyword of a fused loop a child or a name belongs to. */
    enum target_kind : std::uint8_t {
        named = 0,
        patterned = 1,
        additional = 2,
    };

    /** The bit of a name's kind that says its member passed, kept for the keyword's annotation. */
    static constexpr std::uint8_t evaluated_bit = 4;

    /** The marked members or items that count as a step. */
    static constexpr std::size_t marks_a_step = 16;

    /** The tokens of a node's two paths that count as a step, where the sink writes them. */
    static constexpr std::size_t path_unit = 4;

    /**
     Whether the sink takes the error of an alternative in place of one it holds of another before
     it, when it is about a deeper part of the instance (@ref takes_place).
    */
    static constexpr bool prefers_deeper = requires(Sink& s) { s.make_room(); };

    /** The frames that count as a step, looked through. */
    static constexpr std::size_t frames_a_step = 16;

    /** The resources of the dynamic scope that count as a step, looked through. */
    static constexpr std::size_t scope_unit = 16;

    /** The bits of one word of the set of what is evaluated, built on `indices_`. */
    static constexpr std::size_t word_bits = std::numeric_limits<std::size_t>::digits;

    /**
     An evaluated range or the mask of matches of a `contains` on up to 64 items.

     Tip: it names no instance, since a frame that runs on a member or an item takes its marks back
     as it ends: every mark above a frame's start is on that frame's instance.
    */
    struct evaluated_mark {
        /** The tag for a mask. A range never starts at this index. */
        static constexpr std::size_t mask_tag = std::numeric_limits<std::size_t>::max();

        /** The first member's or item's index, or @ref mask_tag. */
        std::size_t from = 0;
        /** The exclusive end of a range, or the bits of a `contains` mask. */
        std::uint64_t end_or_mask = 0;

        /** Whether this mark is a mask. */
        [[nodiscard]] bool is_mask() const noexcept { return from == mask_tag; }
    };

    /** A block being run, and the state of the instruction it waits in. */
    struct frame {
        /** The block. */
        std::uint32_t block = 0;
        /** The instruction it runs. */
        std::uint32_t pc = 0;
        /** The instance it runs on. */
        const boost::json::value* instance = nullptr;
        /** The instance's nesting: 0 for the root. */
        std::uint32_t depth = 0;
        /** The instance path's size before this frame's token. */
        std::uint32_t instance_path_size = 0;
        /** The evaluation path's size before this frame's tokens. */
        std::uint32_t evaluation_path_size = 0;
        /** The marks' size when it began: a loop over what is unevaluated reads the marks above. */
        std::size_t marks = 0;
        /** Whether the block holds so far. */
        bool valid = true;
        /** Whether it entered its resource into the dynamic scope, which its end leaves. */
        bool scoped = false;
        /** Whether it runs on a name `propertyNames` reads, or in a document inside one. */
        bool in_name = false;
        /** With @ref prefers_deeper, whether its errors may be discarded, or the parent's are. */
        bool tried = false;
        /** Whether the next child's are, set just before it is pushed. */
        bool tries = false;
        /** The step its content failed at, for the annotations of its content keywords. */
        content_step failed_content = content_holds;
        /** The waiting instruction's next child: a member, an item, an alternative. */
        std::uint64_t cursor = 0;
        /** Its count: passing alternatives, matches, failures, or a target's position. */
        std::uint64_t count = 0;
        /** A loop's second count, target kind, `contains` mask or mark checkpoint. */
        std::uint64_t second = 0;
        /**
         Its index among the `anyOf` and `oneOf` evaluations of the run; for `loop_properties`, how
         many of the names it asks for it met.
        */
        std::uint64_t applicator = 0;
        /** Whether its failed alternatives count (P4). */
        bool keep_failed = false;
        /** Whether a target matched the current member. */
        bool matched = false;
        /** The sink's mark before the child that may be discarded. */
        Sink::mark mark{};
        /** The limits' errors the sink held at that mark. */
        std::uint64_t mark_limits = 0;
        /** Where its names begin on `names_`. */
        std::uint32_t names = 0;
        /** Where its names' keywords begin on `name_kinds_`. */
        std::uint32_t kinds = 0;
        /** Where its indices begin on `indices_`. */
        std::uint32_t indices = 0;
    };

    /** The first limit the run reached: its error, recorded again at the root. */
    struct limit_error {
        /** `depth_limit`, `pattern_limit`, `invalid_utf8` or `work_limit`. */
        error_kind kind = error_kind::depth_limit;
        /** The keyword that reached it, or null. */
        const ir::keyword* keyword = nullptr;
        /** The instance it failed on. */
        const boost::json::value* received = nullptr;
        /** That instance's location. */
        std::pmr::string instance_location;
        /** The keyword's evaluation path. */
        std::pmr::string keyword_location;
        /** The keyword's absolute location. */
        std::pmr::string absolute_location;
        /** What the error has to say: the depth limit. */
        error_details details{};
    };

    /** A child to push: its block, its instance, and the tokens it adds to the two paths. */
    struct child_step {
        /** The block. */
        std::uint32_t block = 0;
        /** The instance it runs on. */
        const boost::json::value* instance = nullptr;
        /** The keyword that applies it, for its evaluation path and a depth error. */
        const ir::keyword* source = nullptr;
        /** A second evaluation token: an index, a name or a pattern. */
        std::optional<path_token> member{};
        /** The instance's token, when the child descends into an item, a member or a name. */
        std::optional<path_token> at{};
        /** Whether it descends into the document a string holds, which has no token. */
        bool into_document = false;
    };

    // ---- the work

    /** Counts `n` steps more, which the next look at the budget sees. */
    void work(std::uint64_t n) noexcept { steps_ += n; }

    /**
     Counts the steps that a function of the program's says it takes; none once the budget is spent,
     since the run ends, and several may be asked before it does.
    */
    void work_said(std::uint64_t n) noexcept {
        if (steps_ <= budget_) {
            work(std::min(n, most_said_work));
        }
    }

    /** Counts a name looked for among an object's members, or a member's among a schema's names. */
    void work_of_name(std::string_view name) noexcept { work(1 + text_work(name.size())); }

    /** Counts what a comparison or a hash reads, as it reads it (reads.hpp). */
    struct counted_reads {
        /** The run that counts it. */
        machine* run;

        /** A value, and the text of a string. */
        void value(const boost::json::value& v) const noexcept {
            const auto* const text = v.if_string();
            run->work(1 + (text == nullptr ? 0 : text_work(text->size())));
        }

        /** A name looked for or hashed: its value counts apart, when it is read. */
        void name(std::string_view name) const noexcept { run->work_of_name(name); }

        /** Items kept, each of which counts again when it is read. */
        void items(std::size_t n) const noexcept { run->work(n / items_a_step); }
    };

    /** Whether the run is out of work: it ends as soon as the step that asked returns. */
    [[nodiscard]] bool spent() {
        if (steps_ <= budget_) [[likely]] {
            return false;
        }
        return ends_here();
    }

    /** Adds the instance's weight, once, to a budget that the options do not name. */
    void weigh() {
        if (options_.work_budget == 0 && !weighed_) {
            weighed_ = true;
            budget_ += work_per_value * weight_of(*root_, *resource_);
        }
    }

    /**
     Past the budget, which grows only now by the instance's weight, since most never get here.
     Never inlined: it is not in the way of the loops that ask @ref spent.
    */
    BOOST_NOINLINE bool ends_here() {
        weigh();
        out_of_work_ = steps_ > budget_;
        limited_ = limited_ || out_of_work_;
        return out_of_work_;
    }

    // ---- the run's dispatch

    next step(std::size_t top, const instruction& in, std::optional<bool> child) {
        switch (in.op) {
            case opcode::ret: return next::advance;
            case opcode::type_guard: return step_guard(top, in);
            case opcode::all_of: return step_all_of(top, in, child);
            case opcode::any_of:
            case opcode::one_of: return step_alternatives(top, in, child);
            case opcode::not_: return step_not(top, in, child);
            case opcode::jump: return step_jump(top, in, in.a, child);
            case opcode::dynamic_jump:
                return step_jump(top, in, child ? in.b : dynamic_block(in), child);
            case opcode::if_then_else: return step_if(top, in, child);
            case opcode::loop_properties:
            case opcode::loop_property_names:
            case opcode::loop_dependent_schemas:
            case opcode::loop_items:
            case opcode::loop_contains:
            case opcode::loop_unevaluated_properties:
            case opcode::loop_unevaluated_items: return step_loop(top, in, child);
            case opcode::annotate: return step_annotate(top, in);
            case opcode::call_user: return step_user(top, in);
            case opcode::assert_content: return step_content(top, in, child);
            case opcode::assert_type_and_guard: return step_type_and_guard(top, in);
            default: return step_assertion(top, in);
        }
    }

    /** `type_guard`: skips the guarded instructions when the instance is not of the type. */
    next step_guard(std::size_t top, const instruction& in) {
        if (!has_type(*frames_[top].instance, in.small)) {
            frames_[top].pc += in.a;
        }
        return next::advance;
    }

    /** `assert_type_and_guard`: the type, then the guard of the instructions after it. */
    next step_type_and_guard(std::size_t top, const instruction& in) {
        const next n = step_assertion(top, in);
        if (n == next::advance &&
            !has_type(*frames_[top].instance, static_cast<std::uint16_t>(in.b))) {
            frames_[top].pc += in.a;
        }
        return n;
    }

    static bool has_type(const boost::json::value& v, std::uint16_t type) noexcept {
        switch (type) {
            case ir::type_set::object: return v.is_object();
            case ir::type_set::array: return v.is_array();
            case ir::type_set::string: return v.is_string();
            case ir::type_set::number: return v.is_number();
            default: return false;
        }
    }

    // ---- the assertions

    next step_assertion(std::size_t top, const instruction& in) {
        const boost::json::value& v = *frames_[top].instance;
        const std::optional<error_kind> failed = assertion_fails(in, v);
        if (number_fault_.value != nullptr) {
            number_fault_.keyword = document_.string(keyword_of(in.location)->name);
            return next::stop;
        }
        if (!failed) {
            if constexpr (requires {
                              sink_.wants_keyword_results();
                              sink_.pass(keyword_location_, absolute_location_, instance_location_);
                          }) {
                if (in.op != opcode::assert_format || !annotates(top)) {
                    pass_at(top, keyword_of(in.location));  // else its annotation says it holds
                }
            }
            return next::advance;
        }
        if (*failed == error_kind::pattern_limit || *failed == error_kind::invalid_utf8) {
            frames_[top].valid = false;
            limit_at(top, keyword_of(in.location), *failed, v, {});
            return stops(top) ? next::stop : next::advance;
        }
        if constexpr (Sink::records) {
            const std::size_t names = names_.size();
            const std::size_t indices = indices_.size();
            const error_details details = details_of(in, v);
            fail_at(top, keyword_of(in.location), *failed, v, details);
            names_.resize(names);
            indices_.resize(indices);
            return next::advance;
        } else {
            frames_[top].valid = false;
            return next::stop;
        }
    }

    /**
     A user keyword: asked once for a value of its types, and past any other. Its own error ends the
     run; and one that passes annotates at once when it does, as the loops do, since asking it again
     at the block's end could answer otherwise.
    */
    next step_user(std::size_t top, const instruction& in) {
        const boost::json::value& v = *frames_[top].instance;
        const bool applies = holds_type(in, v);
        const ir::keyword& k = *keyword_of(in.location);
        if (number_fault_.value != nullptr) {
            number_fault_.keyword = document_.string(k.name);
            return next::stop;
        }
        if (!applies) {
            return next::advance;
        }
        const boost::json::value& value = document_.value(k.source);
        const user_call call{.value = value, .instance = v};
        const user_check<Traits>& user = plan_.user_checks[in.a];
        if (user.work) {
            work_said((*user.work)(call));
            if (spent()) {
                return next::advance;  // the run ends, and with it a call of any length
            }
        }
        const auto holds = user.validate(call);
        if (!holds) {
            user_fault_.emplace(user_fault{.code = holds.error(), .location = in.location});
            return next::fault;
        }
        if (!*holds) {
            fail_at(top, &k, error_kind::user, v, {});
            return stops(top) ? next::stop : next::advance;
        }
        if ((in.flags & second_flag_bit) != 0 && annotates(top)) {
            annotate_at(top, k, value);
        } else if constexpr (requires { sink_.wants_keyword_results(); }) {
            pass_at(top, &k);
        }
        return next::advance;
    }

    /** Records a passing keyword when the sink needs its result for verbose output. */
    void pass_at(std::size_t top, const ir::keyword* k) {
        if (k != nullptr && sink_.wants_keyword_results()) {
            spell_location(top, k);
            sink_.pass(keyword_location_, absolute_location_, instance_location_);
        }
    }

    /** Nothing when `v` passes the assertion `in`, else the kind of its error. */
    std::optional<error_kind> assertion_fails(const instruction& in, const boost::json::value& v) {
        switch (in.op) {
            case opcode::fail: return error_kind::false_schema;
            case opcode::assert_type:
            case opcode::assert_type_and_guard:
                return holds_type(in, v) ? std::nullopt : std::optional(error_kind::type);
            case opcode::assert_const:
                return values_equal(v, document_.value(ir::value_id{in.a}))
                           ? std::nullopt
                           : std::optional(error_kind::const_value);
            case opcode::assert_enum:
                return in_enum(in.a, in.b, v) ? std::nullopt
                                              : std::optional(error_kind::enum_value);
            case opcode::assert_enum_hash:
                return in_hashed_enum(in, v) ? std::nullopt : std::optional(error_kind::enum_value);
            case opcode::assert_multiple_of:
            case opcode::assert_maximum:
            case opcode::assert_exclusive_maximum:
            case opcode::assert_minimum:
            case opcode::assert_exclusive_minimum: return number_fails(in, v);
            case opcode::assert_length: {
                work(text_work(v.get_string().size()));
                const std::uint64_t n = code_points(v.get_string());
                return count_fails(in, n, error_kind::max_length, error_kind::min_length);
            }
            case opcode::assert_pattern: return pattern_fails(in, v);
            case opcode::assert_format:
                return is_of_format(in.a, v.get_string()) ? std::nullopt
                                                          : std::optional(error_kind::format);
            case opcode::assert_item_count:
                return count_fails(in, v.get_array().size(), error_kind::max_items,
                                   error_kind::min_items);
            case opcode::assert_unique:
                return unique_pair(v.get_array()) ? std::optional(error_kind::unique_items)
                                                  : std::nullopt;
            case opcode::assert_property_count:
                return count_fails(in, v.get_object().size(), error_kind::max_properties,
                                   error_kind::min_properties);
            case opcode::assert_required:
                return missing_required(in, v.get_object(), false)
                           ? std::optional(error_kind::required)
                           : std::nullopt;
            case opcode::assert_dependent_required:
                return missing_dependencies(in, v.get_object(), false)
                           ? std::optional(error_kind::dependent_required)
                           : std::nullopt;
            default: return std::nullopt;
        }
    }

    bool holds_type(const instruction& in, const boost::json::value& v) noexcept {
        const ir::type_set set{.bits = static_cast<std::uint8_t>(in.small)};
        switch (v.kind()) {
            case boost::json::kind::null: return set.contains(ir::type_set::null);
            case boost::json::kind::bool_: return set.contains(ir::type_set::boolean);
            case boost::json::kind::object: return set.contains(ir::type_set::object);
            case boost::json::kind::array: return set.contains(ir::type_set::array);
            case boost::json::kind::string: return set.contains(ir::type_set::string);
            default:
                return set.contains(ir::type_set::number) ||
                       (set.contains(ir::type_set::integer) &&
                        holds_integer(v, (in.flags & flag_bit) != 0));
        }
    }

    /**
     Whether a number is integral, or for draft 4, which is not `integer_by_value`, written as an
     integer: its text says so whatever number the traits hold.
    */
    bool holds_integer(const boost::json::value& v, bool integer_by_value) noexcept {
        if (instance_numbers_ != nullptr) {
            if (const auto* exact = instance_numbers_->find(v)) {
                if (!integer_by_value) {
                    return exact->integer_literal;
                }
                if (!exact->decimal) {
                    number_fault_ = {.value = &v, .source = exact};
                    return false;
                }
                return normalize(*exact->decimal).exponent >= 0;
            }
        }
        if (is_non_finite(v)) {  // which number it was, or how it was written, nothing says
            number_fault_ = {.value = &v, .source = nullptr};
            return false;
        }
        return is_integer_value(v, integer_by_value);
    }

    /** The exact number of `v`, of a parsed instance or operand, or null when `v` holds it. */
    [[nodiscard]] const exact_value* exact_of(const boost::json::value& v) const noexcept {
        const auto* exact = instance_numbers_ == nullptr ? nullptr : instance_numbers_->find(v);
        return exact == nullptr && schema_numbers_ != nullptr ? schema_numbers_->find(v) : exact;
    }

    /** Whether `v` is an infinity, as Boost.JSON reads a number past every double, or a NaN. */
    static bool is_non_finite(const boost::json::value& v) noexcept {
        const auto* const d = v.if_double();
        return d != nullptr && !std::isfinite(*d);
    }

    /** As @ref number_of, but one that says no number it can only sets `unsupported`. */
    std::optional<decomposed> decimal_of(const boost::json::value& v,
                                         bool& unsupported) const noexcept {
        const exact_value* const exact = exact_of(v);
        if (exact == nullptr) {
            unsupported = unsupported || is_non_finite(v);
            return decompose_value(v);
        }
        unsupported = unsupported || !exact->decimal;
        return exact->decimal;
    }

    /**
     Decomposes a number, using the exact value of a parsed instance or operand when present.

     An infinity or a NaN `of_instance` is a fault as one the traits cannot represent is. A
     schema's is only a number that no finite one equals.
    */
    std::optional<decomposed> number_of(const boost::json::value& v, bool of_instance) noexcept {
        const exact_value* const exact = exact_of(v);
        if (exact == nullptr) {
            const std::optional<decomposed> finite = decompose_value(v);
            if (!finite && of_instance && number_fault_.value == nullptr) {
                number_fault_ = {.value = &v, .source = nullptr};
            }
            return finite;
        }
        if (!exact->decimal && number_fault_.value == nullptr) {
            number_fault_ = {.value = &v, .source = exact};
        }
        return exact->decimal;
    }

    /** Whether some number of the instance or of the schema is not the one its value holds. */
    [[nodiscard]] bool has_exact_numbers() const noexcept {
        return instance_numbers_ != nullptr || schema_numbers_ != nullptr;
    }

    /**
     The value a fault is placed at: a number in a content has no place in the instance, and its
     string has, which the first content that a frame waits for is of.
    */
    void place_fault() noexcept {
        for (std::size_t i = 0; i + 1 < frames_.size(); ++i) {
            if (plan_.code[frames_[i].pc].op == opcode::assert_content) {
                number_fault_.value = frames_[i].instance;
                return;
            }
        }
    }

    /**
     Compares values recursively in the JSON data model, with an iterative walk: `a` of the
     instance, and `b` too when `both_of_instance`, else of the schema.
    */
    bool values_equal(const boost::json::value& a, const boost::json::value& b,
                      bool both_of_instance = false) {
        return equal(
            a, b, *resource_,
            [this, both_of_instance](const boost::json::value& left,
                                     const boost::json::value& right) -> std::optional<bool> {
                if (!left.is_number() || !right.is_number()) {
                    return left.is_number() != right.is_number() ? std::optional(false)
                                                                 : std::nullopt;
                }
                const auto l = number_of(left, true);
                const auto r = number_of(right, both_of_instance);
                if (number_fault_.value != nullptr) {
                    return false;
                }
                if (l || r) {
                    return l && r && compare(*l, *r) == 0;
                }
                return std::nullopt;
            },
            counted_reads{this});
    }

    /** Whether `v` is one of the `count` values whose ids begin at `first` in the operands. */
    bool in_enum(std::uint32_t first, std::uint32_t count, const boost::json::value& v) {
        return std::ranges::any_of(operands(first, count), [&](std::uint32_t id) {
            return values_equal(v, document_.value(ir::value_id{id})) ||
                   number_fault_.value != nullptr;
        });
    }

    /**
     As @ref in_enum, by the hash of `v`. The hashes are of the numbers the values hold, so where a
     meta-schema check compares exact ones each value is compared instead, and so it is where `v`
     holds an infinity or a NaN: only a comparison says whether its number is needed.
    */
    bool in_hashed_enum(const instruction& in, const boost::json::value& v) {
        const auto table = std::span<const std::uint32_t>(plan_.operands).subspan(in.a);
        if (has_exact_numbers()) {
            return in_enum(table[0], in.b, v);
        }
        bool unsupported = false;
        const bool found = in_enum_table(
            table, v,
            [&](std::uint32_t id) {
                return !unsupported && values_equal(v, document_.value(ir::value_id{id}));
            },
            *resource_, [&](const boost::json::value& n) { return decimal_of(n, unsupported); },
            counted_reads{this});
        return unsupported ? in_enum(table[0], in.b, v) : found;
    }

    /**
     `multipleOf` and the four bounds, exactly. A number with no decomposition is the run's fault.
    */
    std::optional<error_kind> number_fails(const instruction& in, const boost::json::value& v) {
        const error_kind kind = number_kind(in.op);
        const std::optional<decomposed> x = number_of(v, true);
        if (!x) {
            return kind;
        }
        const decomposed bound = decompose(document_.number(ir::number_id{in.a}));
        if (in.op == opcode::assert_multiple_of) {
            return is_multiple_of(*x, bound) ? std::nullopt : std::optional(kind);
        }
        const std::strong_ordering order = compare(*x, bound);
        bool holds = false;
        switch (in.op) {
            case opcode::assert_maximum: holds = order <= 0; break;
            case opcode::assert_exclusive_maximum: holds = order < 0; break;
            case opcode::assert_minimum: holds = order >= 0; break;
            default: holds = order > 0; break;
        }
        return holds ? std::nullopt : std::optional(kind);
    }

    static error_kind number_kind(opcode op) noexcept {
        switch (op) {
            case opcode::assert_multiple_of: return error_kind::multiple_of;
            case opcode::assert_maximum: return error_kind::maximum;
            case opcode::assert_exclusive_maximum: return error_kind::exclusive_maximum;
            case opcode::assert_minimum: return error_kind::minimum;
            default: return error_kind::exclusive_minimum;
        }
    }

    /** The count of a size limit, its two words. */
    static std::uint64_t count_of(const instruction& in) noexcept {
        return std::uint64_t{in.a} | (std::uint64_t{in.b} << 32U);
    }

    static std::optional<error_kind> count_fails(const instruction& in, std::uint64_t n,
                                                 error_kind maximum, error_kind minimum) noexcept {
        if ((in.flags & flag_bit) != 0) {
            return n <= count_of(in) ? std::nullopt : std::optional(maximum);
        }
        return n >= count_of(in) ? std::nullopt : std::optional(minimum);
    }

    /**
     Whether a pattern may search `text`: a policy is given UTF-8 alone, and what decodes it may
     read past the end of a text cut inside a sequence. Every search asks first; the text of a value
     that a program built, or that a parser told to allow it read, may be any bytes.
    */
    bool searchable(std::string_view text) noexcept {
        work(text.size() / checked_text_unit);
        return is_valid_utf8(text);
    }

    /** Searches `text`, once @ref searchable, for the plan's regex `index`. */
    match_result search(std::uint32_t index, std::string_view text) {
        std::uint64_t taken = 0;
        const match_result found =
            counted_search<regex_policy>(plan_.regexes[index], text, allocator_, taken);
        work_said(taken / regex_steps_per_step);
        return found;
    }

    /** `pattern`: a search; its limit is an error of its own, and so is a text it cannot search. */
    std::optional<error_kind> pattern_fails(const instruction& in, const boost::json::value& v) {
        const std::string_view text = v.get_string();
        if (!searchable(text)) {
            return error_kind::invalid_utf8;
        }
        switch (search(in.a, text)) {
            case match_result::found: return std::nullopt;
            case match_result::not_found: return error_kind::pattern;
            case match_result::limit: return error_kind::pattern_limit;
        }
        return error_kind::pattern;
    }

    /** Whether `s` passes the plan's format check `index`, in the validation's resource. */
    bool is_of_format(std::uint32_t index, std::string_view s) {
        const format_check& f = plan_.formats[index];
        work_said(f.work ? (*f.work)(s) : 1 + (s.size() / checked_text_unit));
        if (spent()) {
            return true;  // the run ends, and with it a check of any length
        }
        return f.check_in ? (*f.check_in)(s, *resource_) : f.check(s);
    }

    /**
     The first two equal items, by JSON equality, or nothing, also when the run is out of work or
     needs a number that the traits cannot represent, or that is not finite. Where one of those is,
     no hash is taken: only a comparison says whether the number is needed.
    */
    std::optional<item_pair> unique_pair(const boost::json::array& a) {
        const auto hash_of = [this](const boost::json::value& v) -> std::optional<std::uint64_t> {
            bool unsupported = false;
            const auto hashed = hash(
                v, *resource_, std::numeric_limits<std::size_t>::max(),
                [&](const boost::json::value& n) { return decimal_of(n, unsupported); },
                counted_reads{this});
            work(unique_item_work);
            return unsupported ? std::nullopt : std::optional(hashed->bits);
        };
        return first_equal_items(
            a, *resource_,
            [this](const boost::json::value& x, const boost::json::value& y) {
                return values_equal(x, y, true);
            },
            hash_of, [this] { return number_fault_.value != nullptr || spent(); });
    }

    /** Whether a name `required` lists is missing; with `keep`, each is pushed on `names_`. */
    bool missing_required(const instruction& in, const boost::json::object& o, bool keep) {
        bool missing = false;
        for (const std::uint32_t id : operands(in.a, in.b)) {
            const std::string_view name = document_.string(ir::string_id{id});
            work_of_name(name);
            if (!o.contains(name)) {
                missing = true;
                if (!keep) {
                    return true;
                }
                names_.push_back(name);
            }
        }
        return missing;
    }

    /** Whether a name `dependentRequired` requires is missing; with `keep`, as above. */
    bool missing_dependencies(const instruction& in, const boost::json::object& o, bool keep) {
        bool missing = false;
        for (const ir::dependency& d : document_.dependencies({.first = in.a, .count = in.b})) {
            work_of_name(document_.string(d.name));
            if (!o.contains(document_.string(d.name))) {
                continue;
            }
            for (const ir::string_id id : document_.strings(d.strings)) {
                const std::string_view name = document_.string(id);
                work_of_name(name);
                if (!o.contains(name)) {
                    missing = true;
                    if (!keep) {
                        return true;
                    }
                    names_.push_back(name);
                }
            }
        }
        return missing;
    }

    /** What a failed assertion has to say, its names and indices pushed on the stacks. */
    error_details details_of(const instruction& in, const boost::json::value& v) {
        switch (in.op) {
            case opcode::assert_length:
                return {.value = std::uint64_t{code_points(v.get_string())}};
            case opcode::assert_item_count: return {.value = std::uint64_t{v.get_array().size()}};
            case opcode::assert_property_count:
                return {.value = std::uint64_t{v.get_object().size()}};
            case opcode::assert_unique: {
                const auto pair = unique_pair(v.get_array());
                if (!pair) {
                    return {};
                }
                const std::size_t first = indices_.size();
                indices_.push_back(pair->first);
                indices_.push_back(pair->second);
                return {.value = std::span<const std::size_t>(indices_.data() + first, 2)};
            }
            case opcode::assert_required:
            case opcode::assert_dependent_required: {
                const std::size_t first = names_.size();
                if (in.op == opcode::assert_required) {
                    (void)missing_required(in, v.get_object(), true);
                } else {
                    (void)missing_dependencies(in, v.get_object(), true);
                }
                return names_since(first);
            }
            default: return {};
        }
    }

    // ---- the content of a string

    /**
     `contentEncoding`, `contentMediaType` and `contentSchema`: the string decoded, what it holds
     read as JSON, and the schema's block run on that document. A failure is at the keyword of the
     step that found it, and leaves the next steps undone.
    */
    next step_content(std::size_t top, const instruction& in, std::optional<bool> child) {
        if (child) {
            documents_.close(pointing_errors());
            restore_name(top);
            return finish(top, *child ? next::advance : content_fails(top, content_conforms));
        }
        const std::string_view text = frames_[top].instance->get_string();
        work(1 + (text.size() / checked_text_unit));
        if ((in.flags & flag_bit) == 0) {
            return read_document(top, in, text);
        }
        if ((in.flags & second_flag_bit) == 0) {  // nothing reads the bytes
            if (!is_base64(text)) {
                return content_fails(top, content_decodes);
            }
            content_passes(top, ir::keyword_kind::content_encoding);
            return next::advance;
        }
        const std::optional<std::pmr::string> bytes = base64_decode(text, *resource_);
        if (!bytes) {
            return content_fails(top, content_decodes);
        }
        content_passes(top, ir::keyword_kind::content_encoding);
        return read_document(top, in, *bytes);
    }

    /** Reads `text` as JSON, then runs on the document the block of `contentSchema`, if any. */
    next read_document(std::size_t top, const instruction& in, std::string_view text) {
        if (in.a == no_block) {
            decoded_document unused(*resource_);
            if (const auto failed =
                    read_json(text, options_.max_content_depth, *resource_, unused.value)) {
                return document_fails(top, failed);
            }
            content_passes(top, ir::keyword_kind::content_media_type);
            return next::advance;
        }
        boost::json::value& document = documents_.open(pointing_errors());
        if (const auto failed = read_json(text, options_.max_content_depth, *resource_, document)) {
            documents_.close(pointing_errors());
            return document_fails(top, failed);
        }
        content_passes(top, ir::keyword_kind::content_media_type);
        start(top);
        return push_child(top, {
                                   .block = in.a,
                                   .instance = &document,
                                   .source = keyword_of(top, ir::keyword_kind::content_schema),
                                   .member = std::nullopt,
                                   .at = std::nullopt,
                                   .into_document = true,
                               });
    }

    /** How many errors the sink holds that point to the value they are about. */
    [[nodiscard]] std::size_t pointing_errors() const noexcept {
        if constexpr (Sink::records) {
            return sink_.pointing_errors();
        } else {
            return 0;
        }
    }

    /**
     The content is not JSON, or it nests too deep for the parser: then nothing here can say
     whether it is, and it is a limit's error, as any other's.
    */
    next document_fails(std::size_t top, boost::system::error_code failed) {
        if (failed != boost::json::error::too_deep) {
            return content_fails(top, content_parses);
        }
        frames_[top].valid = false;
        frames_[top].failed_content = content_parses;
        limit_at(top, keyword_of(top, ir::keyword_kind::content_media_type),
                 error_kind::depth_limit, *frames_[top].instance,
                 {.value = std::uint64_t{options_.max_content_depth}});
        return stops(top) ? next::stop : next::advance;
    }

    /** The content fails at the keyword of `step`. */
    next content_fails(std::size_t top, content_step step) {
        ir::keyword_kind kind = ir::keyword_kind::content_schema;
        if (step != content_conforms) {
            kind = step == content_decodes ? ir::keyword_kind::content_encoding
                                           : ir::keyword_kind::content_media_type;
        }
        frames_[top].failed_content = step;
        fail_at(top, keyword_of(top, kind), error_kind::content, {});
        return stops(top) ? next::stop : next::advance;
    }

    /** The content keyword `kind` holds: said here only where its annotation will not say it. */
    void content_passes(std::size_t top, ir::keyword_kind kind) {
        if constexpr (requires { sink_.wants_keyword_results(); }) {
            if (!annotates(top)) {
                pass_at(top, keyword_of(top, kind));
            }
        }
    }

    // ---- the logical applicators

    /** `allOf`: each subschema in turn; without records, it stops at the first that fails. */
    next step_all_of(std::size_t top, const instruction& in, std::optional<bool> child) {
        const std::span<const std::uint32_t> children = operands(in.a, in.b);
        if (!child) {
            start(top);
        } else if (!*child) {
            ++frames_[top].count;
            frames_[top].valid = false;
            if (stops(top)) {
                return finish(top, next::stop);
            }
        }
        if (frames_[top].cursor == children.size()) {
            if (frames_[top].count != 0) {
                fail_at(top, keyword_of(in.location), error_kind::all_of, {});
            }
            return finish(top, next::advance);
        }
        const auto i = static_cast<std::uint32_t>(frames_[top].cursor++);
        return push_child(top, {
                                   .block = children[i],
                                   .instance = frames_[top].instance,
                                   .source = keyword_of(in.location),
                                   .member = path_token{.name = {}, .index = i, .is_index = true},
                                   .at = std::nullopt,
                               });
    }

    /**
     `anyOf` and `oneOf`: each alternative in turn, a failed one's records discarded unless the
     applicator's failed alternatives count (P4); without records, `anyOf` stops at its first
     passing alternative, unless the compiler marked it exhaustive, and `oneOf` at its second.
    */
    next step_alternatives(std::size_t top, const instruction& in, std::optional<bool> child) {
        frame& f = frames_[top];
        const std::span<const std::uint32_t> children = operands(in.a, in.b);
        if (!child) {
            start(top);
            f.applicator = next_applicator_++;
            f.keep_failed =
                options_.replayed != nullptr && test_bit(*options_.replayed, f.applicator);
        } else if (*child) {
            ++f.count;
            if constexpr (Sink::records) {
                indices_.push_back(static_cast<std::size_t>(f.cursor - 1));
            }
        } else {
            if constexpr (Sink::records) {
                if (!f.keep_failed) {
                    discard(top);
                }
            }
        }
        if constexpr (!Sink::records) {
            if (in.op == opcode::any_of && f.count > 0 && (in.flags & flag_bit) == 0) {
                return finish_alternatives(top, in, true);
            }
            if (in.op == opcode::one_of && f.count > 1) {
                return finish_alternatives(top, in, false);
            }
        }
        if (f.cursor == children.size()) {
            return finish_alternatives(top, in,
                                       in.op == opcode::any_of ? f.count > 0 : f.count == 1);
        }
        checkpoint(top);
        if constexpr (prefers_deeper) {
            f.second = f.cursor == 0 ? f.mark.at : f.second;  // when its first alternative began
        }
        const auto i = static_cast<std::uint32_t>(f.cursor++);
        return push_child(top, {
                                   .block = children[i],
                                   .instance = f.instance,
                                   .source = keyword_of(in.location),
                                   .member = path_token{.name = {}, .index = i, .is_index = true},
                                   .at = std::nullopt,
                               });
    }

    next finish_alternatives(std::size_t top, const instruction& in, bool passed) {
        const frame& f = frames_[top];
        if (!passed && f.count == 0 && options_.noted != nullptr) {
            set_bit(*options_.noted, f.applicator);  // its failed alternatives count
        }
        if (!passed) {
            error_details details{};
            if (in.op == opcode::one_of) {
                details.value = std::span<const std::size_t>(indices_.data() + f.indices,
                                                             indices_.size() - f.indices);
            }
            fail_at(top, keyword_of(in.location),
                    in.op == opcode::any_of ? error_kind::any_of : error_kind::one_of, details);
        }
        return finish(top, stops(top) ? next::stop : next::advance);
    }

    /**
     `not`: its subschema's records are discarded whatever its verdict (P4), and its marks, since
     it evaluates nothing.
    */
    next step_not(std::size_t top, const instruction& in, std::optional<bool> child) {
        if (!child) {
            start(top);
            checkpoint(top);
            frames_[top].second = marks_.size();
            return push_child(top, {
                                       .block = in.a,
                                       .instance = frames_[top].instance,
                                       .source = keyword_of(in.location),
                                       .member = std::nullopt,
                                       .at = std::nullopt,
                                   });
        }
        discard(top);
        marks_.resize(static_cast<std::size_t>(frames_[top].second));
        if (*child) {
            fail_at(top, keyword_of(in.location), error_kind::not_schema, {});
        }
        return finish(top, stops(top) ? next::stop : next::advance);
    }

    /**
     `$ref` and `$dynamicRef`: the target's `block` on the same instance; when it fails, the
     reference fails after it, its errors kept.
    */
    next step_jump(std::size_t top, const instruction& in, std::uint32_t block,
                   std::optional<bool> child) {
        if (!child) {
            start(top);
            return push_child(top, {
                                       .block = block,
                                       .instance = frames_[top].instance,
                                       .source = keyword_of(in.location),
                                       .member = std::nullopt,
                                       .at = std::nullopt,
                                   });
        }
        if (!*child) {
            fail_at(top, keyword_of(in.location), error_kind::reference, {});
        }
        return finish(top, stops(top) ? next::stop : next::advance);
    }

    /**
     The block a `dynamic_jump` finds: in the outermost resource of the scope that has a dynamic
     anchor of its name, else where the reference first resolves.
    */
    [[nodiscard]] std::uint32_t dynamic_block(const instruction& in) noexcept {
        const auto& targets = plan_.dynamic_targets;
        work(scope_.size() / scope_unit);
        for (const ir::resource_id resource : scope_) {
            const dynamic_target wanted{.name = ir::string_id{in.a}, .resource = resource};
            const auto found = std::lower_bound(targets.begin(), targets.end(), wanted);
            if (found != targets.end() && !(wanted < *found)) {
                return found->block;
            }
        }
        return in.b;
    }

    /**
     `if`, `then` and `else`: the condition, its records discarded when it fails (P4), then the
     branch it chooses, when there is one.
    */
    next step_if(std::size_t top, const instruction& in, std::optional<bool> child) {
        frame& f = frames_[top];
        if (!child) {
            start(top);
            f.cursor = 1;
            checkpoint(top);
            return push_child(top, {
                                       .block = in.a,
                                       .instance = f.instance,
                                       .source = keyword_of(in.location),
                                       .member = std::nullopt,
                                       .at = std::nullopt,
                                   });
        }
        if (f.cursor == 1) {
            if (!*child) {
                discard(top);
            }
            const std::uint32_t branch = plan_.operands[in.b + (*child ? 0 : 1)];
            if (branch == no_block) {
                return finish(top, next::advance);
            }
            f.cursor = 2;
            return push_child(top, {
                                       .block = branch,
                                       .instance = f.instance,
                                       .source = keyword_of(top, *child ? ir::keyword_kind::then_
                                                                        : ir::keyword_kind::else_),
                                       .member = std::nullopt,
                                       .at = std::nullopt,
                                   });
        }
        if (*child) {
            return finish(top, next::advance);
        }
        fail_at(top, keyword_of(in.location), error_kind::if_then_else, {});
        return finish(top, stops(top) ? next::stop : next::advance);
    }

    // ---- the loops

    next step_loop(std::size_t top, const instruction& in, std::optional<bool> child) {
        if (!child) {
            start(top);
        }
        switch (in.op) {
            case opcode::loop_properties: return step_properties(top, in, child);
            case opcode::loop_property_names: return step_property_names(top, in, child);
            case opcode::loop_dependent_schemas: return step_dependent_schemas(top, in, child);
            case opcode::loop_items: return step_items(top, in, child);
            case opcode::loop_contains: return step_contains(top, in, child);
            case opcode::loop_unevaluated_properties:
                return step_unevaluated_properties(top, in, child);
            default: return step_unevaluated_items(top, in, child);
        }
    }

    /**
     `properties`, `patternProperties` and `additionalProperties`, one loop over the members: for
     each, the named block, each pattern block whose regex finds the name, then the additional
     block when neither matched.
    */
    next step_properties(std::size_t top, const instruction& in, std::optional<bool> child) {
        frame& f = frames_[top];
        const boost::json::object& members = f.instance->get_object();
        if (!child && required_in(in) > members.size()) {
            f.valid = false;
            return finish(top, next::stop);
        }
        if (child && !*child) {
            frames_[top].valid = false;
            if (stops(top)) {
                return finish(top, next::stop);
            }
            if constexpr (Sink::records) {
                keep_member(top, member_at(members, f.cursor).key(),
                            static_cast<std::uint8_t>(f.second));
            }
        }
        if (child && *child && annotates(top)) {
            keep_member(top, member_at(members, f.cursor).key(),
                        static_cast<std::uint8_t>(f.second | evaluated_bit));
        }
        while (f.cursor < members.size()) {
            const auto& member = member_at(members, f.cursor);
            if (const auto target = next_target(top, in, member)) {
                return push_child(top, *target);
            }
            if (stops(top)) {  // a pattern's search reached its limit
                return finish(top, next::stop);
            }
            if (spent()) {
                return next::wait;  // the run ends
            }
            // a member none matched is evaluated when additionalProperties applies to it
            if ((in.flags & flag_bit) != 0 && (f.matched || plan_.operands[in.b] != no_block)) {
                mark_evaluated(top, f.cursor, f.cursor + 1);
            }
            ++f.cursor;  // every target of this member ran
            f.count = 0;
            f.matched = false;
        }
        if constexpr (Sink::records) {
            report_per_kind(top);
        }
        f.valid = f.valid && f.applicator == required_in(in);
        return finish(top, stops(top) ? next::stop : next::advance);
    }

    /** How many names a `loop_properties` asks for: none with records, which `required` does. */
    [[nodiscard]] std::uint32_t required_in(const instruction& in) const noexcept {
        if constexpr (!Sink::records) {
            return (in.flags & second_flag_bit) != 0 ? names_of(in).required() : 0;
        } else {
            return 0;
        }
    }

    static const boost::json::key_value_pair& member_at(const boost::json::object& o,
                                                        std::uint64_t i) noexcept {
        return *(o.begin() + static_cast<std::ptrdiff_t>(i));
    }

    /**
     The current member's next target, `f.count` its position among them: 0 the named block, 1 to
     the pattern count each pattern's, then the additional block.
    */
    std::optional<child_step> next_target(std::size_t top, const instruction& in,
                                          const boost::json::key_value_pair& member) {
        frame& f = frames_[top];
        const std::string_view key = member.key();
        const std::uint32_t additional_block = plan_.operands[in.b];
        const std::uint32_t patterns = plan_.operands[in.b + 1];
        const auto descend = path_token{.name = key, .index = 0, .is_index = false};
        if (f.count == 0) {
            f.count = 1;
            work_of_name(key);  // before its block, whose failure may end the loop
            const name_table<Traits> names = names_of(in);
            if (const auto place = names.find(key)) {
                if constexpr (!Sink::records) {
                    if ((in.flags & second_flag_bit) != 0 && names.requires_at(*place)) {
                        ++f.applicator;
                    }
                }
                f.matched = true;
                f.second = named;
                return child_step{
                    .block = names.block_at(*place),
                    .instance = &member.value(),
                    .source = keyword_of(top, ir::keyword_kind::properties),
                    .member = path_token{.name = key, .index = 0, .is_index = false},
                    .at = descend,
                };
            }
        }
        if (f.count == 1 && patterns != 0 && !searchable(key)) {
            // No target is known for it: none runs, and no unevaluatedProperties sees it either.
            f.count = patterns + 2;
            f.matched = true;
            f.valid = false;
            limit_at(top, keyword_of(top, ir::keyword_kind::pattern_properties),
                     error_kind::invalid_utf8, *f.instance, {});
            return std::nullopt;
        }
        while (f.count <= patterns) {
            const std::uint32_t i = static_cast<std::uint32_t>(f.count) - 1;
            ++f.count;
            const std::uint32_t pair = in.b + 2 + (2 * i);
            const ir::keyword* source = keyword_of(top, ir::keyword_kind::pattern_properties);
            work(1);
            if (spent()) {
                return std::nullopt;
            }
            switch (search(plan_.operands[pair], key)) {
                case match_result::not_found: continue;
                case match_result::limit:
                    f.valid = false;
                    limit_at(top, source, error_kind::pattern_limit, *f.instance, {});
                    if constexpr (!Sink::records) {
                        return std::nullopt;
                    }
                    continue;
                case match_result::found: break;
            }
            f.matched = true;
            f.second = patterned;
            return child_step{
                .block = plan_.operands[pair + 1],
                .instance = &member.value(),
                .source = source,
                .member =
                    path_token{.name = pattern_text(source, i), .index = 0, .is_index = false},
                .at = descend,
            };
        }
        if (f.count == patterns + 1) {
            f.count = patterns + 2;
            if (!f.matched && additional_block != no_block) {
                f.second = additional;
                return child_step{
                    .block = additional_block,
                    .instance = &member.value(),
                    .source = keyword_of(top, ir::keyword_kind::additional_properties),
                    .member = std::nullopt,
                    .at = descend,
                };
            }
        }
        return std::nullopt;
    }

    /** The name table of a `loop_properties`. */
    [[nodiscard]] name_table<Traits> names_of(const instruction& in) const noexcept {
        return {document_, std::span<const std::uint32_t>(plan_.operands).subspan(in.a)};
    }

    /** The text of the `i`-th entry of `patternProperties`, for the evaluation path. */
    std::string_view pattern_text(const ir::keyword* source, std::uint32_t i) const noexcept {
        if (source == nullptr) {
            return {};
        }
        const auto* const named = std::get_if<ir::named_subschemas>(&source->data);
        if (named == nullptr) {
            return {};
        }
        const auto entries = document_.entries(named->entries);
        return i < entries.size() ? document_.string(entries[i].name) : std::string_view{};
    }

    /**
     Keeps a member's name for the error or the annotation of the keyword `kind` names, once: what
     is kept of a member follows each other, and no other member of the object has its name.
    */
    void keep_member(std::size_t top, std::string_view name, std::uint8_t kind) {
        const frame& f = frames_[top];
        for (std::size_t kept = name_kinds_.size() - f.kinds;
             kept != 0 && names_[f.names + kept - 1].data() == name.data(); --kept) {
            if (name_kinds_[f.kinds + kept - 1] == kind) {
                return;
            }
        }
        names_.push_back(name);
        name_kinds_.push_back(kind);
    }

    /**
     For each keyword of `loop_properties`: an error that names the members that failed it, or,
     when none did, its annotation, the names it evaluated.
    */
    void report_per_kind(std::size_t top) {
        static constexpr std::array<std::pair<ir::keyword_kind, error_kind>, 3> kinds{
            {
                {ir::keyword_kind::properties, error_kind::properties},
                {ir::keyword_kind::pattern_properties, error_kind::pattern_properties},
                {ir::keyword_kind::additional_properties, error_kind::additional_properties},
            },
        };
        const std::size_t first = frames_[top].names;
        const std::size_t kinds_first = frames_[top].kinds;
        const std::size_t end = names_.size();
        const auto gather = [&](std::size_t kind) {
            for (std::size_t i = first; i < end; ++i) {
                if (name_kinds_[kinds_first + (i - first)] == kind) {
                    names_.push_back(names_[i]);
                }
            }
        };
        for (std::size_t k = 0; k < kinds.size(); ++k) {
            const ir::keyword* const keyword = keyword_of(top, kinds[k].first);
            gather(k);
            if (names_.size() != end) {
                fail_at(top, keyword, kinds[k].second, names_since(end));
            } else if (keyword != nullptr && annotates(top)) {
                gather(k | evaluated_bit);
                annotate_list(top, *keyword, names_, end);
            }
            names_.resize(end);
        }
    }

    /** `propertyNames`: its block on each name, a string value in the validation's resource. */
    next step_property_names(std::size_t top, const instruction& in, std::optional<bool> child) {
        frame& f = frames_[top];
        const boost::json::object& members = f.instance->get_object();
        if (child && !*child) {
            frames_[top].valid = false;
            if (stops(top)) {
                return finish(top, next::stop);
            }
            if constexpr (Sink::records) {
                names_.push_back(member_at(members, f.cursor - 1).key());
            }
        }
        if (f.cursor == members.size()) {
            if (names_.size() != f.names) {
                fail_at(top, keyword_of(in.location), error_kind::property_names,
                        names_since(f.names));
            }
            return finish(top, stops(top) ? next::stop : next::advance);
        }
        const std::string_view key = member_at(members, f.cursor).key();
        ++f.cursor;
        set_name(key);
        return push_child(top, {
                                   .block = in.a,
                                   .instance = &name_,
                                   .source = keyword_of(in.location),
                                   .member = std::nullopt,
                                   .at = path_token{.name = key, .index = 0, .is_index = false},
                               });
    }

    /**
     Makes `key` the name read. There is one at a time: its block runs on a string, where no loop
     runs but in a document inside it, after which @ref restore_name puts it back. The arena starts
     over for each, so a short name allocates nothing.
    */
    void set_name(std::string_view key) {
        work(text_work(key.size()));
        kept_name_ = nullptr;
        name_.emplace_null();
        name_arena_.release();
        name_.emplace_string().assign(key);
    }

    /**
     After a document inside a name, whose own names may have taken its place: the name again, which
     the first frame below that runs on something else, that of `propertyNames`, has as its member.
    */
    void restore_name(std::size_t top) {
        if (frames_[top].instance != &name_) {
            return;
        }
        std::size_t owner = top;
        while (frames_[owner].instance == &name_) {
            --owner;
        }
        const frame& f = frames_[owner];
        const std::string_view key = member_at(f.instance->get_object(), f.cursor - 1).key();
        if (name_.get_string() != key) {
            set_name(key);
        }
    }

    /** `dependentSchemas`: each entry whose name the instance has, on the instance itself. */
    next step_dependent_schemas(std::size_t top, const instruction& in, std::optional<bool> child) {
        frame& f = frames_[top];
        const auto name_at = [&](std::uint64_t i) {
            return document_.string(ir::string_id{plan_.operands[in.a + (2 * i)]});
        };
        if (child && !*child) {
            frames_[top].valid = false;
            if (stops(top)) {
                return finish(top, next::stop);
            }
            if constexpr (Sink::records) {
                names_.push_back(name_at(f.cursor - 1));
            }
        }
        const boost::json::object& o = f.instance->get_object();
        while (f.cursor < in.b) {
            const std::uint64_t i = f.cursor++;
            work_of_name(name_at(i));
            if (o.contains(name_at(i))) {
                return push_child(
                    top,
                    {
                        .block = plan_.operands[in.a + (2 * i) + 1],
                        .instance = f.instance,
                        .source = keyword_of(in.location),
                        .member = path_token{.name = name_at(i), .index = 0, .is_index = false},
                        .at = std::nullopt,
                    });
            }
        }
        if (names_.size() != f.names) {
            fail_at(top, keyword_of(in.location), error_kind::dependent_schemas,
                    names_since(f.names));
        }
        return finish(top, stops(top) ? next::stop : next::advance);
    }

    /** `prefixItems` and `items`: the prefix's blocks on the first items, the rest's on others. */
    next step_items(std::size_t top, const instruction& in, std::optional<bool> child) {
        frame& f = frames_[top];
        const boost::json::array& items = f.instance->get_array();
        const std::uint32_t prefix = plan_.operands[in.a];
        if (child && !*child) {
            frames_[top].valid = false;
            if (stops(top)) {
                return finish(top, next::stop);
            }
            ++(f.cursor - 1 < prefix ? f.count : f.second);
        }
        if (f.cursor < items.size()) {
            const std::uint64_t i = f.cursor;
            const bool in_prefix = i < prefix;
            const std::uint32_t block =
                in_prefix ? plan_.operands[in.a + 1 + static_cast<std::uint32_t>(i)] : in.b;
            if (block != no_block) {
                ++f.cursor;
                std::optional<path_token> member;
                if (in_prefix) {
                    member = path_token{.name = {}, .index = i, .is_index = true};
                }
                return push_child(
                    top, {
                             .block = block,
                             .instance = &items[static_cast<std::size_t>(i)],
                             .source = keyword_of(top, in_prefix ? ir::keyword_kind::prefix_items
                                                                 : ir::keyword_kind::items),
                             .member = member,
                             .at = path_token{.name = {}, .index = i, .is_index = true},
                         });
            }
        }
        if constexpr (Sink::records) {
            if (f.count != 0) {
                fail_at(top, keyword_of(top, ir::keyword_kind::prefix_items),
                        error_kind::prefix_items, {.value = f.count});
            }
            if (f.second != 0) {
                fail_at(top, keyword_of(top, ir::keyword_kind::items), error_kind::items,
                        {.value = f.second});
            }
            annotate_items(top, prefix, in.b != no_block);
        }
        mark_items(top, in, prefix);
        return finish(top, stops(top) ? next::stop : next::advance);
    }

    /**
     In the scope of an `unevaluatedItems`, marks the items `loop_items` applied a block to: the
     prefix, or every item when it has an `items` block.
    */
    void mark_items(std::size_t top, const instruction& in, std::size_t prefix) {
        if ((in.flags & flag_bit) == 0) {
            return;
        }
        const std::size_t size = frames_[top].instance->get_array().size();
        mark_evaluated(top, 0, in.b != no_block ? size : std::min(prefix, size));
    }

    /**
     The annotations of `loop_items`: the largest index `prefixItems` was applied to, and `true` for
     an `items` that was applied; none for one that failed or had no item.
    */
    void annotate_items(std::size_t top, std::size_t prefix, bool has_items) {
        const frame& f = frames_[top];
        const std::size_t size = f.instance->get_array().size();
        if (!annotates(top)) {
            return;
        }
        if (f.count == 0 && std::min(prefix, size) != 0) {
            annotate_at(top, *keyword_of(top, ir::keyword_kind::prefix_items),
                        boost::json::value(as_json(std::min(prefix, size) - 1)));
        }
        if (f.second == 0 && has_items && size > prefix) {
            annotate_at(top, *keyword_of(top, ir::keyword_kind::items), boost::json::value(true));
        }
    }

    /** The bounds of `loop_contains`: `minContains`, 1 by default, and `maxContains`. */
    struct contains_bounds {
        std::uint64_t minimum = 1;
        std::uint64_t maximum = 0;
        bool bounded = false;
    };

    [[nodiscard]] contains_bounds bounds_of(const instruction& in) const noexcept {
        const auto word = [&](std::uint32_t i) { return std::uint64_t{plan_.operands[in.b + i]}; };
        return {
            .minimum = word(0) | (word(1) << 32U),
            .maximum = word(2) | (word(3) << 32U),
            .bounded = (in.flags & flag_bit) != 0,
        };
    }

    /**
     `contains`, with `minContains` and `maxContains`: counts the matching items, a non-matching
     item's records discarded (P4), then checks the bounds.
    */
    next step_contains(std::size_t top, const instruction& in, std::optional<bool> child) {
        frame& f = frames_[top];
        const boost::json::array& items = f.instance->get_array();
        const contains_bounds bounds = bounds_of(in);
        const bool marks = (in.flags & third_flag_bit) != 0;
        const bool compact = marks && items.size() <= std::numeric_limits<std::uint64_t>::digits;
        if (!child && marks && !compact) {
            f.second = marks_.size();
        }
        if (child && *child) {
            ++f.count;
            if ((in.flags & second_flag_bit) != 0 && annotates(top)) {
                indices_.push_back(static_cast<std::size_t>(f.cursor - 1));
            }
            if (compact) {
                f.second |= std::uint64_t{1} << (f.cursor - 1);
            } else if (marks) {
                mark_range(static_cast<std::size_t>(f.second),
                           static_cast<std::size_t>(f.cursor - 1),
                           static_cast<std::size_t>(f.cursor));
            }
        } else if (child) {
            discard(top);
        }
        if constexpr (!Sink::records) {
            if (const auto decided = contains_decided(top, bounds, marks)) {
                return finish(top, *decided);
            }
        }
        if (f.cursor == items.size()) {
            return finish_contains(top, in, bounds, compact);
        }
        const std::uint64_t i = f.cursor++;
        checkpoint(top);
        return push_child(top, {
                                   .block = in.a,
                                   .instance = &items[static_cast<std::size_t>(i)],
                                   .source = keyword_of(in.location),
                                   .member = std::nullopt,
                                   .at = path_token{.name = {}, .index = i, .is_index = true},
                               });
    }

    /**
     Without records, whether `contains` is decided before its last item: failed past `maxContains`,
     passed at `minContains` without a maximum, unless it marks every item it matched.
    */
    std::optional<next> contains_decided(std::size_t top, const contains_bounds& bounds,
                                         bool marks) noexcept {
        frame& f = frames_[top];
        if (bounds.bounded && f.count > bounds.maximum) {
            f.valid = false;
            return next::stop;
        }
        if (!marks && !bounds.bounded && f.count >= bounds.minimum) {
            return next::advance;
        }
        return std::nullopt;
    }

    /**
     `contains` after its last item: the matches checked against the bounds, and, when they hold,
     its annotation, the indices it matched, also for an empty array (core, section 10.3.1.3).
    */
    next finish_contains(std::size_t top, const instruction& in, const contains_bounds& bounds,
                         bool compact) {
        const frame& f = frames_[top];
        const bool enough = f.count >= bounds.minimum;
        if (!enough) {
            const ir::keyword* minimum = keyword_of(top, ir::keyword_kind::min_contains);
            fail_at(top, minimum == nullptr ? keyword_of(in.location) : minimum,
                    minimum == nullptr ? error_kind::contains : error_kind::min_contains,
                    {.value = f.count});
        }
        const bool exceeded = bounds.bounded && f.count > bounds.maximum;
        if (exceeded) {
            fail_at(top, keyword_of(top, ir::keyword_kind::max_contains), error_kind::max_contains,
                    {.value = f.count});
        }
        if (enough && !exceeded) {
            if (compact && f.second != 0) {
                marks_.push_back({.from = evaluated_mark::mask_tag, .end_or_mask = f.second});
            }
            if ((in.flags & second_flag_bit) != 0 && annotates(top)) {
                annotate_list(top, *keyword_of(in.location), indices_, f.indices);
            }
        } else if (!compact && (in.flags & third_flag_bit) != 0) {
            marks_.resize(static_cast<std::size_t>(f.second));
        }
        return finish(top, stops(top) ? next::stop : next::advance);
    }

    // ---- what is evaluated

    /**
     Marks the members or items `from` to before `through` of the top frame's instance as evaluated,
     joined to the frame's last mark when it ends where they begin.
    */
    void mark_evaluated(std::size_t top, std::size_t from, std::size_t through) {
        mark_range(frames_[top].marks, from, through);
    }

    /** Appends a range, merging only with ranges added after the caller's checkpoint. */
    void mark_range(std::size_t first, std::size_t from, std::size_t through) {
        if (marks_.size() > first && !marks_.back().is_mask() &&
            marks_.back().end_or_mask == from) {
            marks_.back().end_or_mask = through;
            return;
        }
        marks_.push_back({.from = from, .end_or_mask = through});
    }

    /**
     Builds on `indices_`, from the waiting instruction's start, one bit per member or item of the
     top frame's instance, of `size`: whether a mark the frame's block left covers it.
    */
    void gather_evaluated(std::size_t top, std::size_t size) {
        const frame& f = frames_[top];
        indices_.resize(f.indices + ((size + word_bits - 1) / word_bits), 0);
        for (std::size_t m = f.marks; m < marks_.size() && !spent(); ++m) {
            const evaluated_mark& e = marks_[m];
            if (e.is_mask()) {
                work(1);
                for (std::uint64_t bits = e.end_or_mask; bits != 0; bits &= bits - 1) {
                    mark_index(f.indices, static_cast<std::size_t>(std::countr_zero(bits)));
                }
            } else {
                const auto end = std::min(static_cast<std::size_t>(e.end_or_mask), size);
                work(1 + ((end - std::min(e.from, end)) / marks_a_step));
                for (std::size_t i = e.from; i < end; ++i) {
                    mark_index(f.indices, i);
                }
            }
        }
    }

    /** Sets an index's bit in the gathered set. */
    void mark_index(std::size_t first, std::size_t i) noexcept {
        indices_[first + (i / word_bits)] |= std::size_t{1} << (i % word_bits);
    }

    /** Moves the cursor past the members or items `gather_evaluated` found evaluated. */
    void skip_evaluated(std::size_t top, std::size_t size) noexcept {
        frame& f = frames_[top];
        while (f.cursor < size) {
            const auto i = static_cast<std::size_t>(f.cursor);
            if (((indices_[f.indices + (i / word_bits)] >> (i % word_bits)) & 1U) == 0) {
                return;
            }
            ++f.cursor;
        }
    }

    /**
     `unevaluatedProperties`: its block on each member no mark of the node covers, then, when it
     is in the scope of another, a mark of every member.
    */
    next step_unevaluated_properties(std::size_t top, const instruction& in,
                                     std::optional<bool> child) {
        frame& f = frames_[top];
        const boost::json::object& members = f.instance->get_object();
        if (!child) {
            gather_evaluated(top, members.size());
        } else {
            const std::string_view key = member_at(members, f.cursor - 1).key();
            if (!*child) {
                f.valid = false;
                if (stops(top)) {
                    return finish(top, next::stop);
                }
                if constexpr (Sink::records) {
                    names_.push_back(key);
                    name_kinds_.push_back(0);
                }
            } else if (annotates(top)) {
                names_.push_back(key);
                name_kinds_.push_back(evaluated_bit);
            }
        }
        skip_evaluated(top, members.size());
        if (f.cursor < members.size()) {
            const auto& member = member_at(members, f.cursor++);
            return push_child(
                top, {
                         .block = in.a,
                         .instance = &member.value(),
                         .source = keyword_of(in.location),
                         .member = std::nullopt,
                         .at = path_token{.name = member.key(), .index = 0, .is_index = false},
                     });
        }
        if constexpr (Sink::records) {
            report_unevaluated(top, *keyword_of(in.location));
        }
        if ((in.flags & flag_bit) != 0) {
            mark_evaluated(top, 0, members.size());
        }
        return finish(top, stops(top) ? next::stop : next::advance);
    }

    /**
     For `unevaluatedProperties`: an error that names the members that failed its block, or, when
     none did, its annotation, the names it was applied to.
    */
    void report_unevaluated(std::size_t top, const ir::keyword& k) {
        const frame& f = frames_[top];
        const std::size_t end = names_.size();
        const auto gather = [&](std::uint8_t kind) {
            for (std::size_t i = f.names; i < end; ++i) {
                if (name_kinds_[f.kinds + (i - f.names)] == kind) {
                    const std::string_view name = names_[i];
                    names_.push_back(name);
                }
            }
        };
        gather(0);
        if (names_.size() != end) {
            fail_at(top, &k, error_kind::unevaluated_properties, names_since(end));
        } else if (annotates(top)) {
            gather(evaluated_bit);
            annotate_list(top, k, names_, end);
        }
        names_.resize(end);
    }

    /**
     `unevaluatedItems`: its block on each item no mark of the node covers, then, when it is in the
     scope of another, a mark of every item; it annotates `true` when it was applied to one.
    */
    next step_unevaluated_items(std::size_t top, const instruction& in, std::optional<bool> child) {
        frame& f = frames_[top];
        const boost::json::array& items = f.instance->get_array();
        if (!child) {
            gather_evaluated(top, items.size());
        } else {
            f.second = 1;  // applied to an item
            if (!*child) {
                f.valid = false;
                if (stops(top)) {
                    return finish(top, next::stop);
                }
                ++f.count;
            }
        }
        skip_evaluated(top, items.size());
        if (f.cursor < items.size()) {
            const std::uint64_t i = f.cursor++;
            return push_child(top, {
                                       .block = in.a,
                                       .instance = &items[static_cast<std::size_t>(i)],
                                       .source = keyword_of(in.location),
                                       .member = std::nullopt,
                                       .at = path_token{.name = {}, .index = i, .is_index = true},
                                   });
        }
        if constexpr (Sink::records) {
            const ir::keyword& k = *keyword_of(in.location);
            if (f.count != 0) {
                fail_at(top, &k, error_kind::unevaluated_items, {.value = f.count});
            } else if (f.second != 0 && annotates(top)) {
                annotate_at(top, k, boost::json::value(true));
            }
        }
        if ((in.flags & flag_bit) != 0) {
            mark_evaluated(top, 0, items.size());
        }
        return finish(top, stops(top) ? next::stop : next::advance);
    }

    // ---- the annotations

    /**
     Whether the sink would keep an annotation of the top frame's node now: never without records,
     nor on a name `propertyNames` reads or inside one, else as the sink's `wants_annotations`
     says when it has one.
    */
    [[nodiscard]] bool annotates(std::size_t top) const noexcept {
        if constexpr (!Sink::records) {
            return false;
        } else {
            if (frames_[top].in_name) {
                return false;
            }
            if constexpr (requires { sink_.wants_annotations(true); }) {
                return sink_.wants_annotations(frames_[top].valid);
            } else {
                return true;
            }
        }
    }

    /**
     A constant's annotation. Only others and the block's end follow it, so the block ends at the
     first one when none would be kept.
    */
    next step_annotate(std::size_t top, const instruction& in) {
        if (!annotates(top)) {
            return next::stop;
        }
        if ((in.flags & flag_bit) != 0 && !frames_[top].instance->is_string()) {
            return next::advance;
        }
        if ((in.flags & third_flag_bit) != 0 && !frames_[top].valid &&
            frames_[top].instance->is_string() &&
            !is_of_format(in.b, frames_[top].instance->get_string())) {
            return next::advance;  // the format that failed: only a report of everything is here
        }
        if ((in.flags & third_flag_bit) == 0 && in.b != 0 &&
            frames_[top].failed_content != content_holds && in.b >= frames_[top].failed_content) {
            return next::advance;  // the content keyword that failed, or one after it
        }
        const ir::keyword& k = *keyword_of(in.location);
        if ((in.flags & second_flag_bit) != 0) {
            json_resource json(*resource_);
            annotate_at(top, k,
                        boost::json::value(document_.string(ir::string_id{in.a}),
                                           boost::json::storage_ptr(&json)));
        } else {
            annotate_at(top, k, document_.value(ir::value_id{in.a}));
        }
        return next::advance;
    }

    /** A count or an index as a JSON integer, of the kind a parser gives it. */
    static std::int64_t as_json(std::size_t n) noexcept { return static_cast<std::int64_t>(n); }

    /** A name as a JSON string. */
    static std::string_view as_json(std::string_view name) noexcept { return name; }

    /** The keyword `k` of the top frame annotates the array of what `stack` holds from `first`. */
    template <class Stack>
    void annotate_list(std::size_t top, const ir::keyword& k, const Stack& stack,
                       std::size_t first) {
        json_resource json(*resource_);
        auto list = boost::json::array(boost::json::storage_ptr(&json));
        list.reserve(stack.size() - first);
        for (std::size_t i = first; i < stack.size(); ++i) {
            list.emplace_back(as_json(stack[i]));
        }
        annotate_at(top, k, boost::json::value(std::move(list)));
    }

    /** The keyword `k` of the top frame annotates `value`, which the sink copies. */
    void annotate_at(std::size_t top, const ir::keyword& k, const boost::json::value& value) {
        if constexpr (Sink::records) {
            work(weight_of(value, *resource_));  // the sink copies it
            spell_location(top, &k);
            sink_.annotate(error_access::make_annotation({
                .keyword = document_.string(k.name),
                .instance_location = instance_location_,
                .keyword_location = keyword_location_,
                .absolute_keyword_location = absolute_location_,
                .value = &value,
            }));
        }
    }

    // ---- frames and paths

    /** Notes where the waiting instruction's names and indices begin. */
    void start(std::size_t top) noexcept {
        frames_[top].names = static_cast<std::uint32_t>(names_.size());
        frames_[top].kinds = static_cast<std::uint32_t>(name_kinds_.size());
        frames_[top].indices = static_cast<std::uint32_t>(indices_.size());
    }

    /** Notes what the sink holds before a child that may be discarded. */
    void checkpoint(std::size_t top) {
        if constexpr (Sink::records) {
            frames_[top].mark = sink_.checkpoint();
            frames_[top].mark_limits = kept_limits_;
            frames_[top].tries = !frames_[top].keep_failed;
        }
    }

    /** Discards what the sink got since the top frame's mark (P4). */
    void discard(std::size_t top) {
        if constexpr (Sink::records) {
            sink_.discard(frames_[top].mark);
            kept_limits_ = frames_[top].mark_limits;
            documents_.discard(pointing_errors());
        }
    }

    /** Whether a run without records leaves the block now (P6): it failed. */
    [[nodiscard]] bool stops(std::size_t top) const noexcept {
        return !Sink::records && !frames_[top].valid;
    }

    /** Ends the waiting instruction: its state reset, its names and indices dropped. */
    next finish(std::size_t top, next n) {
        frame& f = frames_[top];
        names_.resize(f.names);
        name_kinds_.resize(f.kinds);
        indices_.resize(f.indices);
        f.cursor = 0;
        f.count = 0;
        f.second = 0;
        f.applicator = 0;
        f.keep_failed = false;
        f.matched = false;
        return n;
    }

    /**
     Pushes `c`'s frame, after its tokens. Past the depth limit, it pushes nothing: the run is
     limited, with a `depth_limit` error at the child's instance location, and the child is
     delivered as failed at the next step.
    */
    next push_child(std::size_t top, const child_step& c) {
        const bool descends = c.at || c.into_document;
        const std::uint32_t depth = frames_[top].depth + (descends ? 1U : 0U);
        const auto instance_size = static_cast<std::uint32_t>(instance_path_.size());
        const auto evaluation_size = static_cast<std::uint32_t>(evaluation_path_.size());
        if constexpr (Sink::records) {
            if (c.at) {
                instance_path_.push_back(*c.at);
            }
        }
        if (descends && depth > options_.max_depth) {
            limit_at(top, c.source, error_kind::depth_limit, *c.instance,
                     {.value = std::uint64_t{options_.max_depth}});
            instance_path_.resize(instance_size);
            frames_[top].tries = false;  // the child it was set for is not pushed
            pending_ = false;
            return next::wait;
        }
        if constexpr (Sink::records) {
            const std::string_view keyword =
                c.source == nullptr ? std::string_view{} : document_.string(c.source->name);
            evaluation_path_.push_back(path_token{
                .name = keyword,
                .index = 0,
                .is_index = false,
            });
            if (c.member) {
                evaluation_path_.push_back(*c.member);
            }
        }
        push_frame(c.block, *c.instance, depth, instance_size, evaluation_size);
        return next::wait;
    }

    /** Whether the errors of the child about to be pushed may be discarded, for its frame. */
    bool takes_tries() noexcept {
        if constexpr (prefers_deeper) {
            return !frames_.empty() &&
                   (std::exchange(frames_.back().tries, false) || frames_.back().tried);
        } else {
            return false;
        }
    }

    void push_frame(std::uint32_t block, const boost::json::value& instance, std::uint32_t depth,
                    std::uint32_t instance_size, std::uint32_t evaluation_size) {
        const bool in_name = &instance == &name_ || (!frames_.empty() && frames_.back().in_name);
        const bool tried = takes_tries();
        frames_.push_back({
            .block = block,
            .pc = blocks_[block].first,
            .instance = &instance,
            .depth = depth,
            .instance_path_size = instance_size,
            .evaluation_path_size = evaluation_size,
            .marks = marks_.size(),
            .scoped = enter_scope(blocks_[block]),
            .in_name = in_name,
            .tried = tried,
        });
        if constexpr (Sink::records) {
            sink_.enter(context_of(frames_.back()));
        }
    }

    /**
     Enters the resource of `b` into the dynamic scope, when the plan looks anything up in it and it
     is not there.

     Tip: the scope is kept with the frames, not by instructions around a block, since a run
     without records leaves a block before its end, and no instruction before a `dynamic_jump` knows
     which resource it enters. A resource already there is not entered again: the outermost holds,
     so the scope is never longer than the resources with a dynamic anchor.

     @return Whether it entered it.
    */
    bool enter_scope(const block& b) {
        if ((b.flags & flag_bit) == 0) {
            return false;
        }
        const ir::resource_id resource = document_.at(b.node).resource;
        if (!scope_.empty() && scope_.back() == resource) {
            return false;  // the most common, however long the scope
        }
        work(scope_.size() / scope_unit);
        if (std::ranges::find(scope_, resource) != scope_.end()) {
            return false;
        }
        scope_.push_back(resource);
        return true;
    }

    /**
     Pops the top frame, and returns its verdict. The marks it left go with it when it failed, or
     when it ran on a member or an item, where none of its parent's loops looks.
    */
    bool pop_frame() {
        const frame& f = frames_.back();
        const bool valid = f.valid;
        if (!valid || (frames_.size() > 1 && frames_[frames_.size() - 2].instance != f.instance)) {
            marks_.resize(f.marks);
        }
        if constexpr (Sink::records) {
            if constexpr (requires { sink_.writes_node(valid); }) {
                if (sink_.writes_node(valid)) {
                    work((instance_path_.size() + evaluation_path_.size()) / path_unit);
                }
            }
            sink_.leave(context_of(f), valid);
        }
        instance_path_.resize(f.instance_path_size);
        evaluation_path_.resize(f.evaluation_path_size);
        if (f.scoped) {
            scope_.pop_back();
        }
        frames_.pop_back();
        return valid;
    }

    [[nodiscard]] ir::node_id node_of(std::size_t top) const noexcept {
        return blocks_[frames_[top].block].node;
    }

    /** Where `f` stands, for the sink: the paths, its node's resource and pointer. */
    event_context context_of(const frame& f) {
        const ir::node_id node = blocks_[f.block].node;
        pointer_.clear();
        document_.write_pointer(document_.at(node).pointer, pointer_);
        work(pointer_.size() / record_text_unit);
        return {
            .evaluation_path = {evaluation_path_.data(), evaluation_path_.size()},
            .instance_path = {instance_path_.data(), instance_path_.size()},
            .resource_uri = resource_uri(node),
            .schema_pointer = pointer_,
        };
    }

    [[nodiscard]] std::string_view resource_uri(ir::node_id node) const noexcept {
        const auto r = static_cast<std::size_t>(document_.at(node).resource);
        return document_.string(document_.resources()[r].uri);
    }

    /** The keyword of the location `location`, or null for one that belongs to no keyword. */
    [[nodiscard]] const ir::keyword* keyword_of(std::uint32_t location) const noexcept {
        if (location == no_location) {
            return nullptr;
        }
        const keyword_location& l = plan_.locations[location];
        const auto index = static_cast<std::uint32_t>(l.keyword);
        return &document_.keywords(l.node)[index - document_.at(l.node).keywords.first];
    }

    /**
     The keyword of `kind` of the top frame's node, or null when it has none, and always without
     records, which alone ask for it: the block of a run without them may hold instructions of
     several nodes.
    */
    [[nodiscard]] const ir::keyword* keyword_of(std::size_t top,
                                                ir::keyword_kind kind) const noexcept {
        if constexpr (Sink::records) {
            return document_.find(node_of(top), kind);
        } else {
            return nullptr;
        }
    }

    // ---- errors

    /** The keyword `k` of the top frame fails, on its instance. */
    void fail_at(std::size_t top, const ir::keyword* k, error_kind kind,
                 const error_details& details) {
        fail_at(top, k, kind, *frames_[top].instance, details);
    }

    /**
     The keyword `k` of the top frame fails on `received`: the frame no longer holds, and a
     recording sink gets the error, its three locations rendered into the scratch strings, unless it
     has a `wants_errors` that says it would keep none.
    */
    void fail_at(std::size_t top, const ir::keyword* k, error_kind kind,
                 const boost::json::value& received, const error_details& details) {
        frames_[top].valid = false;
        if constexpr (requires { sink_.wants_errors(); }) {
            if (!sink_.wants_errors() && !takes_place(top)) {
                return;
            }
        }
        record(top, k, kind, received, details);
    }

    /**
     Whether an error of the top frame takes the place of the one the sink holds, which then has
     none: it is about a deeper part of the instance, and the one held is of an alternative that
     failed before, of an applicator whose failed alternatives count. An error that may be discarded
     takes no place, since the one held would be lost with it.
    */
    bool takes_place(std::size_t top) {
        if constexpr (prefers_deeper) {
            if (frames_[top].tried || !sink_.is_deeper(instance_path_.size())) {
                return false;
            }
            work(frames_.size() / frames_a_step);
            const bool found = std::ranges::any_of(frames_, [&](const frame& f) {
                return f.keep_failed && sink_.holds_since(f.second, f.mark.at);
            });
            if (found) {
                sink_.make_room();
            }
            return found;
        } else {
            return false;
        }
    }

    /**
     The keyword `k` of the top frame reached a limit on `received`: the run is limited, and a
     recording sink gets the error. What it does to the frame is the caller's.
    */
    void limit_at(std::size_t top, const ir::keyword* k, error_kind kind,
                  const boost::json::value& received, const error_details& details) {
        limited_ = true;
        if constexpr (Sink::records) {
            const boost::json::value* const kept = record(top, k, kind, received, details);
            ++kept_limits_;
            if (options_.report_limit && !first_limit_) {
                documents_.pin();  // `received` may be in it
                first_limit_.emplace(limit_error{
                    .kind = kind,
                    .keyword = k,
                    .received = kept,
                    .instance_location = std::pmr::string(instance_location_, resource_),
                    .keyword_location = std::pmr::string(keyword_location_, resource_),
                    .absolute_location = std::pmr::string(absolute_location_, resource_),
                    .details = details,
                });
            }
        }
    }

    /** At the root's end, records the first limit's error again when every one was discarded. */
    void report_limit() {
        if constexpr (Sink::records) {
            if (!first_limit_ || limit_kept()) {
                return;
            }
            const limit_error& l = *first_limit_;
            frames_[0].valid = false;
            ++kept_limits_;
            sink_.fail(error_access::make_error({
                .kind = l.kind,
                .keyword =
                    l.keyword == nullptr ? std::string_view{} : document_.string(l.keyword->name),
                .instance_location = l.instance_location,
                .keyword_location = l.keyword_location,
                .absolute_keyword_location = l.absolute_location,
                .expected = expected_of(l.keyword),
                .received = l.received,
                .details = l.details,
            }));
        }
    }

    /**
     Gives a recording sink the error of the keyword `k` on `received`, and returns the value it
     keeps of it.
    */
    const boost::json::value* record(std::size_t top, const ir::keyword* k, error_kind kind,
                                     const boost::json::value& received,
                                     const error_details& details) {
        if constexpr (Sink::records) {
            const boost::json::value* const kept = &received == &name_ ? keep_name() : &received;
            spell_location(top, k);
            work_of_names(details);
            sink_.fail(error_access::make_error({
                .kind = kind,
                .keyword = k == nullptr ? std::string_view{} : document_.string(k->name),
                .instance_location = instance_location_,
                .keyword_location = keyword_location_,
                .absolute_keyword_location = absolute_location_,
                .expected = kind == error_kind::work_limit ? &schema_.unwritten : expected_of(k),
                .received = kept,
                .details = details,
            }));
            return kept;
        } else {
            return &received;
        }
    }

    /** Counts the names an error lists, which the sink copies. */
    void work_of_names(const error_details& details) noexcept {
        if (const auto* const names =
                std::get_if<std::span<const std::string_view>>(&details.value)) {
            for (const std::string_view name : *names) {
                work(1 + (name.size() / record_text_unit));
            }
        }
    }

    /**
     Renders where the keyword `k` of the top frame is, or its node when null, into the three
     scratch strings: the instance location, the evaluation path and the absolute location.
    */
    void spell_location(std::size_t top, const ir::keyword* k) {
        const ir::node_id node = node_of(top);
        render(instance_location_, instance_path_);
        render(keyword_location_, evaluation_path_);
        pointer_.clear();
        document_.write_pointer(document_.at(node).pointer, pointer_);
        if (k != nullptr) {
            const std::string_view name = document_.string(k->name);
            append_token(keyword_location_, name);
            append_token(pointer_, name);
        }
        absolute_location_.assign(resource_uri(node));
        absolute_location_.push_back('#');
        append_fragment(absolute_location_, pointer_);
        work(record_work +
             ((instance_location_.size() + keyword_location_.size() + absolute_location_.size()) /
              record_text_unit));
    }

    /** The `expected` of an error of the keyword `k`, or of the schema `false` when null. */
    [[nodiscard]] const boost::json::value* expected_of(const ir::keyword* k) const noexcept {
        if (k == nullptr) {
            return &schema_.false_schema;
        }
        return k->source == ir::no_value ? &schema_.unwritten : &document_.value(k->source);
    }

    /**
     The name `propertyNames` runs its block on, copied once where the sink's records live: the
     machine's own value goes with the next name.
    */
    const boost::json::value* keep_name() {
        if (kept_name_ == nullptr) {
            BOOST_ASSERT(options_.names.is_deallocate_trivial());
            void* const place =
                options_.names->allocate(sizeof(boost::json::value), alignof(boost::json::value));
            kept_name_ = ::new (place) boost::json::value(name_.get_string(), options_.names);
        }
        return kept_name_;
    }

    template <std::size_t N>
    static void render(std::pmr::string& out, const inline_stack<path_token, N>& path) {
        out.clear();
        for (const path_token& token : path) {
            if (token.is_index) {
                append_index(out, token.index);
            } else {
                append_token(out, token.name);
            }
        }
    }

    // ---- small helpers

    /** The details that list the names on `names_` from `first`. */
    [[nodiscard]] error_details names_since(std::size_t first) const noexcept {
        const std::span<const std::string_view> names(names_.data() + first, names_.size() - first);
        return {.value = names};
    }

    [[nodiscard]] std::span<const std::uint32_t> operands(std::uint32_t first,
                                                          std::uint32_t count) const noexcept {
        return {plan_.operands.data() + first, count};
    }

    static bool test_bit(const alternative_bits& bits, std::uint64_t i) noexcept {
        const std::uint64_t word = i / 64;
        return word < bits.size() && ((bits[word] >> (i % 64)) & 1U) != 0;
    }

    static void set_bit(alternative_bits& bits, std::uint64_t i) {
        const std::uint64_t word = i / 64;
        if (word >= bits.size()) {
            bits.resize(word + 1, 0);
        }
        bits[word] |= std::uint64_t{1} << (i % 64);
    }

    const compiled_schema<Traits>& schema_;
    const document_type& document_;
    const plan<Traits>& plan_;
    /** The plan's blocks as this run runs them. */
    std::span<const block> blocks_;
    Sink& sink_;
    allocator_type allocator_;
    std::pmr::memory_resource* resource_;
    /** The exact numbers of the instance, or null when its values hold every one. */
    const exact_values<Traits>* instance_numbers_;
    /** The exact numbers of the schema's values, or null when none counts. */
    const exact_values<Traits>* schema_numbers_;
    /**
     The name `propertyNames` runs its block on, one at a time: in an inline buffer of
     @ref name_inline_bytes, then in the validation's resource.
    */
    std::array<std::byte, name_inline_bytes> name_buffer_{};
    std::pmr::monotonic_buffer_resource name_arena_;
    json_resource name_json_;
    boost::json::value name_;
    machine_options options_;
    inline_stack<frame, 32> frames_;
    inline_stack<path_token, 64> instance_path_;
    inline_stack<path_token, 64> evaluation_path_;
    /** The dynamic scope: the resources with a dynamic anchor being applied, outermost first. */
    inline_stack<ir::resource_id, 16> scope_;
    /** What the frames in the scope of an `unevaluated*` evaluated, and did not take back. */
    inline_stack<evaluated_mark, 16> marks_;
    /** The names an applicator's error lists, each one's on top of its children's. */
    inline_stack<std::string_view, 8> names_;
    /** For `loop_properties`, which keyword each of its names belongs to, and @ref evaluated_bit.
     */
    inline_stack<std::uint8_t, 8> name_kinds_;
    /**
     The indices an error lists, two equal items or the passing alternatives of `oneOf`, or the
     annotation of `contains`.
    */
    inline_stack<std::size_t, 8> indices_;
    /** The documents a `contentSchema` is being applied to, and those the sink's errors point into.
     */
    document_stack documents_;
    /** A child past the depth limit, delivered as failed at the next step. */
    std::optional<bool> pending_;
    /** Whether the run reached a limit. */
    bool limited_ = false;
    /** Whether it was its own budget, at which it ended. */
    bool out_of_work_ = false;
    /** Whether the instance's weight is in the budget. */
    bool weighed_ = false;
    /** The instance of the run. */
    const boost::json::value* root_ = nullptr;
    /** The first unsupported number used during a meta-schema check. */
    number_fault number_fault_;
    /** What a user keyword answered in place of a verdict. */
    std::optional<user_fault> user_fault_;
    /** The limits' errors recorded and not discarded. */
    std::uint64_t kept_limits_ = 0;
    /** With `report_limit`, the first one. */
    std::optional<limit_error> first_limit_;
    /** The copy of `name_` the sink's records point to, or null until one needs it. */
    const boost::json::value* kept_name_ = nullptr;
    /** The steps so far (work.hpp), and the most the run may take. */
    std::uint64_t steps_ = 0;
    std::uint64_t budget_;
    std::uint64_t next_applicator_ = 0;
    std::pmr::string instance_location_;
    std::pmr::string keyword_location_;
    std::pmr::string absolute_location_;
    std::pmr::string pointer_;
};

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_VM_MACHINE_HPP
