// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_STUDY_API_HPP
#define WEBCPP_BENCODE_STUDY_API_HPP

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace study {
using u64 = std::uint64_t;
using size = std::size_t;
using fn = u64 (*)(char const*, size);
constexpr size wire_limit = 524288;
constexpr size max_depth = 64;
constexpr size digits = 20;
enum class tag : unsigned { integer, bytes, array, object, key };
using record = std::array<u64, 6>;
using trace = std::vector<record>;

template <bool audit>
struct sink {
    char const* start;
    trace* out = nullptr;
    u64 hash = 1;

    void visit(tag t, char const* first, size n, char const* body, size len, size count) {
        const auto a = size(first - start);
        const auto b = body ? size(body - start) : 0;
        if constexpr (audit)
            out->push_back({unsigned(t), a, a + n, b, len, count});
        hash = std::rotl(hash, 9) ^ (u64(unsigned(t)) << 60) ^ (u64(a) << 32) ^ (a + n);
        hash += b + (u64(len) << 23) + (u64(count) << 43);
    }
};

struct operation {
    std::string_view name;
    fn build, walk, total, prepare;
    void (*clear)();
    u64 (*inspect)(char const*, size, trace&);
    size handle;
};

template <class adapter>
struct kernel {
    using doc = typename adapter::doc;
    inline static std::optional<doc> previous;

    static u64 prepare(char const* p, size n) {
        previous.reset();
        auto d = adapter::parse(p, n);
        if (!d)
            return 0;
        previous.emplace(std::move(*d));
        return n;
    }

    static void clear() { previous.reset(); }

    static u64 build(char const* p, size n) {
        auto d = adapter::parse(p, n);
        if (!d)
            return 0;
        asm volatile("" : : "g"(&*d) : "memory");
        return n;
    }

    static u64 walk(char const* p, size) {
        sink<false> visitor{p};
        adapter::walk(*previous, visitor);
        return visitor.hash;
    }

    static u64 total(char const* p, size n) {
        auto d = adapter::parse(p, n);
        if (!d)
            return 0;
        sink<false> visitor{p};
        adapter::walk(*d, visitor);
        return visitor.hash;
    }

    static u64 inspect(char const* p, size n, trace& vector) {
        auto d = adapter::parse(p, n);
        if (!d)
            return 0;
        sink<true> visitor{p, &vector};
        adapter::walk(*d, visitor);
        return visitor.hash;
    }

    static operation bind(std::string_view name) {
        return {name, build, walk, total, prepare, clear, inspect, sizeof(doc)};
    }
};

#define OP(id) operation make_##id();
OP(base) OP(automatic) OP(hint) OP(natural) OP(lt_matched) OP(lt_soft) OP(lt_strict)
#undef OP
}  // namespace study

#endif  // WEBCPP_BENCODE_STUDY_API_HPP
