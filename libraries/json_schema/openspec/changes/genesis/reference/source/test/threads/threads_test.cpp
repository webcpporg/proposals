// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The threads test of the regex backends (spec: "The threads test of a regex backend"): eight
// threads search shared compiled patterns while another changes the global locale, each answer
// checked against the one a single thread gave first. It runs under ThreadSanitizer and under
// AddressSanitizer in the own lanes threads-tsan and threads-asan, which pass when neither
// sanitizer reports. Boost's searches here reach its block cache (backtracking past one block),
// its traits' class lookups, case folding and backreferences; the serialised, pool and
// per-thread wrappers run the same searches.

#include <webcpp/json_schema/regex/boost_regex.hpp>
#include <webcpp/json_schema/regex/wrappers.hpp>

#include <boost/core/lightweight_test.hpp>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdio>
#include <locale>
#include <memory_resource>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace js = webcpp::json_schema;
using heap = std::allocator<std::byte>;

namespace {

constexpr std::size_t searching_threads = 8;
constexpr std::size_t rounds = 6;
/** A step budget that ends the runaway searches soon, as `limit`, under the sanitizers' cost. */
constexpr std::size_t step_budget = 200'000;

/** Patterns that reach the traits' classes and folding, backreferences, lookarounds and deep
    backtracking, which takes Boost's backtracking stack past one block, through its cache. */
constexpr std::array<std::string_view, 10> patterns{
    "^[a-z]+$", "^\\p{L}+\\d*$", "(?i:^[\\u0370-\\u03ff]+$)", "\\bword\\b", "^(a)\\1*b$",
    "(?<=x)y",  "^(?:a|ab)*c$",  "^(?:(?:a+)+)+b$",           "(?i:\\W)",   "^[^\\P{Lu}]+$",
};

/** Texts, short and long: the long ones backtrack through many blocks. */
std::vector<std::string> texts() {
    return {
        "abc",
        "ABC",
        "\xCE\xB1\xCE\xB2\xCE\xB3",  // Greek
        "a word here",
        "aaab",
        "xy",
        std::string(2000, 'a') + "c",
        std::string(24, 'a'),
        "\xC5\xBF",  // U+017F
        "\xC3\x89\xC3\x80",
        std::string(3000, 'a') + "b",
    };
}

/** A thread that keeps changing the global locale until told to stop: the traits read none. */
class locale_changer {
public:
    locale_changer()
        : worker_([this] {
              std::vector<std::locale> locales{std::locale::classic()};
              for (const char* name : {"en_US.UTF-8", "de_DE.UTF-8", "C.UTF-8", "tr_TR.UTF-8"}) {
                  try {
                      locales.emplace_back(name);
                  } catch (const std::runtime_error&) {
                      ++missing_;  // not installed here: the others change it
                  }
              }
              for (std::size_t i = 0; !stop_.load(std::memory_order_relaxed); ++i) {
                  std::locale::global(locales[i % locales.size()]);
                  ++changes_;
              }
              std::locale::global(std::locale::classic());
          }) {}

    locale_changer(const locale_changer&) = delete;
    locale_changer& operator=(const locale_changer&) = delete;
    locale_changer(locale_changer&&) = delete;
    locale_changer& operator=(locale_changer&&) = delete;

    ~locale_changer() {
        stop_ = true;
        worker_.join();
    }

    [[nodiscard]] std::size_t changes() const { return changes_.load(); }

    /** The locales of the list the machine lacks. */
    [[nodiscard]] std::size_t missing() const { return missing_.load(); }

private:
    std::atomic<bool> stop_{false};
    std::atomic<std::size_t> missing_{0};
    std::atomic<std::size_t> changes_{0};
    std::thread worker_;
};

/**
 The rounds of searching thread `n`: every pattern on every text, starting at its own pattern so
 that all of them run at once; how many answers differ from `expected`.
*/
template <class R>
std::size_t search_rounds(const std::vector<typename R::template compiled<heap>>& compiled,
                          const std::vector<std::string>& texts,
                          const std::vector<js::match_result>& expected, std::size_t n) {
    std::pmr::unsynchronized_pool_resource own;
    std::size_t wrong = 0;
    for (std::size_t round = 0; round < rounds; ++round) {
        for (std::size_t i = 0; i < compiled.size(); ++i) {
            const std::size_t p = (i + n) % compiled.size();
            for (std::size_t j = 0; j < texts.size(); ++j) {
                const js::match_result got = R::search(
                    compiled[p], texts[j], std::pmr::polymorphic_allocator<std::byte>(&own));
                if (got != expected[(p * texts.size()) + j]) {
                    ++wrong;
                }
            }
        }
    }
    return wrong;
}

/**
 Compiles every pattern with `R`, answers every text on one thread, then has eight threads answer
 them again, all at once, sharing the compiled patterns, while the global locale changes.
*/
template <class R>
void shared_searches(std::string_view name) {
    const std::vector<std::string> all_texts = texts();
    std::vector<typename R::template compiled<heap>> compiled;
    compiled.reserve(patterns.size());
    for (const std::string_view p : patterns) {
        auto re = R::compile(p, heap(), step_budget);
        if (!BOOST_TEST(re.has_value())) {
            return;
        }
        compiled.push_back(std::move(*re));
    }
    std::vector<js::match_result> expected;
    for (const auto& re : compiled) {
        for (const std::string& t : all_texts) {
            expected.push_back(R::search(re, t, heap()));
        }
    }
    std::atomic<std::size_t> differences{0};
    std::atomic<std::size_t> searches{0};
    {
        const locale_changer changer;
        std::vector<std::thread> threads;
        threads.reserve(searching_threads);
        for (std::size_t n = 0; n < searching_threads; ++n) {
            threads.emplace_back([&, n] {
                const std::size_t wrong = search_rounds<R>(compiled, all_texts, expected, n);
                differences += wrong;
                searches += rounds * compiled.size() * all_texts.size();
            });
        }
        for (std::thread& t : threads) {
            t.join();
        }
        BOOST_TEST(changer.changes() > 0);
        std::printf("%s: the global locale changed %zu times; %zu locales not installed\n",
                    std::string(name).c_str(), changer.changes(), changer.missing());
    }
    BOOST_TEST_EQ(differences.load(), 0U);
    BOOST_TEST_EQ(searches.load(), searching_threads * rounds * patterns.size() * all_texts.size());
    std::printf("%s: %zu searches on %zu threads\n", std::string(name).c_str(), searches.load(),
                searching_threads);
}

}  // namespace

int main() {
    shared_searches<js::boost_regex>("boost_regex");
    shared_searches<js::serialised<js::boost_regex>>("serialised<boost_regex>");
    shared_searches<js::pool<js::boost_regex, 4>>("pool<boost_regex, 4>");
    shared_searches<js::per_thread_copy<js::boost_regex, 4>>("per_thread_copy<boost_regex, 4>");
    return boost::report_errors();
}
