// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/config.hpp>
#include <webcpp/bencode/parse.hpp>
#include <webcpp/bencode/serialize.hpp>
#include <webcpp/bencode/views.hpp>

#include <boost/config.hpp>
#include <boost/core/lightweight_test.hpp>

#include <array>
#include <cstdlib>
#include <limits>
#include <memory_resource>
#include <new>
#include <string_view>

#if defined(WEBCPP_TARGET_NATIVE)
#ifdef _MSC_VER
#include <malloc.h>
#endif

namespace {

// This executable is single threaded. Reading the counter needs no storage.
std::size_t& allocation_count() noexcept {
    static std::size_t count{};
    return count;
}

}  // namespace

BOOST_NOINLINE void* operator new(std::size_t n) {
    ++allocation_count();
    if (auto* p = std::malloc(n ? n : 1)) {
        return p;
    }
    std::abort();
}

BOOST_NOINLINE void* operator new[](std::size_t n) {
    return ::operator new(n);
}

BOOST_NOINLINE void operator delete(void* p) noexcept {
    std::free(p);
}

BOOST_NOINLINE void operator delete[](void* p) noexcept {
    ::operator delete(p);
}

BOOST_NOINLINE void operator delete(void* p, std::size_t) noexcept {
    ::operator delete(p);
}

BOOST_NOINLINE void operator delete[](void* p, std::size_t) noexcept {
    ::operator delete(p);
}

BOOST_NOINLINE void* operator new(std::size_t n, std::align_val_t alignment) {
    ++allocation_count();
    auto const a = static_cast<std::size_t>(alignment);
    if (n > (std::numeric_limits<std::size_t>::max)() - (a - 1)) {
        std::abort();
    }
    auto const rounded = n ? ((n + a - 1) / a) * a : a;
#ifdef _MSC_VER
    auto* p = _aligned_malloc(rounded, a);
#else
    auto* p = std::aligned_alloc(a, rounded);
#endif
    if (!p) {
        std::abort();
    }
    return p;
}

BOOST_NOINLINE void* operator new[](std::size_t n, std::align_val_t a) {
    return ::operator new(n, a);
}

BOOST_NOINLINE void operator delete(void* p, std::align_val_t) noexcept {
#ifdef _MSC_VER
    _aligned_free(p);
#else
    std::free(p);
#endif
}

BOOST_NOINLINE void operator delete[](void* p, std::align_val_t a) noexcept {
    ::operator delete(p, a);
}

BOOST_NOINLINE void operator delete(void* p, std::size_t, std::align_val_t a) noexcept {
    ::operator delete(p, a);
}

BOOST_NOINLINE void operator delete[](void* p, std::size_t, std::align_val_t a) noexcept {
    ::operator delete(p, a);
}
#endif

namespace {
namespace bc = webcpp::bencode;

// The long decimal exceeds inline storage. Two container levels and seven
// tokens exercise both dependent key storage and a dynamically sized scalar.
constexpr std::string_view wire = "d1:ali1234567890123456789012345678901234567890e4:datae1:b1:xe";

template <class Check>
void check_bounded(Check run) {
#ifdef WEBCPP_TARGET_NATIVE
    auto const before = allocation_count();
#endif
    bool const correct = run();
#ifdef WEBCPP_TARGET_NATIVE
    auto const after = allocation_count();
    BOOST_TEST_EQ(after, before);
#endif
    BOOST_TEST(correct);
}

bool validation() {
    auto input = bc::as_bytes(wire);
    std::array<bc::parser_frame, 2> frames{};
    auto good = bc::validate_canonical(input, {}, {frames, {}});
    auto truncated = bc::validate_canonical(input.first(input.size() - 1));
    return good && !truncated && truncated.error().code == bc::errc::incomplete_document;
}

bool fixed_index() {
    auto input = bc::as_bytes(wire);
    std::array<bc::views::index_record, 7> records{};
    auto short_index = bc::views::parse_view(input, std::span(records).first(6));
    if (short_index || short_index.error().code != bc::errc::workspace_exhausted) {
        return false;
    }
    auto doc = bc::views::parse_view(input, records);
    if (!doc || doc->token_count() != records.size()) {
        return false;
    }
    auto a = doc->root().at("a");
    if (!a) {
        return false;
    }
    auto first = a->at(std::size_t{0});
    return first && first->encoded_bytes().data() == input.data() + 5 &&
           first->encoded_size() == 42;
}

template <class Value>
bool bounded_write(Value const& source) {
    std::array<std::byte, wire.size()> out{};
    auto short_write = bc::serialize_into(source, std::span(out).first(wire.size() - 1));
    if (short_write || short_write.error().code != bc::errc::insufficient_buffer) {
        return false;
    }
    auto written = bc::serialize_into(source, out);
    if (!written || *written != wire.size() || bc::as_text(out) != wire) {
        return false;
    }
    bc::basic_serializer<Value> cursor;
    if (!cursor.reset(source)) {
        return false;
    }
    for (char c : wire) {
        std::array<std::byte, 1> octet{};
        auto progress = cursor.read(octet);
        if (!progress || *progress != 1 || octet[0] != static_cast<std::byte>(c)) {
            return false;
        }
    }
    return cursor.done() && cursor.bytes_written() == wire.size();
}

// Count requests and releases, independently of monotonic reclamation.
// A chosen request can fail without exhausting the process heap.
class observed_resource final : public std::pmr::memory_resource {
    std::array<std::byte, 16384> storage_{};
    std::pmr::monotonic_buffer_resource pool_{storage_.data(), storage_.size(),
                                              std::pmr::null_memory_resource()};
    std::size_t stop_;

    void* do_allocate(std::size_t n, std::size_t alignment) override {
        if (++requests == stop_) {
            return std::pmr::null_memory_resource()->allocate(n, alignment);
        }
        auto* p = pool_.allocate(n, alignment);
        ++live;
        return p;
    }

    void do_deallocate(void* p, std::size_t n, std::size_t alignment) override {
        --live;
        pool_.deallocate(p, n, alignment);
    }

    bool do_is_equal(std::pmr::memory_resource const& other) const noexcept override {
        return this == &other;
    }

public:
    std::size_t requests{}, live{};

    explicit observed_resource(std::size_t stop = 0) : stop_(stop) {}
};

void owned() {
    using allocator = std::pmr::polymorphic_allocator<std::byte>;
    observed_resource local;
    auto const input = bc::as_bytes(wire);
    check_bounded([&] {
        auto doc = bc::parse(input, {}, allocator{&local});
        if (!doc || doc->get_allocator().resource() != &local || local.live == 0) {
            return false;
        }
        auto const calls = local.requests;
        return bounded_write(*doc) && local.requests == calls;
    });
    BOOST_TEST(local.requests != 0);
    BOOST_TEST_EQ(local.live, 0U);
#ifndef WEBCPP_BENCODE_NO_EXCEPTIONS
    for (std::size_t i = 1; i <= local.requests; ++i) {
        observed_resource limited(i);
        auto result = bc::parse(input, {}, allocator{&limited});
        BOOST_TEST(!result && result.error().code == bc::errc::allocation_failure);
        BOOST_TEST_EQ(limited.live, 0U);
    }
#endif
}

}  // namespace

int main() {
#ifdef WEBCPP_TARGET_NATIVE
    // Positive controls ensure ordinary and over-aligned requests are seen.
    auto const before = allocation_count();
    void* p = ::operator new(17);
    ::operator delete(p);
    constexpr auto alignment = std::align_val_t{64};
    p = ::operator new[](65, alignment);
    ::operator delete[](p, alignment);
    auto const after = allocation_count();
    BOOST_TEST_EQ(after - before, 2U);
#endif
    check_bounded(validation);
    check_bounded(fixed_index);
    owned();
    return boost::report_errors();
}
