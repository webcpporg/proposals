// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Compare member views, a local owner and separately owned storage.
// Scenario 0 deliberately breaks the borrowing contract. Synthetic data only.

#include <webcpp/crypto/async.hpp>
#if defined(__EMSCRIPTEN__)
#include <webcpp/crypto/backends/browser.hpp>
#elif defined(OSSL)
#include <webcpp/crypto/backends/openssl.hpp>
#else
#include <webcpp/crypto/backends/bearssl.hpp>
#endif
#include <algorithm>
#include <array>
#include <boost/system/error_code.hpp>
#include <cassert>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <memory>
#include <optional>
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
#include <webcpp/crypto/ciphers/aes.hpp>
#include <webcpp/crypto/ciphers/chacha20_poly1305.hpp>
#include <webcpp/crypto/ciphers/gcm.hpp>
#include <webcpp/secure/secret.hpp>

namespace a = webcpp::asio;
namespace c = webcpp::crypto;
#if defined(__EMSCRIPTEN__)
using Backend = c::backends::browser;
#elif defined(OSSL)
using Backend = c::backends::openssl;
#else
using Backend = c::backends::bearssl;
#endif
using G = c::ciphers::gcm<c::ciphers::aes256<Backend>>;
using K = webcpp::secure::secret<32>;
using E = boost::system::error_code;

struct Observe {
    K k;
    int scenario;
    std::unique_ptr<K> separate;

    template <class Self>
    void operator()(Self& self) {
        auto ex = self.get_io_executor();
        if (scenario == 0) {
            G::async_from_key(ex, k.bytes(), std::move(self));
            return;
        }
        if (scenario == 1) {
            K local(std::move(k));
            G::async_from_key(ex, local.bytes(), std::move(self));
            return;
        }
        separate = std::make_unique<K>(std::move(k));
        G::async_from_key(ex, separate->bytes(), std::move(self));
    }

    template <class Self>
    void operator()(Self& self, E ec, G value) {
        separate.reset();
        self.complete(ec, std::move(value));
    }
};

template <class Ex, class T>
auto observe(Ex ex, int mode, T&& token) {
    K key;
    std::ranges::fill(key.writable(), 19);
    return a::async_compose<T, void(E, G)>(Observe{std::move(key), mode, {}}, token, ex);
}

a::awaitable<void> await_one(int mode, std::optional<G>& result) {
    auto ex = co_await a::this_coro::executor;
    auto operation = observe(ex, mode, a::as_tuple(a::use_awaitable));
    auto moved = std::move(operation);
    auto [ec, g] = co_await std::move(moved);
    assert(!ec);
    result.emplace(std::move(g));
}

int main() {
    a::io_context io;
    auto ex = io.get_executor();
    for (int scenario = 0; scenario < 3; scenario++)
        for (int token = 0; token < 3; token++) {
            std::optional<G> result;
            int n = 0;
            auto cb = [&](E ec, G g) {
                assert(!ec);
                result.emplace(std::move(g));
                ++n;
            };
            if (token == 0)
                observe(ex, scenario, cb);
            if (token == 1) {
                auto pending = observe(ex, scenario, a::deferred);
                static_assert(!std::is_copy_constructible_v<decltype(pending)>);
                auto moved = std::move(pending);
                std::move(moved)(cb);
            }
            if (token == 2)
                a::co_spawn(io, await_one(scenario, result), [&](std::exception_ptr e) {
                    assert(!e);
                    ++n;
                });
            assert(n == 0);
            io.run(); /* lint-run: the diagnostic drives its own event loop. */
            io.restart();
            assert(n == 1 && result);
            std::array<uint8_t, 12> iv{};
            std::array<uint8_t, 1> msg{};
            auto t = result->seal(iv, {}, msg);
            assert(t);
            char hex[33];
            for (int i = 0; i < 16; i++)
                std::snprintf(hex + 2 * i, 3, "%02x", unsigned((*t)[i]));
            const char* key = std::string_view(hex) == "f9b34068036c0507e3eb7d0470b83ccd" ? "A"
                              : std::string_view(hex) == "33ae4b7da7279a657bb29076a094d43e"
                                  ? "ZERO"
                                  : "OTHER";
            printf("%d %d %s\n", scenario, token, key);
        }
    puts("DONE");
    return 0;
}
