// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Isolated executable. Like WebCPP Codecs test/support/counting.hpp, replace
// the scalar, array, aligned and nothrow C++ allocation functions. Direct C
// allocation, exception construction and other threads are outside this test.
#include <algorithm>
#include <array>
#include <boost/config.hpp>
#include <boost/core/lightweight_test.hpp>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <new>
#include <string>
#include <string_view>
#include <webcpp/bencode/views.hpp>
#ifdef _WIN32
#include <malloc.h>
#endif

namespace {
// The replaced global allocation functions count every request here.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
thread_local std::size_t attempts{};

void* allocate(std::size_t n, std::size_t alignment = 0) noexcept {
    ++attempts;
    n = (std::max)(n, std::size_t{1});
    if (alignment == 0) {
        return std::malloc(n);
    }
    alignment = (std::max)(alignment, alignof(void*));
#ifdef _WIN32
    return _aligned_malloc(n, alignment);
#else
    if (n > std::numeric_limits<std::size_t>::max() - (alignment - 1)) {
        return nullptr;
    }
    return std::aligned_alloc(alignment, ((n + alignment - 1) / alignment) * alignment);
#endif
}

void free_aligned(void* p) noexcept {
#ifdef _WIN32
    _aligned_free(p);
#else
    std::free(p);
#endif
}

void* require_block(void* p) {
    if (p != nullptr) {
        return p;
    }
#ifdef __cpp_exceptions
    throw std::bad_alloc();
#else
    std::abort();
#endif
}
}  // namespace

BOOST_NOINLINE void* operator new(std::size_t n) {
    return require_block(allocate(n));
}

BOOST_NOINLINE void* operator new[](std::size_t n) {
    return require_block(allocate(n));
}

BOOST_NOINLINE void* operator new(std::size_t n, std::align_val_t a) {
    return require_block(allocate(n, static_cast<std::size_t>(a)));
}

BOOST_NOINLINE void* operator new[](std::size_t n, std::align_val_t a) {
    return require_block(allocate(n, static_cast<std::size_t>(a)));
}

BOOST_NOINLINE void* operator new(std::size_t n, std::nothrow_t const& /*unused*/) noexcept {
    return allocate(n);
}

BOOST_NOINLINE void* operator new[](std::size_t n, std::nothrow_t const& /*unused*/) noexcept {
    return allocate(n);
}

BOOST_NOINLINE void* operator new(std::size_t n, std::align_val_t a,
                                  std::nothrow_t const& /*unused*/) noexcept {
    return allocate(n, static_cast<std::size_t>(a));
}

BOOST_NOINLINE void* operator new[](std::size_t n, std::align_val_t a,
                                    std::nothrow_t const& /*unused*/) noexcept {
    return allocate(n, static_cast<std::size_t>(a));
}

BOOST_NOINLINE void operator delete(void* p) noexcept {
    std::free(p);
}

BOOST_NOINLINE void operator delete[](void* p) noexcept {
    std::free(p);
}

BOOST_NOINLINE void operator delete(void* p, std::size_t /*unused*/) noexcept {
    std::free(p);
}

BOOST_NOINLINE void operator delete[](void* p, std::size_t /*unused*/) noexcept {
    std::free(p);
}

BOOST_NOINLINE void operator delete(void* p, std::nothrow_t const& /*unused*/) noexcept {
    std::free(p);
}

BOOST_NOINLINE void operator delete[](void* p, std::nothrow_t const& /*unused*/) noexcept {
    std::free(p);
}

BOOST_NOINLINE void operator delete(void* p, std::align_val_t /*unused*/) noexcept {
    free_aligned(p);
}

BOOST_NOINLINE void operator delete[](void* p, std::align_val_t /*unused*/) noexcept {
    free_aligned(p);
}

BOOST_NOINLINE void operator delete(void* p, std::size_t /*unused*/,
                                    std::align_val_t /*unused*/) noexcept {
    free_aligned(p);
}

BOOST_NOINLINE void operator delete[](void* p, std::size_t /*unused*/,
                                      std::align_val_t /*unused*/) noexcept {
    free_aligned(p);
}

BOOST_NOINLINE void operator delete(void* p, std::align_val_t /*unused*/,
                                    std::nothrow_t const& /*unused*/) noexcept {
    free_aligned(p);
}

BOOST_NOINLINE void operator delete[](void* p, std::align_val_t /*unused*/,
                                      std::nothrow_t const& /*unused*/) noexcept {
    free_aligned(p);
}

namespace {
namespace be = webcpp::bencode;
using be::views::value_view;

template <class F>
void measure(std::size_t expected, F operation) {
    auto const before = attempts;
    bool const correct = operation();
    auto const delta = attempts - before;
    // Test reporting itself can allocate. Keep it outside the measurement.
    BOOST_TEST(correct);
    BOOST_TEST_EQ(delta, expected);
}

template <class... Args>
void controls(Args... args) {
    measure(1, [&] {
        void* volatile p = ::operator new(23, args...);
        bool const ok = p != nullptr;
        ::operator delete(p, args...);
        return ok;
    });
    measure(1, [&] {
        void* volatile p = ::operator new[](23, args...);
        bool const ok = p != nullptr;
        ::operator delete[](p, args...);
        return ok;
    });
}

// Build the wire input and its index before starting the counter. Keep both
// alive until after the measured view operations have completed.
template <class Check>
void integer_case(std::string_view digits, Check check) {
    std::string wire("i");
    wire.append(digits);
    wire += 'e';
    be::parse_options opts;
    opts.limits.max_integer_digits = 8192;
    auto doc = be::views::parse_view(be::as_bytes(wire), opts);
    if (!BOOST_TEST(doc.has_value())) {
        return;
    }
    auto const root = doc->root();
    measure(0, [&] {
        value_view const copy = root;
        if (copy.kind() != be::kind::integer || !copy.is_integer()) {
            return false;
        }
        auto const spelling = copy.get_integer();
        return spelling.data() == wire.data() + 1 && spelling == digits && check(copy);
    });
}

template <class T>
void accepts(std::string_view digits, T expected) {
    integer_case(digits, [&](value_view const& v) {
        auto const n = v.try_to_number<T>();
        bool const exact = n && *n == expected;
#ifndef WEBCPP_BENCODE_NO_EXCEPTIONS
        return exact && v.to_number<T>() == expected;
#else
        return exact;
#endif
    });
}

template <class T>
void overflows(std::string_view digits, value_view previous) {
    integer_case(digits, [&](value_view const& v) {
        value_view copy = previous;
        copy = v;
        auto const result = copy.try_to_number<T>();
        return !result && result.error() == be::errc::integer_overflow &&
               copy.kind() == be::kind::integer &&
               copy.get_integer().data() == v.get_integer().data() && copy.get_integer() == digits;
    });
}
}  // namespace

int main() {
    controls();
    controls(std::nothrow);
    controls(std::align_val_t{64});
    controls(std::align_val_t{64}, std::nothrow);

    // A payload spelling a signed decimal remains a byte string.
    auto text = be::views::parse_view(be::as_bytes("3:-42"));
    if (!BOOST_TEST(text.has_value())) {
        return boost::report_errors();
    }
    auto const non_integer = text->root();
    measure(0, [&] {
        value_view const copy = non_integer;
        auto const r = copy.try_to_number<std::int64_t>();
        return copy.kind() == be::kind::byte_string && !copy.is_integer() && !r &&
               r.error() == be::errc::type_mismatch;
    });
    accepts<std::int32_t>("-123456", -123456);
    accepts<std::uint8_t>("0", 0);
    accepts<std::int64_t>("-9223372036854775808", INT64_MIN);
    accepts<std::uint64_t>("18446744073709551615", UINT64_MAX);
    overflows<std::uint32_t>("-1", non_integer);
    overflows<std::int16_t>("32768", non_integer);
    overflows<std::uint64_t>("18446744073709551616", non_integer);
    std::array<char, 8192> digits{};
    digits.fill('9');
    overflows<std::uint64_t>({digits.data(), digits.size()}, non_integer);
    return boost::report_errors();
}
