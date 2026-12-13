// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Compile-only. The annotation exists on a stand-in, never on the audited engines.
// Define EXPECT_REFUSAL to demonstrate why an unguarded lookup fails.

#include <webcpp/crypto/async.hpp>
#include <webcpp/crypto/backends/bearssl.hpp>
#include <webcpp/crypto/backends/sodium.hpp>
#include <webcpp/crypto/ciphers/aead.hpp>
#include <webcpp/crypto/ciphers/aes.hpp>
#include <webcpp/crypto/ciphers/gcm.hpp>
#ifdef WEBCPP_CRYPTO_HAS_OPENSSL
#include <webcpp/crypto/backends/openssl.hpp>
#endif
#ifdef __EMSCRIPTEN__
#include <webcpp/asio/deferred.hpp>
#include <webcpp/asio/io_context.hpp>
#include <webcpp/crypto/backends/browser.hpp>
#endif
namespace cr = webcpp::crypto;
namespace d = cr::detail;
namespace b = cr::backends;
namespace f = cr::families;
enum class life { until_initiation_returns, until_completion };

template <class Engine>
consteval life check() {
    if constexpr (requires {
                      typename std::integral_constant<life, Engine::from_key_input_lifetime>;
                  })
        return Engine::from_key_input_lifetime;
    else
        return life::until_completion;
}

template <class E>
consteval life guarded() {
    if constexpr (d::specialized_engine_v<E>)
        return check<E>();
    else
        return life::until_completion;
}

using unavailable = d::gcm_engine<b::sodium, 32>;
static_assert(!d::specialized_engine_v<unavailable> &&
              guarded<unavailable>() == life::until_completion);
using AE = d::aead_engine<f::chacha20_poly1305, b::bearssl>;
using BS = d::gcm_engine<b::bearssl, 32>;
using X = d::aead_engine<f::xchacha20_poly1305, b::sodium>;
static_assert(d::specialized_engine_v<BS> && d::specialized_engine_v<AE> &&
              d::specialized_engine_v<X>);
static_assert(guarded<BS>() == life::until_completion && guarded<AE>() == life::until_completion &&
              guarded<X>() == life::until_completion);
#ifdef WEBCPP_CRYPTO_HAS_OPENSSL
static_assert(d::specialized_engine_v<d::gcm_engine<b::openssl, 32>>);
#endif
template <class T>
struct test_only : T {
    static constexpr auto from_key_input_lifetime = life::until_initiation_returns;
};

static_assert(check<test_only<BS>>() == life::until_initiation_returns);
static_assert(d::backend::gcm<test_only<BS>> && sizeof(test_only<BS>) == sizeof(BS));

struct external {};

struct wrong_type {
    static constexpr bool from_key_input_lifetime = true;
};

struct not_constant {
    static life from_key_input_lifetime;
};

static_assert(check<external>() == life::until_completion &&
              check<wrong_type>() == life::until_completion &&
              check<not_constant>() == life::until_completion);
#ifdef __EMSCRIPTEN__
using ag = d::async_engine<b::browser>;
using bg = d::gcm_engine<b::browser, 32>;
using gcm = cr::ciphers::gcm<cr::ciphers::aes256<b::browser>>;
static_assert(!d::specialized_engine_v<ag> && d::specialized_engine_v<bg>);
static_assert(d::backend::async_import_key<ag, gcm, webcpp::asio::io_context::executor_type,
                                           webcpp::asio::deferred_t>);
static_assert(check<test_only<ag>>() == life::until_initiation_returns &&
              guarded<test_only<ag>>() == life::until_completion);
#endif

#ifdef EXPECT_REFUSAL
static_assert(check<unavailable>() == life::until_completion);
#endif
