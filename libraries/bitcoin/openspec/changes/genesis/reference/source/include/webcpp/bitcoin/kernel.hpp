// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BITCOIN_KERNEL_HPP
#define WEBCPP_BITCOIN_KERNEL_HPP

#include <webcpp/bitcoin/chain.hpp>
#include <webcpp/bitcoin/consensus.hpp>
#include <webcpp/bitcoin/logging.hpp>

namespace webcpp::bitcoin::primitives {
template <class B>
    requires std::same_as<B, kernel>
using transaction = bitcoin::transaction;
template <class B>
    requires std::same_as<B, kernel>
using block = bitcoin::block;
template <class B>
    requires std::same_as<B, kernel>
using block_header = bitcoin::header;
}  // namespace webcpp::bitcoin::primitives

namespace webcpp::bitcoin::consensus {
using bitcoin::prepare;
using bitcoin::prepared_transaction;
using bitcoin::profile;
template <class B>
    requires std::same_as<B, kernel>
using structure_checked_transaction = checked_transaction;
template <class B, network N>
    requires std::same_as<B, kernel>
using stateless_checked_block = checked_block<N>;
}  // namespace webcpp::bitcoin::consensus

namespace webcpp::bitcoin::chain {
using bitcoin::chainstate;
using bitcoin::settings;
using processing_receipt = receipt;
template <class B, network N>
    requires std::same_as<B, kernel>
using chain_parameters = parameters<N>;
template <class B, network N>
using block_index_entry = typename chainstate<B, N>::observation;
}  // namespace webcpp::bitcoin::chain

namespace webcpp::bitcoin::construction {
using bitcoin::draft_input;
using bitcoin::draft_output;
using bitcoin::materialize;
using bitcoin::materialize_fixed;
}  // namespace webcpp::bitcoin::construction

namespace webcpp::bitcoin::diagnostics {
using log_subscription = logger;
using log_options = log_format;
}  // namespace webcpp::bitcoin::diagnostics

namespace webcpp::bitcoin::detail {
template <class T>
concept decodes_transaction = requires(wire v) {
    { T::parse_exact(v) } -> std::same_as<result<T>>;
};
template <class T>
concept checks_transaction = requires(T const& v) {
    { v.check() } -> std::same_as<result<verdict<checked_transaction>>>;
};
template <class T>
concept verifies_script = requires(T const& v, input_index i) {
    { v.verify(i) } -> std::same_as<result<verification>>;
};
template <class T>
concept manages_chain = requires(T& v, block const& b) {
    { v.process(b) } -> std::same_as<result<receipt>>;
};
static_assert(decodes_transaction<transaction> && checks_transaction<transaction>);
static_assert(verifies_script<prepared_transaction<kernel>> ==
              supports_v<kernel, capability::script>);
static_assert(manages_chain<chainstate<kernel, regtest>> == supports_v<kernel, capability::chain>);
}  // namespace webcpp::bitcoin::detail

#endif  // WEBCPP_BITCOIN_KERNEL_HPP
