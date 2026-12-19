// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Every heap allocation is counted by replacing the global operator new.
// Bounded paths never allocate: an index into caller slots with caller
// frames, a parser and a cursor nesting within their inline frames or a
// caller workspace, and an encoder writing into caller storage.

#include "support.hpp"

#include <array>
#include <cstdlib>
#include <new>
#include <string>

#ifdef _WIN32
#include <malloc.h>
#endif

namespace {
// The replaced operator new counts into it: it cannot reach anything else.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
std::size_t allocations = 0;
}  // namespace

// The standard library declares the replaceable allocation functions with parameter names
// reserved to the implementation, which a program may not use, hence the exemption on each.

// NOLINTNEXTLINE(readability-inconsistent-declaration-parameter-name)
void* operator new(std::size_t n) {
    ++allocations;
    if (void* p = std::malloc((n != 0u) ? n : 1)) {
        return p;
    }
    // The test never runs out of memory; aborting works with and without exceptions.
    std::abort();
}

void operator delete(void* p) noexcept {
    std::free(p);
}

void operator delete(void* p, std::size_t /*size*/) noexcept {
    std::free(p);
}

// Standard memory resources may use the aligned forms (libstdc++ always does).
// NOLINTNEXTLINE(readability-inconsistent-declaration-parameter-name)
void* operator new(std::size_t n, std::align_val_t alignment) {
    ++allocations;
    auto const a = static_cast<std::size_t>(alignment);
#ifdef _WIN32
    if (void* p = _aligned_malloc((n != 0u) ? n : 1, a)) {
        return p;
    }
#else
    if (void* p = std::aligned_alloc(a, (((n != 0u) ? n : 1) + a - 1) / a * a)) {
        return p;
    }
#endif
    std::abort();
}

void operator delete(void* p, std::align_val_t /*alignment*/) noexcept {
#ifdef _WIN32
    _aligned_free(p);
#else
    std::free(p);
#endif
}

void operator delete(void* p, std::size_t /*size*/, std::align_val_t a) noexcept {
    operator delete(p, a);
}

namespace {

using namespace test;

// Each callback stays a member, as every handler's: the parser calls it on the
// handler object it holds.
// NOLINTBEGIN(readability-convert-member-functions-to-static)
/** A handler that does nothing, so that only the parser could allocate. */
struct quiet {
    bool on_document_begin(code& /*ec*/) { return true; }

    bool on_document_end(code& /*ec*/) { return true; }

    bool on_null(code& /*ec*/) { return true; }

    bool on_bool(bool /*value*/, code& /*ec*/) { return true; }

    bool on_integer(std::int64_t /*value*/, ub::marker /*type*/, code& /*ec*/) { return true; }

    bool on_float32(float /*value*/, code& /*ec*/) { return true; }

    bool on_float64(double /*value*/, code& /*ec*/) { return true; }

    bool on_char(char /*value*/, code& /*ec*/) { return true; }

    bool on_string_part(std::string_view /*text*/, std::size_t /*so_far*/, code& /*ec*/) {
        return true;
    }

    bool on_string(std::string_view /*text*/, std::size_t /*so_far*/, code& /*ec*/) { return true; }

    bool on_key_part(std::string_view /*text*/, std::size_t /*so_far*/, code& /*ec*/) {
        return true;
    }

    bool on_key(std::string_view /*text*/, std::size_t /*so_far*/, code& /*ec*/) { return true; }

    bool on_high_precision_part(std::string_view /*text*/, std::size_t /*so_far*/, code& /*ec*/) {
        return true;
    }

    bool on_high_precision(std::string_view /*text*/, std::size_t /*so_far*/, code& /*ec*/) {
        return true;
    }

    bool on_array_begin(ub::container_header /*header*/, code& /*ec*/) { return true; }

    bool on_array_end(std::size_t /*count*/, code& /*ec*/) { return true; }

    bool on_object_begin(ub::container_header /*header*/, code& /*ec*/) { return true; }

    bool on_object_end(std::size_t /*count*/, code& /*ec*/) { return true; }
};

// NOLINTEND(readability-convert-member-functions-to-static)

bytes nested(std::size_t depth) {
    bytes in;
    for (std::size_t i = 0; i < depth; ++i) {
        in.push_back(std::byte{0x5b});
    }
    in.push_back(std::byte{0x5a});
    for (std::size_t i = 0; i < depth; ++i) {
        in.push_back(std::byte{0x5d});
    }
    return in;
}

void bounded_paths() {
    auto const doc = hex("7b 55 01 61 5b 24 55 23 55 02 01 02 55 01 62 53 55 02 68 69 7d");
    auto const deep = nested(40);
    std::array<ub::views::index_record, 64> slots{};
    std::array<ub::parser_frame, 48> frames{};
    code ec;

    auto before = allocations;
    {
        auto const view = ub::parse_view(deep, slots, {}, ub::parser_workspace{frames});
        BOOST_TEST(view.has_value());
        auto small = ub::parse_view(doc, slots, {}, ub::parser_workspace{frames});
        BOOST_TEST(small.has_value());
        BOOST_TEST_EQ(*small->root().at("a")->at(1)->as_integer<int>(), 2);
    }
    BOOST_TEST_EQ(allocations, before);

    before = allocations;
    {
        ub::basic_parser<quiet> p(ub::parser_workspace{frames}, ub::parse_options{});
        for (auto b : deep) {
            p.write_some(true, ub::byte_view(&b, 1), ec);
        }
        BOOST_TEST(!ec);
        BOOST_TEST(p.done());
    }
    BOOST_TEST_EQ(allocations, before);

    // Without a workspace, nesting up to 16 uses inline frames.
    auto const shallow = nested(16);
    before = allocations;
    {
        ub::basic_parser<quiet> p(ub::parse_options{});
        p.write_some(false, shallow, ec);
        BOOST_TEST(p.done());
        ub::cursor c(shallow);
        while (!c.done()) {
            c.next(ec);
        }
        BOOST_TEST(!ec);
    }
    BOOST_TEST_EQ(allocations, before);

    before = allocations;
    {
        std::array<std::byte, 64> out{};
        ub::encoder<ub::span_sink> e{ub::span_sink(out)};
        (void)e.begin_object({.count = 2});
        (void)e.key("a");
        std::array<std::byte, 2> const b{std::byte{1}, std::byte{2}};
        (void)e.uint8_array(b);
        (void)e.key("b");
        (void)e.string("hi");
        (void)e.end_object();
        BOOST_TEST(e.done());
        BOOST_TEST(!e.error());
    }
    BOOST_TEST_EQ(allocations, before);

    // A growable index allocates, from its resource only.
    before = allocations;
    {
        auto const view = ub::parse_view(doc);
        BOOST_TEST(view.has_value());
    }
    BOOST_TEST(allocations > before);
}

}  // namespace

int main() {
    bounded_paths();
    BOOST_TEST(test::support_ok());
    return boost::report_errors();
}
