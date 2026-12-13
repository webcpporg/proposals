// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Run the existing browser import with a move-only Start callable. Emscripten only.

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
#include <webcpp/crypto/async.hpp>
#include <webcpp/crypto/backends/browser.hpp>
#include <webcpp/crypto/ciphers/aes.hpp>
#include <webcpp/crypto/ciphers/chacha20_poly1305.hpp>
#include <webcpp/crypto/ciphers/gcm.hpp>
#include <webcpp/secure/secret.hpp>

namespace a = webcpp::asio;
namespace c = webcpp::crypto;
using Backend = c::backends::browser;
using G = c::ciphers::gcm<c::ciphers::aes256<Backend>>;
using K = webcpp::secure::secret<32>;
using E = boost::system::error_code;

namespace x = c::detail;
static int started, finished;

template <class Ex, class T>
auto observe(Ex ex, int, T&& token) {
    K source;
    std::ranges::fill(source.writable(), 19);
    auto start = [owned = std::move(source)]() mutable noexcept {
        webcpp::secure::timing_guard const guard;
        K alive(std::move(owned));
        assert(owned.bytes()[0] == 0);
        assert(alive.bytes()[0] == 19);
        ++started;
        return x::browser_gcm_engine<32>::start_import(alive.bytes());
    };
    assert(source.bytes()[0] == 0);
    return x::browser::async_settle<G>(
        ex, std::move(start),
        [](x::browser::envelope const& env, G& value) noexcept {
            webcpp::secure::timing_guard const guard;
            ++finished;
            auto ok =
                x::browser_gcm_engine<32>::finish_import(env, x::async_access::engine_state(value));
            if (ok)
                x::async_access::mark_keyed(value);
            return ok;
        },
        std::forward<T>(token));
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
    {
        auto d = observe(ex, 0, a::deferred);
        auto w = observe(ex, 0, a::as_tuple(a::use_awaitable));
    }
    assert(started == 0 && finished == 0);
    int scenario = 0;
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
            assert(started == token);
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
        const char* key = std::string_view(hex) == "f9b34068036c0507e3eb7d0470b83ccd"   ? "A"
                          : std::string_view(hex) == "33ae4b7da7279a657bb29076a094d43e" ? "ZERO"
                                                                                        : "OTHER";
        printf("%d %d %s started=%d finished=%d\n", scenario, token, key, started, finished);
        assert(std::string_view(key) == "A" && started == token + 1 && finished == started);
    }
    puts("DONE");
    return 0;
}
