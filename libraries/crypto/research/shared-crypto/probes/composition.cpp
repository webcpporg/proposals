// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Isolate the effect of moving a composed operation on a view of its member.
// Use the synthetic value 19, with zero as the observed value after a move.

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

struct Inner {
    std::span<uint8_t const> view;

    template <class Self>
    void operator()(Self& self) {
        int v = view.front();
        auto next = self.get_io_executor();
        a::post(next, a::append(std::move(self), v));
    }

    template <class Self>
    void operator()(Self& self, int v) {
        self.complete(v);
    }
};

struct Outer {
    K k;
    bool independent;

    template <class Self>
    void operator()(Self& self) {
        auto ex = self.get_io_executor();
        auto launch = [&](auto bytes) {
            a::async_compose<Self, void(int)>(Inner{bytes}, self, ex);
        };
        // The source object remains alive on the call stack until launch returns.
        if (independent) {
            K local(std::move(k));
            launch(local.bytes());
        } else {
            launch(k.bytes());
        }
    }

    template <class Self>
    void operator()(Self& self, int v) {
        self.complete(v);
    }
};

template <class Ex, class T>
auto observe(Ex ex, bool independent, T&& token) {
    K k;
    std::ranges::fill(k.writable(), uint8_t(19));
    return a::async_compose<T, void(int)>(Outer{std::move(k), independent}, token, ex);
}

a::awaitable<void> check_wait() {
    auto ex = co_await a::this_coro::executor;
    for (bool local : {false, true}) {
        auto job = observe(ex, local, a::use_awaitable);
        auto moved = std::move(job);
        int got = co_await std::move(moved);
        printf("awaitable %s %d\n", local ? "local" : "member", got);
        assert(got == (local ? 19 : 0));
    }
}

int main() {
    a::io_context io;
    int n = 0;
    auto ex = io.get_executor();
    for (bool local : {false, true})
        for (bool lazy : {false, true}) {
            auto cb = [&, local, lazy](int read) {
                printf("%s %s %d\n", lazy ? "deferred" : "callback", local ? "local" : "member",
                       read);
                assert(read == (local ? 19 : 0));
                n++;
            };
            if (lazy) {
                auto j = observe(ex, local, a::deferred);
                static_assert(!std::is_copy_constructible_v<decltype(j)>);
                auto moved = std::move(j);
                std::move(moved)(cb);
            } else {
                observe(ex, local, cb);
            }
        }
    a::co_spawn(io, check_wait(), [&](std::exception_ptr e) {
        assert(!e);
        n++;
    });
    assert(!n);
    io.run(); /* lint-run: the diagnostic drives its own event loop. */
    assert(n == 5);
}
