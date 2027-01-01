// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Supplemental host control. Only this translation unit imports the Hash test engine.
#include <intrusive/examples/bitcoin/frontier.hpp>
#include <webcpp/intrusive/algorithm/compute_root.hpp>
#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/frontier.hpp>
#include <webcpp/intrusive/frontier_traits.hpp>

#include <webcpp/hash/config.hpp>
#include <webcpp/hash/error.hpp>
#include <webcpp/hash/kdf.hpp>

#include <support/mock_backend.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>

#include <array>
#include <cstddef>
#include <utility>

namespace bitcoin_api = webcpp::intrusive::examples::bitcoin;

namespace wi = webcpp::intrusive;
namespace wh = webcpp::hash;
namespace wt = webcpp::test;

// The Hash test header supplies this engine. Opt into its test tag in this program alone.
template <>
inline constexpr bool wh::backend_has_v<wt::mock, wh::digests::sha2_256, void> = true;

namespace {
using provider = bitcoin_api::basic_bitcoin_crypto<wt::mock>;
using binding = bitcoin_api::basic_bitcoin_frontier<provider>;

void injected() {
    for (auto const member :
         {&wt::mock_knobs::init, &wt::mock_knobs::update, &wt::mock_knobs::finish}) {
        wt::mock_reset();
        binding::storage_for<2> slots{};
        binding state(slots);
        auto const first = provider::value_type{1};
        auto const second = provider::value_type{2};
        if (!BOOST_TEST(state.append(first))) {
            return;
        }
        auto previous = state.begin();
        wt::mock_control.*member = wh::error::backend_failure;
        BOOST_TEST(state.append(second).error() == wh::error::backend_failure);
        BOOST_TEST(state.leaf_count() == 1 && previous == state.begin());
        BOOST_TEST(previous->hash_value == first && !previous->mutated);
        BOOST_TEST(wt::mock_control.live == 0 && wt::mock_control.violations == 0);
        wt::mock_reset();
        BOOST_TEST(state.append(second));
        BOOST_TEST(state.leaf_count() == 2 && wt::mock_control.inits == 2);
        BOOST_TEST(wt::mock_control.updates == 3 && wt::mock_control.finishes == 2);
        BOOST_TEST(wt::mock_control.live == 0 && wt::mock_control.violations == 0);
    }
}

void external() {
    using model = wi::frontier<unsigned>;
    model::storage_for<1> slots{};
    model state(slots);
    auto const& proxy = wi::frontier_access<model>::access(std::as_const(state));
    BOOST_TEST(proxy.peak(0) == nullptr && proxy.peak(state.capacity()) == nullptr);
    auto const parent = [](std::size_t, unsigned, unsigned) -> boost::system::result<unsigned> {
        BOOST_ERROR("unexpected parent call");
        return wi::error::invalid_state;
    };
    auto const tail = [](std::size_t, unsigned last) -> boost::system::result<unsigned> {
        return last;
    };
    auto const empty = [] -> boost::system::result<unsigned> { return 0u; };
    auto const failed = wi::compute_root(std::array{1u, 2u}, state, parent, tail, empty);
    BOOST_TEST(failed.error() == wi::error::insufficient_capacity);
    BOOST_TEST(state.full() && state.front() == 1u);
}
}  // namespace

int main() {
    injected();
    external();
    return boost::report_errors();
}
