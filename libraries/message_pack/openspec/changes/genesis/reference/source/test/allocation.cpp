// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Allocation witness: every form of the global operator new is counted. The
// cursor, the parser, views over caller or arena storage, and the encoder in
// its general profile allocate nothing; hostile counts allocate nothing.

#include "support/common.hpp"

#include <boost/core/lightweight_test.hpp>

#include <array>
#include <cstddef>
#include <cstdlib>
#include <memory_resource>
#include <new>

namespace {
// The allocations this program has made: mutable global state, the one place where the replaced
// operators below can record what they see.
std::size_t allocations = 0;  // NOLINT(cppcoreguidelines-avoid-non-const-global-variables)
}  // namespace

// The replacements keep the standard's signatures, not the parameter names of a library's.
// NOLINTBEGIN(readability-inconsistent-declaration-parameter-name)
void* operator new(std::size_t n) {
    ++allocations;
    if (void* p = std::malloc((n != 0u) ? n : 1)) {
        return p;
    }
    std::abort();
}

void* operator new[](std::size_t n) {
    return operator new(n);
}

void* operator new(std::size_t n, std::align_val_t a) {
    ++allocations;
    auto const align = static_cast<std::size_t>(a);
    if (void* p = std::aligned_alloc(align, (n + align - 1) / align * align)) {
        return p;
    }
    std::abort();
}

void* operator new[](std::size_t n, std::align_val_t a) {
    return operator new(n, a);
}

void* operator new(std::size_t n, std::nothrow_t const& /*unused*/) noexcept {
    ++allocations;
    return std::malloc((n != 0u) ? n : 1);
}

void* operator new[](std::size_t n, std::nothrow_t const& /*unused*/) noexcept {
    ++allocations;
    return std::malloc((n != 0u) ? n : 1);
}

void operator delete(void* p) noexcept {
    std::free(p);
}

void operator delete[](void* p) noexcept {
    std::free(p);
}

void operator delete(void* p, std::size_t /*unused*/) noexcept {
    std::free(p);
}

void operator delete[](void* p, std::size_t /*unused*/) noexcept {
    std::free(p);
}

void operator delete(void* p, std::align_val_t /*unused*/) noexcept {
    std::free(p);
}

void operator delete[](void* p, std::align_val_t /*unused*/) noexcept {
    std::free(p);
}

void operator delete(void* p, std::size_t /*unused*/, std::align_val_t /*unused*/) noexcept {
    std::free(p);
}

void operator delete[](void* p, std::size_t /*unused*/, std::align_val_t /*unused*/) noexcept {
    std::free(p);
}

// NOLINTEND(readability-inconsistent-declaration-parameter-name)

namespace {

using namespace test;

template <class F>
std::size_t counted(F&& f) {
    auto const before = allocations;
    f();
    return allocations - before;
}

struct quiet_handler {
    std::size_t events{};

    bool on_event(mp::event const& /*unused*/, error_code& /*unused*/) {
        ++events;
        return true;
    }
};

void readers() {
    // Sixteen levels of nesting, strings, an extension and a timestamp.
    auto const input = join(repeat(15, 0x91), hex("93 a3 61 62 63 d6 ff 00 00 00 01 c4 01 00"));
    BOOST_TEST_EQ(counted([&] {
                      mp::cursor c(input);
                      error_code ec;
                      std::size_t n = 0;
                      while (!c.done()) {
                          ++n;
                          c.next(ec);
                      }
                      BOOST_TEST(!ec);
                      BOOST_TEST_EQ(n, 35u);
                  }),
                  0u);
    BOOST_TEST_EQ(counted([&] {
                      mp::basic_parser<quiet_handler> p(mp::parse_options{});
                      error_code ec;
                      for (std::size_t i = 0; i < input.size(); ++i) {
                          p.write_some(i + 1 < input.size(), mp::byte_view(input).subspan(i, 1),
                                       ec);
                      }
                      BOOST_TEST(!ec && p.done());
                  }),
                  0u);
    std::array<mp::views::index_record, 32> records{};
    BOOST_TEST_EQ(counted([&] {
                      auto const doc = mp::views::parse_view(input, records);
                      BOOST_TEST(doc.has_value());
                  }),
                  0u);
    std::array<std::byte, 4096> arena{};
    BOOST_TEST_EQ(counted([&] {
                      std::pmr::monotonic_buffer_resource memory(arena.data(), arena.size(),
                                                                 std::pmr::null_memory_resource());
                      auto const doc = mp::views::parse_view(input, &memory);
                      BOOST_TEST(doc.has_value());
                  }),
                  0u);
    // Hostile claims are refused before anything is reserved.
    auto const hostile = hex("dd ff ff ff ff c0");
    BOOST_TEST_EQ(counted([&] {
                      BOOST_TEST(by_cursor(hostile, unlimited()).ec == mp::errc::incomplete);
                      BOOST_TEST(!mp::views::parse_view(hostile, unlimited()));
                  }),
                  0u);
    // Deeper nesting grows frames on the heap, within the depth budget, unless the
    // caller lends them.
    auto const deep = join(repeat(40, 0x91), hex("c0"));
    BOOST_TEST(counted([&] { BOOST_TEST(!by_cursor(deep).ec); }) > 0);
    std::array<mp::parser_frame, 40> frames{};
    BOOST_TEST_EQ(counted([&] {
                      mp::cursor c(deep, mp::parser_workspace{frames});
                      error_code ec;
                      while (!c.done())
                          c.next(ec);
                      BOOST_TEST(!ec);
                  }),
                  0u);
}

void writers() {
    std::array<std::byte, 256> storage{};
    BOOST_TEST_EQ(counted([&] {
                      mp::span_sink sink(storage);
                      mp::encoder e(sink);
                      (void)e.begin_map(2);
                      (void)e.str("name");
                      (void)e.str("demo");
                      (void)e.str("length");
                      (void)e.integer(42);
                      (void)e.end_map();
                      BOOST_TEST(e.done());
                      BOOST_TEST_EQ(sink.position(), 19u);
                  }),
                  0u);
    std::array<std::byte, 64> keys{};
    BOOST_TEST_EQ(counted([&] {
                      mp::span_sink sink(storage);
                      mp::encode_options det;
                      det.profile = mp::encoding_profile::deterministic;
                      mp::encoder e(sink, det, mp::encoder_workspace{keys});
                      (void)e.begin_map(2);
                      (void)e.str("a");
                      (void)e.nil();
                      (void)e.str("b");
                      (void)e.nil();
                      (void)e.end_map();
                      BOOST_TEST(e.done());
                  }),
                  0u);
}

}  // namespace

int main() {
    readers();
    writers();
    return boost::report_errors();
}
