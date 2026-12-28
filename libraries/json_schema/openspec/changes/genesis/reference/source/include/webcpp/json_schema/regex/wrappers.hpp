// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 Wrappers that give a regex policy a thread strategy it lacks: one search at a time, a pool of
 copies, or a copy per thread, each copy compiled again from the pattern's text.

 @see "Regular expressions", in the guide.
*/
#ifndef WEBCPP_JSON_SCHEMA_REGEX_WRAPPERS_HPP
#define WEBCPP_JSON_SCHEMA_REGEX_WRAPPERS_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/regex/regex_policy.hpp>

#include <boost/system/result.hpp>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace webcpp::json_schema {

namespace detail::regex {

// A target whose standard library has no threads (wasm32-wasip2 without its threads model)
// has no std::mutex, and no second thread to exclude.
#if defined(_LIBCPP_HAS_NO_THREADS) || (defined(_LIBCPP_HAS_THREADS) && !_LIBCPP_HAS_THREADS)
/** A lock that excludes nothing, on a target with one thread. */
struct mutex {
    void lock() noexcept {}

    void unlock() noexcept {}
};
#else
/** The lock of the wrappers. */
using std::mutex;
#endif

/** A string of `char` in `Allocator` rebound. */
template <class Allocator>
using text_in =
    std::basic_string<char, std::char_traits<char>,
                      typename std::allocator_traits<Allocator>::template rebind_alloc<char>>;

}  // namespace detail::regex

/**
 A policy whose searches run one at a time, behind one mutex for every pattern of `R`, so that
 neither a compiled pattern nor `R`'s engine's global state is ever reached by two threads at once.

 Reported "serialised", and proven by construction.

 @tparam R The policy wrapped.
 @see "Regular expressions", in the guide.
*/
template <class R>
struct serialised {
    /** `R`'s limits. */
    static constexpr regex_engine_limits limits = R::limits;
    /** One search at a time: proven, since nothing runs beside it. */
    static constexpr regex_thread_safety threading{
        .strategy = regex_threading::serialised,
        .proven = true,
    };
    /** `R`'s table. */
    static constexpr feature_table features = R::features;

    /**
     A compiled pattern: `R`'s.

     @tparam Allocator The schema's allocator.
    */
    template <class Allocator>
    class compiled {
    public:
        /** `R`'s compiled pattern. */
        using inner_type = R::template compiled<Allocator>;

        /**
         A pattern that holds `inner`.

         @param inner `R`'s pattern.
        */
        explicit compiled(inner_type inner) : inner_(std::move(inner)) {}

        /**
         `R`'s pattern.

         @return The pattern, which lives as long as this one.
        */
        [[nodiscard]] const inner_type& inner() const noexcept { return inner_; }

    private:
        inner_type inner_;
    };

    /**
     Compiles `text` with `R`, under the lock: `R`'s compile may reach its global state too.

     @tparam Allocator The schema's allocator.
     @param text The pattern.
     @param allocator The schema's allocator.
     @param step_budget The step budget of its searches; 0 for `R`'s default.
     @return The pattern, or `R`'s reason to refuse it.
    */
    template <class Allocator>
    static boost::system::result<compiled<Allocator>> compile(std::string_view text,
                                                              const Allocator& allocator,
                                                              std::size_t step_budget) {
        std::uint64_t taken = 0;
        return compile(text, allocator, step_budget, taken);
    }

    /**
     Compiles `text` with `R`, under the lock, and says what the compile cost.

     @tparam Allocator The schema's allocator.
     @param text The pattern.
     @param allocator The schema's allocator.
     @param step_budget The step budget of its searches; 0 for `R`'s default.
     @param taken The steps `R` says the compile took, or those of the pattern's bytes when it does
     not say.
     @return The pattern, or `R`'s reason to refuse it.
    */
    template <class Allocator>
    static boost::system::result<compiled<Allocator>> compile(std::string_view text,
                                                              const Allocator& allocator,
                                                              std::size_t step_budget,
                                                              std::uint64_t& taken) {
        const std::scoped_lock hold(lock());
        auto inner = detail::counted_compile<R>(text, allocator, step_budget, taken);
        if (!inner) {
            return inner.error();
        }
        return compiled<Allocator>(std::move(*inner));
    }

    /**
     Searches `text` with `R`, under the lock.

     @tparam Allocator The schema's allocator.
     @tparam ValidationAlloc The validation's allocator.
     @param re The pattern.
     @param text The text, well-formed UTF-8.
     @param allocator The validation's allocator.
     @return `R`'s answer.
    */
    template <class Allocator, class ValidationAlloc>
    static match_result search(const compiled<Allocator>& re, std::string_view text,
                               const ValidationAlloc& allocator) {
        std::uint64_t taken = 0;
        return search(re, text, allocator, taken);
    }

    /**
     Searches `text` with `R`, under the lock, and says what the search cost.

     @tparam Allocator The schema's allocator.
     @tparam ValidationAlloc The validation's allocator.
     @param re The pattern.
     @param text The text, well-formed UTF-8.
     @param allocator The validation's allocator.
     @param taken The steps `R` says the search took, or the text's bytes when it does not say.
     @return `R`'s answer.
    */
    template <class Allocator, class ValidationAlloc>
    static match_result search(const compiled<Allocator>& re, std::string_view text,
                               const ValidationAlloc& allocator, std::uint64_t& taken) {
        const std::scoped_lock hold(lock());
        return detail::counted_search<R>(re.inner(), text, allocator, taken);
    }

private:
    /** The one lock of `R`'s patterns. */
    static detail::regex::mutex& lock() noexcept {
        static detail::regex::mutex one;
        return one;
    }
};

/**
 A policy whose patterns are compiled `Size` times at schema compile, each search borrowing a free
 copy; when every copy is busy, the search compiles one of its own in the validation's allocator,
 so it never waits and never reaches the schema's allocator, which a validation must not touch.

 Reported "pool": proven when `R`'s engine has no global state the threads test finds racing, as
 the program states by deriving and naming `threading` again.

 @tparam R The policy wrapped.
 @tparam Size The copies compiled at schema compile; at least 1.
 @see "Regular expressions", in the guide.
*/
template <class R, std::size_t Size = 4>
struct pool {
    static_assert(Size >= 1, "a pool holds a copy at least");

    /** `R`'s limits. */
    static constexpr regex_engine_limits limits = R::limits;
    /** A pool, unproven until the program's threads test proves it. */
    static constexpr regex_thread_safety threading{
        .strategy = regex_threading::pool,
        .proven = false,
    };
    /** `R`'s table. */
    static constexpr feature_table features = R::features;

    /**
     A compiled pattern: its text, its budget, and `Size` copies with a free list under a lock.

     @tparam Allocator The schema's allocator.
    */
    template <class Allocator>
    class compiled {
    public:
        /** The copy `R` compiles. */
        using copy = R::template compiled<Allocator>;

        /**
         A pattern of `text`, its copies to be added.

         @param text The pattern.
         @param allocator The schema's allocator.
         @param step_budget The step budget of its searches; 0 for `R`'s default.
        */
        compiled(std::string_view text, const Allocator& allocator, std::size_t step_budget)
            : state_(std::allocate_shared<state>(allocator, text, allocator, step_budget)) {}

        /**
         Adds a copy, at schema compile.

         @param c The copy.
        */
        void add(copy c) { state_->copies.push_back(std::move(c)); }

        /**
         The text.

         @return The pattern's text, which lives as long as the pattern.
        */
        [[nodiscard]] std::string_view text() const noexcept { return state_->text; }

        /**
         The step budget.

         @return The budget, as it was given.
        */
        [[nodiscard]] std::size_t step_budget() const noexcept { return state_->step_budget; }

        /**
         Takes a free copy.

         @return The copy's index, to be given back, or nothing when every copy is busy.
        */
        [[nodiscard]] std::optional<std::size_t> take() const {
            const std::scoped_lock hold(state_->lock);
            for (std::size_t i = 0; i < state_->copies.size(); ++i) {
                if (!state_->busy[i]) {
                    state_->busy[i] = true;
                    return i;
                }
            }
            return std::nullopt;
        }

        /**
         The copy `i`, taken.

         @param i The index `take` gave.
         @return The copy.
        */
        [[nodiscard]] const copy& at(std::size_t i) const noexcept { return state_->copies[i]; }

        /**
         Gives the copy `i` back.

         @param i The index `take` gave.
        */
        void give_back(std::size_t i) const {
            const std::scoped_lock hold(state_->lock);
            state_->busy[i] = false;
        }

    private:
        struct state {
            state(std::string_view t, const Allocator& allocator, std::size_t budget)
                : text(t, allocator), copies(allocator), step_budget(budget) {}

            detail::regex::text_in<Allocator> text;
            std::vector<copy,
                        typename std::allocator_traits<Allocator>::template rebind_alloc<copy>>
                copies;
            std::array<bool, Size> busy{};
            std::size_t step_budget;
            detail::regex::mutex lock;
        };

        // Shared, so that the pattern moves with the plan's table while its lock stays put.
        std::shared_ptr<state> state_;
    };

    /**
     Compiles `text` `Size` times with `R`, in the schema's allocator.

     @tparam Allocator The schema's allocator.
     @param text The pattern.
     @param allocator The schema's allocator.
     @param step_budget The step budget of its searches; 0 for `R`'s default.
     @return The pattern, or `R`'s reason to refuse it.
    */
    template <class Allocator>
    static boost::system::result<compiled<Allocator>> compile(std::string_view text,
                                                              const Allocator& allocator,
                                                              std::size_t step_budget) {
        std::uint64_t taken = 0;
        return compile(text, allocator, step_budget, taken);
    }

    /**
     Compiles `text` as the compile without `taken` does, and says what it cost.

     @tparam Allocator The schema's allocator.
     @param text The pattern.
     @param allocator The schema's allocator.
     @param step_budget The step budget of its searches; 0 for `R`'s default.
     @param taken The steps `R` says the compiles took, or those of the pattern's bytes when it does
     not say.
     @return The pattern, or `R`'s reason to refuse it.
    */
    template <class Allocator>
    static boost::system::result<compiled<Allocator>> compile(std::string_view text,
                                                              const Allocator& allocator,
                                                              std::size_t step_budget,
                                                              std::uint64_t& taken) {
        taken = 0;
        compiled<Allocator> re(text, allocator, step_budget);
        for (std::size_t i = 0; i < Size; ++i) {
            std::uint64_t compiling = 0;
            auto c = detail::counted_compile<R>(text, allocator, step_budget, compiling);
            taken += compiling;
            if (!c) {
                return c.error();
            }
            re.add(std::move(*c));
        }
        return re;
    }

    /**
     Searches `text` with a free copy, or, when none is, with a copy compiled for this search in
     the validation's allocator.

     @tparam Allocator The schema's allocator.
     @tparam ValidationAlloc The validation's allocator.
     @param re The pattern.
     @param text The text, well-formed UTF-8.
     @param allocator The validation's allocator.
     @return `R`'s answer, or a limit when `R` refuses the copy compiled for this search.
    */
    template <class Allocator, class ValidationAlloc>
    static match_result search(const compiled<Allocator>& re, std::string_view text,
                               const ValidationAlloc& allocator) {
        std::uint64_t taken = 0;
        return search(re, text, allocator, taken);
    }

    /**
     Searches `text` as the search without `taken` does, and says what the search cost.

     @tparam Allocator The schema's allocator.
     @tparam ValidationAlloc The validation's allocator.
     @param re The pattern.
     @param text The text, well-formed UTF-8.
     @param allocator The validation's allocator.
     @param taken The steps `R` says the search took, or the text's bytes when it does not say, and
     those of the compile when the search needed one.
     @return `R`'s answer, or a limit when `R` refuses the copy compiled for this search.
    */
    template <class Allocator, class ValidationAlloc>
    static match_result search(const compiled<Allocator>& re, std::string_view text,
                               const ValidationAlloc& allocator, std::uint64_t& taken) {
        if (const loan<Allocator> lent(re); lent.index) {
            return detail::counted_search<R>(re.at(*lent.index), text, allocator, taken);
        }
        std::uint64_t compiling = 0;
        auto own = detail::counted_compile<R>(re.text(), allocator, re.step_budget(), compiling);
        // The text compiled at schema compile; a refusal now is the allocator's.
        const match_result found =
            own ? detail::counted_search<R>(*own, text, allocator, taken) : match_result::limit;
        taken += compiling;
        return found;
    }

private:
    /** A copy borrowed for one search, given back when the search ends, by a throw too. */
    template <class Allocator>
    struct loan {
        explicit loan(const compiled<Allocator>& from) : re(from), index(from.take()) {}

        loan(const loan&) = delete;
        loan& operator=(const loan&) = delete;

        ~loan() {
            if (index) {
                re.give_back(*index);
            }
        }

        const compiled<Allocator>& re;
        const std::optional<std::size_t> index;
    };
};

/**
 A policy whose every thread searches its own copy, compiled again from the text on the thread's
 first search of the pattern and kept in a cache of the thread, of `Slots` copies, the least
 recently used replaced.

 The cache is the thread's, so its copies are allocated on the program's
 heap, never in the schema's allocator nor the validation's; each pattern has an identity never
 reused, so a copy is never taken for another pattern. Reported "per_thread_copy": proven when
 `R`'s engine has no global state the threads test finds racing, as the program states by
 deriving and naming `threading` again.

 A thread whose validations search more patterns than `Slots`, one after another, compiles a copy
 for each search: `Slots` is best no fewer than the patterns of the program's schemas.

 @tparam R The policy wrapped.
 @tparam Slots The copies a thread keeps.
 @see "Regular expressions", in the guide.
*/
template <class R, std::size_t Slots = 8>
struct per_thread_copy {
    static_assert(Slots >= 1, "a thread keeps a copy at least");

    /** `R`'s limits. */
    static constexpr regex_engine_limits limits = R::limits;
    /** A copy per thread, unproven until the program's threads test proves it. */
    static constexpr regex_thread_safety threading{
        .strategy = regex_threading::per_thread_copy,
        .proven = false,
    };
    /** `R`'s table. */
    static constexpr feature_table features = R::features;

    /**
     A compiled pattern: its text, its budget, `R`'s pattern for the thread that compiled it, and
     its identity.

     @tparam Allocator The schema's allocator.
    */
    template <class Allocator>
    class compiled {
    public:
        /**
         A pattern of `text`.

         @param text The pattern.
         @param allocator The schema's allocator.
         @param step_budget The step budget of its searches; 0 for `R`'s default.
        */
        compiled(std::string_view text, const Allocator& allocator, std::size_t step_budget)
            : text_(text, allocator), step_budget_(step_budget), identity_(next_identity()) {}

        /**
         The text.

         @return The pattern's text, which lives as long as the pattern.
        */
        [[nodiscard]] std::string_view text() const noexcept { return text_; }

        /**
         The step budget.

         @return The budget, as it was given.
        */
        [[nodiscard]] std::size_t step_budget() const noexcept { return step_budget_; }

        /**
         The identity, which no other pattern of the program has.

         @return The identity.
        */
        [[nodiscard]] std::uint64_t identity() const noexcept { return identity_; }

    private:
        static std::uint64_t next_identity() noexcept {
            static std::atomic<std::uint64_t> next{1};
            return next.fetch_add(1, std::memory_order_relaxed);
        }

        detail::regex::text_in<Allocator> text_;
        std::size_t step_budget_;
        std::uint64_t identity_;
    };

    /**
     Checks that `R` compiles `text`, and keeps the text.

     @tparam Allocator The schema's allocator.
     @param text The pattern.
     @param allocator The schema's allocator.
     @param step_budget The step budget of its searches; 0 for `R`'s default.
     @return The pattern, or `R`'s reason to refuse it.
    */
    template <class Allocator>
    static boost::system::result<compiled<Allocator>> compile(std::string_view text,
                                                              const Allocator& allocator,
                                                              std::size_t step_budget) {
        std::uint64_t taken = 0;
        return compile(text, allocator, step_budget, taken);
    }

    /**
     Checks that `R` compiles `text`, keeps the text, and says what the compile cost.

     @tparam Allocator The schema's allocator.
     @param text The pattern.
     @param allocator The schema's allocator.
     @param step_budget The step budget of its searches; 0 for `R`'s default.
     @param taken The steps `R` says the compile took, or those of the pattern's bytes when it does
     not say.
     @return The pattern, or `R`'s reason to refuse it.
    */
    template <class Allocator>
    static boost::system::result<compiled<Allocator>> compile(std::string_view text,
                                                              const Allocator& allocator,
                                                              std::size_t step_budget,
                                                              std::uint64_t& taken) {
        if (const auto checked = detail::counted_compile<R>(text, allocator, step_budget, taken);
            !checked) {
            return checked.error();
        }
        return compiled<Allocator>(text, allocator, step_budget);
    }

    /**
     Searches `text` with the thread's copy, compiled on the thread's first search of the pattern.

     @tparam Allocator The schema's allocator.
     @tparam ValidationAlloc The validation's allocator.
     @param re The pattern.
     @param text The text, well-formed UTF-8.
     @param allocator The validation's allocator.
     @return `R`'s answer, or a limit when `R` refuses the thread's copy.
    */
    template <class Allocator, class ValidationAlloc>
    static match_result search(const compiled<Allocator>& re, std::string_view text,
                               const ValidationAlloc& allocator) {
        std::uint64_t taken = 0;
        return search(re, text, allocator, taken);
    }

    /**
     Searches `text` with the thread's copy, and says what the search cost.

     @tparam Allocator The schema's allocator.
     @tparam ValidationAlloc The validation's allocator.
     @param re The pattern.
     @param text The text, well-formed UTF-8.
     @param allocator The validation's allocator.
     @param taken The steps `R` says the search took, or the text's bytes when it does not say, and
     those of the compile when the search needed one.
     @return `R`'s answer, or a limit when `R` refuses the thread's copy.
    */
    template <class Allocator, class ValidationAlloc>
    static match_result search(const compiled<Allocator>& re, std::string_view text,
                               const ValidationAlloc& allocator, std::uint64_t& taken) {
        std::uint64_t compiling = 0;
        const copy* c = cached(re, compiling);
        const match_result found = c != nullptr
                                       ? detail::counted_search<R>(*c, text, allocator, taken)
                                       : match_result::limit;
        taken += compiling;
        return found;
    }

private:
    /** A thread's copy, on the program's heap. */
    using copy = R::template compiled<std::allocator<std::byte>>;

    struct slot {
        std::uint64_t identity = 0;
        std::uint64_t used = 0;
        std::optional<copy> pattern;
    };

    /** The thread's copy of `re`, compiled when the thread has none, in the steps `compiling`; null
        when `R` refuses. */
    template <class Allocator>
    static const copy* cached(const compiled<Allocator>& re, std::uint64_t& compiling) {
        thread_local std::array<slot, Slots> slots{};
        thread_local std::uint64_t clock = 0;
        ++clock;
        slot* oldest = slots.data();
        for (slot& s : slots) {
            if (s.identity == re.identity() && s.pattern.has_value()) {
                s.used = clock;
                return &*s.pattern;
            }
            if (s.used < oldest->used) {
                oldest = &s;
            }
        }
        auto fresh = detail::counted_compile<R>(re.text(), std::allocator<std::byte>(),
                                                re.step_budget(), compiling);
        if (!fresh) {
            return nullptr;
        }
        oldest->pattern.emplace(std::move(*fresh));
        oldest->identity = re.identity();
        oldest->used = clock;
        return &*oldest->pattern;
    }
};

}  // namespace webcpp::json_schema

#endif  // WEBCPP_JSON_SCHEMA_REGEX_WRAPPERS_HPP
