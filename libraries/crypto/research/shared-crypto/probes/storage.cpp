// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Measure three approaches to storing a synthetic key, with assertions enabled.

#include <algorithm>
#include <array>
#include <boost/system/error_code.hpp>
#include <cassert>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <memory>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>
#include <webcpp/asio/as_tuple.hpp>
#include <webcpp/asio/awaitable.hpp>
#include <webcpp/asio/bind_allocator.hpp>
#include <webcpp/asio/co_spawn.hpp>
#include <webcpp/asio/compose.hpp>
#include <webcpp/asio/deferred.hpp>
#include <webcpp/asio/io_context.hpp>
#include <webcpp/asio/post.hpp>
#include <webcpp/asio/this_coro.hpp>
#include <webcpp/asio/use_awaitable.hpp>
#include <webcpp/crypto/async.hpp>
#include <webcpp/crypto/backends/bearssl.hpp>
#include <webcpp/crypto/ciphers/aes.hpp>
#include <webcpp/crypto/ciphers/chacha20_poly1305.hpp>
#include <webcpp/crypto/ciphers/gcm.hpp>
#include <webcpp/secure/secret.hpp>

namespace a = webcpp::asio;
namespace c = webcpp::crypto;
using G = c::ciphers::gcm<c::ciphers::aes256<c::backends::bearssl>>;
using C = c::ciphers::chacha20_poly1305<c::backends::bearssl>;
using K = webcpp::secure::secret<32>;
using E = boost::system::error_code;

struct Counts {
    size_t calls = 0, bytes = 0, live = 0, peak = 0;
};

template <class T>
struct CountAlloc {
    using value_type = T;
    Counts* s;

    CountAlloc(Counts* p) : s(p) {}

    template <class U>
    CountAlloc(CountAlloc<U> o) : s(o.s) {}

    T* allocate(size_t n) {
        s->calls++;
        s->bytes += n * sizeof(T);
        s->live += n * sizeof(T);
        s->peak = std::max(s->peak, s->live);
        return std::allocator<T>{}.allocate(n);
    }

    void deallocate(T* p, size_t n) {
        s->live -= n * sizeof(T);
        std::allocator<T>{}.deallocate(p, n);
    }

    template <class U>
    bool operator==(CountAlloc<U> o) const {
        return s == o.s;
    }
};

#ifndef MODE
#define MODE -1
#endif
#ifndef LOOPS
#define LOOPS 25000
#endif
// Independent measurement only. Same synthetic input, same posted work. No protocol or context.
template <class X, int M>
void trial(int iters, int round) {
    a::io_context io;
    auto ex = io.get_executor();
    Counts count{};
    size_t seen = 0, width = 0;
    CountAlloc<K> alloc(&count);
    using tick = std::chrono::steady_clock;
    auto start = tick::now();
    for (int i = 0; i < iters; i++) {
        K k;
        std::ranges::fill(k.writable(), static_cast<unsigned char>(1 + (i & 63)));
        auto cb = a::bind_allocator(alloc, [&](E e, X x) {
            assert(!e);
            assert(count.live == 0);
            seen++;
            if (i == iters - 1) {
                std::array<std::uint8_t, 12> n{};
                std::array<std::uint8_t, 1> d{};
                auto got = x.seal(n, {}, d);
                assert(got);
                K ref;
                std::ranges::fill(ref.writable(), static_cast<unsigned char>(1 + (i & 63)));
                auto y = X::from_key(ref.bytes());
                d.fill(0);
                auto want = y->seal(n, {}, d);
                assert(got && want && *got == *want);
            }
        });
        if constexpr (M == 0) {
            auto op = X::async_from_key(ex, k.bytes(), a::deferred);
            width = sizeof(op);
            std::move(op)(std::move(cb));
        } else {
            auto token = a::deferred;
            auto op = c::detail::complete_by_post(ex, token,
                                                  [key = std::move(k), alloc]() mutable noexcept {
                                                      if constexpr (M == 1) {
                                                          K tmp(std::move(key));
                                                          return X::from_key(tmp.bytes());
                                                      } else {
                                                          auto* p = alloc.allocate(1);
                                                          std::construct_at(p, std::move(key));
                                                          auto v = X::from_key(p->bytes());
                                                          std::destroy_at(p);
                                                          alloc.deallocate(p, 1);
                                                          return v;
                                                      }
                                                  });
            static_assert(!std::is_copy_constructible_v<decltype(op)>);
            assert(k.bytes()[0] == 0);
            width = sizeof(op);
            std::move(op)(std::move(cb));
        }
        assert(seen == size_t(i));
        io.run(); /* lint-run: the diagnostic drives its own event loop. */
        io.restart();
    }
    const auto elapsed =
        std::chrono::duration_cast<std::chrono::nanoseconds>(tick::now() - start).count();
    assert(seen == size_t(iters));
    assert(count.live == 0);
    std::printf("%s %d %d %zu %zu %zu %zu %zu %lld\n", std::is_same_v<X, G> ? "aes" : "cha", M,
                round, sizeof(X), width, count.calls / seen, count.bytes / seen, count.peak,
                static_cast<long long>(elapsed / iters));
}

template <class X>
void series() {
#if MODE == -1
    for (int j = -1; j < 11; j++) {
        for (int m = 0; m < 3; m++) {
            switch ((m + j + 3) % 3) {
                case 0: trial<X, 0>(LOOPS, j); break;
                case 1: trial<X, 1>(LOOPS, j); break;
                case 2: trial<X, 2>(LOOPS, j); break;
            }
        }
    }
#else
    trial<X, MODE>(32, 1);
#endif
}

int main() {
    series<G>();
#if MODE == -1
    series<C>();
#endif
}
