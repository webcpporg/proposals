// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The default regex policy: Boost.Regex 1.92, header-only and unmodified, over code points with
 ECMA-262's semantics, a pattern written by an emitter over lexical's walk, searched with a step
 budget.

 @see "Regular expressions", in the guide.
*/
#ifndef WEBCPP_JSON_SCHEMA_REGEX_BOOST_REGEX_HPP
#define WEBCPP_JSON_SCHEMA_REGEX_BOOST_REGEX_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/memory/resource.hpp>
#include <webcpp/json_schema/detail/regex/boost_emitter.hpp>
#include <webcpp/json_schema/detail/regex/boost_regex_table.hpp>
#include <webcpp/json_schema/detail/regex/walk_work.hpp>
#include <webcpp/json_schema/regex/ecma262_traits.hpp>
#include <webcpp/json_schema/regex/regex_policy.hpp>

#include <webcpp/lexical/regex/walk.hpp>

#include <boost/regex.hpp>
#include <boost/system/result.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <memory_resource>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace webcpp::json_schema {

namespace detail::regex {

/** The steps of a search's budget: a base, and some per byte of the text, so that a linear match
    on a long text (about 6 steps a code point for `^[a-z]+$`) never reaches it. */
inline constexpr std::uint64_t default_steps = 10'000'000;
/** The steps per byte of the text added to the base. */
inline constexpr std::uint64_t steps_per_byte = 64;

/** The steps a search of `text` may spend: the budget given, or the default for 0. */
constexpr std::uint64_t steps_for(std::size_t budget, std::size_t text_size) noexcept {
    return budget != 0 ? budget : default_steps + (steps_per_byte * text_size);
}

/**
 The steps of a compile of `text`, for which `written` was fed: the walk's, and what the emitter
 wrote and folded. The text it writes for Boost, not the pattern's length, is what Boost reads.

 Measured natively at -O2 over 20 shapes of pattern up to 16,000 bytes: a step of the validation is
 1 to 165 ns.
*/
template <class Allocator>
std::uint64_t compile_steps(std::string_view text,
                            const boost_emitter<Allocator>& written) noexcept {
    constexpr std::uint64_t code_points_written = 2;  // in a step of the validation
    constexpr std::uint64_t code_points_folded = 4;
    return regex_steps_per_step * (least_compile_work + walk_work(text, text.size()) +
                                   (written.text().size() / code_points_written) +
                                   (written.folded() / code_points_folded));
}

/** What a search has left to spend. */
struct step_budget {
    /** The steps left. */
    std::uint64_t left = 0;
    /** Whether a step was asked for with none left: the search ended at the budget. */
    bool spent = false;
};

/**
 A bidirectional iterator over well-formed UTF-8 that yields code points and spends a step of the
 search's budget on each operation; once the budget is spent, every iterator of the search
 compares equal to every other, so each state of Boost's matcher finds itself at the end of the
 text and fails, and the search ends.
*/
class code_point_iterator {
public:
    /** Bidirectional: Boost's matcher steps back over a lookbehind. */
    using iterator_category = std::bidirectional_iterator_tag;
    /** A code point. */
    using value_type = char32_t;
    /** A distance in code points. */
    using difference_type = std::ptrdiff_t;
    /** No pointer: a code point is decoded, never stored. */
    using pointer = const char32_t*;
    /** The code point, by value. */
    using reference = char32_t;

    /** An iterator of no text, which Boost's results default-construct. */
    code_point_iterator() noexcept = default;

    /** An iterator at `at`, spending `budget`'s steps. */
    code_point_iterator(const char* at, step_budget* budget) noexcept : at_(at), budget_(budget) {}

    /** The code point that starts here, decoded; a step. */
    char32_t operator*() const noexcept {
        spend();
        const auto byte = [this](std::size_t i) noexcept {
            return static_cast<char32_t>(static_cast<unsigned char>(at_[i]));
        };
        const char32_t lead = byte(0);
        if (lead < 0x80) {
            return lead;
        }
        if ((lead & 0xE0U) == 0xC0U) {
            return ((lead & 0x1FU) << 6U) | (byte(1) & 0x3FU);
        }
        if ((lead & 0xF0U) == 0xE0U) {
            return ((lead & 0x0FU) << 12U) | ((byte(1) & 0x3FU) << 6U) | (byte(2) & 0x3FU);
        }
        return ((lead & 0x07U) << 18U) | ((byte(1) & 0x3FU) << 12U) | ((byte(2) & 0x3FU) << 6U) |
               (byte(3) & 0x3FU);
    }

    /** Moves to the next code point; a step. */
    code_point_iterator& operator++() noexcept {
        spend();
        const auto lead = static_cast<unsigned char>(*at_);
        std::size_t n = 4;
        if (lead < 0x80) {
            n = 1;
        } else if ((lead & 0xE0U) == 0xC0U) {
            n = 2;
        } else if ((lead & 0xF0U) == 0xE0U) {
            n = 3;
        }
        at_ += n;
        return *this;
    }

    /** Moves to the next code point, and returns where it was; a step. */
    code_point_iterator operator++(int) noexcept {
        code_point_iterator before = *this;
        ++*this;
        return before;
    }

    /** Moves to the code point before; a step. */
    code_point_iterator& operator--() noexcept {
        spend();
        do {
            --at_;
        } while ((static_cast<unsigned char>(*at_) & 0xC0U) == 0x80U);
        return *this;
    }

    /** Moves to the code point before, and returns where it was; a step. */
    code_point_iterator operator--(int) noexcept {
        code_point_iterator before = *this;
        --*this;
        return before;
    }

    /** Whether two iterators are at one place, or the budget is spent; a step. */
    friend bool operator==(const code_point_iterator& a, const code_point_iterator& b) noexcept {
        if (a.budget_ != nullptr) {
            a.spend();
            if (a.budget_->spent) {
                return true;
            }
        }
        return a.at_ == b.at_;
    }

private:
    void spend() const noexcept {
        if (budget_ != nullptr && !budget_->spent) {
            if (budget_->left == 0) {
                budget_->spent = true;
            } else {
                --budget_->left;
            }
        }
    }

    const char* at_ = nullptr;
    step_budget* budget_ = nullptr;
};

}  // namespace detail::regex

/**
 The default regex policy: Boost.Regex 1.92 over code points, with @ref ecma262_traits.

 lexical's walk feeds an emitter that writes the pattern in Boost's Perl syntax with ECMA-262's
 semantics, or refuses, as `errc::unsupported_regex`, what Boost runs otherwise: a lookbehind of
 variable width but its leftmost quantifier, a group of alternatives of different widths inside
 a lookbehind, a counted group inside a lookbehind too long to write out or counted 0 around a
 capture, a backreference inside a lookbehind or into a quantified group, two groups of one name,
 or a finite quantifier bound outside Boost's range.

 A search spends a step budget, and ends as `match_result::limit` when it is spent.

 Its compiled program and its backtracking stack are allocated by Boost.Regex through the global
 `operator new`, within the ceilings the guide states; the emitter's text and a search's results
 go through the given allocators.

 @see "Regular expressions", in the guide.
*/
struct boost_regex {
    /**
     Time (the step budget) and stack (Boost's matcher is not recursive), always; heap, Boost's
     block cap of `/webcpp//boost_regex`, only with exceptions.

     A repeat of alternatives that may backtrack, `^(?:a|ab)*$`, keeps a state per code point, about
     100 bytes, so on a long text the cap comes before the budget; Boost then raises `error_stack`,
     which a build with exceptions answers `limit`, and a build without them cannot catch: there the
     backend is "dangerous: unbounded".
    */
    static constexpr regex_engine_limits limits{
        .time = true,
#ifdef WEBCPP_JSON_SCHEMA_NO_EXCEPTIONS
        .heap = false,
#else
        .heap = true,
#endif
        .stack = true,
    };

    /** Shared: a compiled pattern is searched from any thread; the traits read no locale and
        Boost's block cache is configured by `/webcpp//boost_regex`. */
    static constexpr regex_thread_safety threading{
        .strategy = regex_threading::shared,
        .proven = true,
    };

    /** The table the conformance test measured and committed. */
    static constexpr feature_table features = detail::regex::boost_regex_table;

    /**
     The emitter a walk feeds, when the compiler walks once for the features and the text.

     @tparam Allocator The schema's allocator, which holds the text written.
    */
    template <class Allocator>
    using emitter = detail::regex::boost_emitter<Allocator>;

    /**
     A compiled pattern: Boost's program, and the step budget of its searches.

     @tparam Allocator The schema's allocator, which the program does not use (Boost.Regex
     allocates through the global `operator new`).
    */
    template <class Allocator>
    class compiled {
    public:
        /**
         A pattern of `program`, which the emitter wrote: a copy shares Boost's program.

         @param program Boost's program.
         @param step_budget The step budget of its searches; 0 for the default.
        */
        compiled(const boost::basic_regex<char32_t, ecma262_traits>& program,
                 std::size_t step_budget)
            : program_(program), step_budget_(step_budget) {}

        /**
         Boost's program.

         @return The program, which lives as long as this pattern.
        */
        [[nodiscard]] const boost::basic_regex<char32_t, ecma262_traits>& program() const noexcept {
            return program_;
        }

        /**
         The step budget of a search: 0 for the default.

         @return The budget, as it was given.
        */
        [[nodiscard]] std::size_t step_budget() const noexcept { return step_budget_; }

    private:
        boost::basic_regex<char32_t, ecma262_traits> program_;
        std::size_t step_budget_;
    };

    /**
     Compiles what an emitter wrote, or its refusal.

     @tparam Allocator The schema's allocator.
     @param written The emitter, fed by a whole walk of a valid pattern.
     @param step_budget The step budget of its searches; 0 for the default.
     @return The pattern, or the reason it is refused.
    */
    template <class Allocator>
    static boost::system::result<compiled<Allocator>> compile_emitted(
        const emitter<Allocator>& written, const Allocator& /*allocator*/,
        std::size_t step_budget) {
        if (written.refusal()) {
            return written.refusal();
        }
        namespace constants = boost::regex_constants;
        const auto& text = written.text();
        boost::basic_regex<char32_t, ecma262_traits> program;
        // Boost's flags are an enumeration of int, combined as Boost documents them.
        // NOLINTBEGIN(bugprone-signed-bitwise)
        constexpr auto flags =
            constants::perl | constants::no_except | constants::no_mod_m | constants::no_mod_s;
        // NOLINTEND(bugprone-signed-bitwise)
        program.assign(text.data(), text.data() + text.size(), flags);
        if (program.status() != 0) {
            return make_error_code(detail::regex::boost_refusal::boost_refused);
        }
        return compiled<Allocator>(program, step_budget);
    }

    /**
     Compiles `text`, which lexical's walk judges valid, through the emitter: of any length, its
     groups nested up to lexical's ceiling, since the caller's limits judged it before.

     @tparam Allocator The schema's allocator: the emitter's text and its scratch.
     @param text The pattern.
     @param allocator The schema's allocator.
     @param step_budget The step budget of its searches; 0 for the default.
     @return The pattern, or the reason it is refused.
    */
    template <class Allocator>
    static boost::system::result<compiled<Allocator>> compile(std::string_view text,
                                                              const Allocator& allocator,
                                                              std::size_t step_budget) {
        std::uint64_t taken = 0;
        return compile(text, allocator, step_budget, taken);
    }

    /**
     Compiles `text` as the compile without `taken` does, and says what it cost, for the budget of a
     validation whose search needs a copy of the pattern (`pool`, `per_thread_copy`).

     @tparam Allocator The schema's allocator: the emitter's text and its scratch.
     @param text The pattern.
     @param allocator The schema's allocator.
     @param step_budget The step budget of its searches; 0 for the default.
     @param taken The steps the compile took, in the unit of a search's.
     @return The pattern, or the reason it is refused.
    */
    template <class Allocator>
    static boost::system::result<compiled<Allocator>> compile(std::string_view text,
                                                              const Allocator& allocator,
                                                              std::size_t step_budget,
                                                              std::uint64_t& taken) {
        using facts_allocator =
            std::allocator_traits<Allocator>::template rebind_alloc<lexical::ecma262::group_facts>;
        std::vector<lexical::ecma262::group_facts, facts_allocator> scratch(
            lexical::ecma262::capturing_groups(text), facts_allocator(allocator));
        emitter<Allocator> written(text, allocator);
        // The caller's limits have judged the pattern: the widest lexical has, never its defaults.
        const lexical::ecma262::limits widest{
            .max_length = text.size(),
            .max_nesting = lexical::ecma262::limits::nesting_ceiling,
        };
        const lexical::ecma262::walk_result walked =
            lexical::ecma262::walk(text, written, scratch, widest);
        taken = detail::regex::compile_steps(text, written);
        if (walked.verdict != lexical::ecma262::verdict::valid) {
            return make_error_code(detail::regex::boost_refusal::boost_refused);
        }
        return compile_emitted(written, allocator, step_budget);
    }

    /**
     Searches `text`, well-formed UTF-8, its results on the stack up to
     `detail::regex_inline_bytes`, then in the validation's allocator.

     @tparam Allocator The schema's allocator.
     @tparam ValidationAlloc The validation's allocator.
     @param re The pattern.
     @param text The text.
     @param allocator The validation's allocator.
     @return Found, not found, or a limit when the budget is spent; with exceptions, Boost's own
     limits (`error_stack`, `error_complexity`) are answered `limit` too.
     @throws std::bad_alloc When the allocator or the global `operator new` throws it; without
     exceptions, the program ends.
    */
    template <class Allocator, class ValidationAlloc>
    static match_result search(const compiled<Allocator>& re, std::string_view text,
                               const ValidationAlloc& allocator) {
        std::uint64_t taken = 0;
        return search(re, text, allocator, taken);
    }

    /**
     Searches `text` as the search without `taken` does, and says what it cost, for the budget of a
     validation.

     @tparam Allocator The schema's allocator.
     @tparam ValidationAlloc The validation's allocator.
     @param re The pattern.
     @param text The text.
     @param allocator The validation's allocator.
     @param taken The steps the search took, of its step budget's unit.
     @return Found, not found, or a limit, as the search without `taken`.
     @throws std::bad_alloc When the allocator or the global `operator new` throws it; without
     exceptions, the program ends.
    */
    template <class Allocator, class ValidationAlloc>
    static match_result search(const compiled<Allocator>& re, std::string_view text,
                               const ValidationAlloc& allocator, std::uint64_t& taken) {
        detail::regex::step_budget budget{
            .left = detail::regex::steps_for(re.step_budget(), text.size()),
        };
        const std::uint64_t whole = budget.left;
        const match_result found = search_within(re, text, allocator, budget);
        taken = budget.spent ? whole : whole - budget.left;
        return found;
    }

private:
    /** Searches `text`, taking the steps from `budget`. */
    template <class Allocator, class ValidationAlloc>
    static match_result search_within(const compiled<Allocator>& re, std::string_view text,
                                      const ValidationAlloc& allocator,
                                      detail::regex::step_budget& budget) {
        using iterator = detail::regex::code_point_iterator;
        // The iterators are bounded by the text's size: no terminator is read.
        const char* const begin = std::to_address(text.begin());
        const iterator first(begin, &budget);
        const iterator last(begin + text.size(), &budget);
        detail::resource_of<ValidationAlloc> upstream(allocator);
        // Uninitialized on purpose: the monotonic resource writes before it reads.
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init)
        std::array<std::byte, detail::regex_inline_bytes> buffer;
        std::pmr::monotonic_buffer_resource local(buffer.data(), buffer.size(), &upstream.get());
        using results_allocator = std::pmr::polymorphic_allocator<boost::sub_match<iterator>>;
        boost::match_results<iterator, results_allocator> m{results_allocator(&local)};
        bool found = false;
#ifndef WEBCPP_JSON_SCHEMA_NO_EXCEPTIONS
        try {
            found = boost::regex_search(first, last, m, re.program(), boost::match_default);
        } catch (const std::runtime_error&) {
            // boost::regex_error: error_stack or error_complexity, Boost's own caps.
            return match_result::limit;
        }
#else
        found = boost::regex_search(first, last, m, re.program(), boost::match_default);
#endif
        if (budget.spent) {
            return match_result::limit;
        }
        return found ? match_result::found : match_result::not_found;
    }
};

}  // namespace webcpp::json_schema

#endif  // WEBCPP_JSON_SCHEMA_REGEX_BOOST_REGEX_HPP
