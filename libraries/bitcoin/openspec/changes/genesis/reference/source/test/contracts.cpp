// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <boost/core/lightweight_test.hpp>
#include <webcpp/bitcoin/kernel.hpp>
using namespace webcpp::bitcoin;
template <class T>
concept accepts_header = requires(T const& x) { header::parse(x); };
template <class T>
concept can_lookup = requires(chainstate<kernel, regtest> db, T id) { db.lookup(id); };
template <class T>
concept can_index = requires(transaction t, T i) { t.input(i); };
template <class T>
concept can_submit = requires(chainstate<kernel, regtest> db, T value) { db.process(value); };
template <class B>
concept can_prepare =
    requires(transaction t, profile p, std::span<const prevout> v) { prepare<B>(t, v, p); };
template <class T>
concept can_mix = requires(T t, transaction other) { t.verify(input_index{}, other); };
template <unsigned F>
concept permitted = requires { profile::fixed<F>(); };

struct forged {
    bool is_valid() const { return true; }
};

static_assert(!std::constructible_from<checked_transaction, transaction, resource*>);
static_assert(!std::convertible_to<forged, checked_transaction>);
static_assert(!std::convertible_to<transaction, checked_transaction>);
static_assert(!std::is_aggregate_v<checked_transaction>);
static_assert(!std::convertible_to<script_sig, script_pubkey>);
static_assert(accepts_header<header_bytes> && !accepts_header<std::array<byte, 79>>);
static_assert(can_lookup<block_hash> && !can_lookup<txid>);
static_assert(can_index<input_index> && !can_index<output_index>);
static_assert(can_submit<checked_block<regtest>> && !can_submit<checked_block<mainnet>>);
static_assert(can_prepare<kernel> && !can_prepare<void>);
static_assert(!can_mix<prepared_transaction<kernel>>);
static_assert(permitted<0> && !permitted<btck_ScriptVerificationFlags_WITNESS>);

int main() {
    BOOST_TEST(!profile::make(UINT32_MAX));
    BOOST_TEST(profile::make(0).has_value());
    using db = chainstate<kernel, regtest>;
    BOOST_TEST(!db::open({{}, {}}));
    return boost::report_errors();
}
