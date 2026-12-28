// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Compiles, through a schema, a `pattern` of <n> alternatives (x0|x1|...) and prints the result:
// the schema resource's peak, and the global allocations Boost.Regex made outside it, the stated
// exception (Limits). A pattern's length and nesting are lexical's bounds (regex_limits).

#include <webcpp/json_schema/validator/validator.hpp>

#include "../counting_resource.hpp"

#include <boost/config.hpp>
#include <boost/json/object.hpp>

#include <chrono>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <memory_resource>
#include <new>
#include <span>
#include <string>

namespace {

// This program's own instruments: the replaced operator new counts while `counting` is set.
bool counting = false;               // NOLINT(cppcoreguidelines-avoid-non-const-global-variables)
std::size_t global_allocations = 0;  // NOLINT(cppcoreguidelines-avoid-non-const-global-variables)
std::size_t global_bytes = 0;        // NOLINT(cppcoreguidelines-avoid-non-const-global-variables)

}  // namespace

// NOLINTNEXTLINE(readability-inconsistent-declaration-parameter-name)
BOOST_NOINLINE void* operator new(std::size_t size) {
    if (counting) {
        ++global_allocations;
        global_bytes += size;
    }
    void* memory = std::malloc(size == 0 ? 1 : size);  // NOLINT(cppcoreguidelines-no-malloc)
    if (memory == nullptr) {
        std::abort();
    }
    return memory;
}

BOOST_NOINLINE void operator delete(void* p) noexcept {
    std::free(p);  // NOLINT(cppcoreguidelines-no-malloc)
}

BOOST_NOINLINE void operator delete(void* p, std::size_t /*size*/) noexcept {
    std::free(p);  // NOLINT(cppcoreguidelines-no-malloc)
}

namespace js = webcpp::json_schema;

namespace {

/** The counting resource's upstream, from malloc: never counted as a global allocation. */
class malloc_resource final : public std::pmr::memory_resource {
    void* do_allocate(std::size_t bytes, std::size_t /*alignment*/) override {
        void* memory = std::malloc(bytes == 0 ? 1 : bytes);  // NOLINT(cppcoreguidelines-no-malloc)
        if (memory == nullptr) {
            std::abort();
        }
        return memory;
    }

    void do_deallocate(void* p, std::size_t /*bytes*/, std::size_t /*alignment*/) override {
        std::free(p);  // NOLINT(cppcoreguidelines-no-malloc)
    }

    [[nodiscard]] bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override {
        return this == &other;
    }
};

}  // namespace

int main(int argc, char** argv) {
    const std::span<char*> arguments(argv, static_cast<std::size_t>(argc));
    if (arguments.size() != 2) {
        return 2;
    }
    const std::size_t n = std::strtoul(arguments[1], nullptr, 10);
    std::string pattern;
    for (std::size_t i = 0; i < n; ++i) {
        pattern += i == 0 ? "x" : "|x";
        pattern += std::to_string(i);
    }
    boost::json::object schema;
    schema["pattern"] = pattern;
    malloc_resource upstream;
    webcpp::test::counting_resource counted(&upstream);
    const std::pmr::polymorphic_allocator<std::byte> allocator(&counted);
    const js::validator_for<js::draft2020_12> validator;
    const auto started = std::chrono::steady_clock::now();
    counting = true;
    const auto compiled = validator.compile(schema, js::compile_options(), allocator);
    counting = false;
    const double ms =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started)
            .count();
    std::printf(
        "%zu alternatives, %zu bytes: %s; schema resource peak %zu; global %zu "
        "allocations, %zu bytes; %.1f ms\n",
        n, pattern.size(), compiled ? "compiled" : compiled.error().code.message().c_str(),
        counted.peak, global_allocations, global_bytes, ms);
}
