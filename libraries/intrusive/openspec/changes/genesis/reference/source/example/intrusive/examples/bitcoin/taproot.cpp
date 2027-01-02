// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/config.hpp>

#include <intrusive/examples/bitcoin/taproot.hpp>
#include "../support/sequence_fixture.hpp"

#include <webcpp/intrusive/algorithm/fold_hashes.hpp>

#include <algorithm>
#include <array>
#include <boost/system/result.hpp>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <span>

// BIP 341 wallet-test-vectors.json, scriptPubKey[5]. All keys and scripts are public.
namespace {
using boost::system::result;
using example::digest;
using example::from_hex;
namespace wi = webcpp::intrusive;
namespace btc = webcpp::intrusive::examples::bitcoin;
result<digest> script_root(bool reverse_pair);

void show_digest(char const* field_name, digest const& field_value) {
    std::printf("%s ", field_name);
    for (auto const byte_value : field_value) {
        std::printf("%02x", static_cast<unsigned>(byte_value));
    }
    std::puts("");
}
}  // namespace

// tag::anchors[]
namespace {
int run_example() {
    auto const root_value = script_root(false);
    auto const reversed_value = script_root(true);
    if (!root_value || !reversed_value || *root_value != *reversed_value ||
        *root_value !=
            from_hex("ccbd66c6f7e8fdab47b3a486f59d28262be857f30d4773f2d5ea47f7761ce0e2")) {
        return 1;
    }
    constexpr auto internal_key =
        from_hex("e0dfe2300b0dd746a3f8674dfd4525623639042569d829c7f0eed9602d263e6f");
    auto const tweak_value = btc::tweak_hash(internal_key, *root_value);
    if (!tweak_value ||
        *tweak_value !=
            from_hex("b57bfa183d28eeb6ad688ddaabb265b4a41fbf68e5fed2c72c74de70d5a786f4")) {
        return 1;
    }
    show_digest("Script root", *root_value);
    show_digest("Tweak hash", *tweak_value);
    return 0;
}
}  // namespace

int main() {
#ifdef WEBCPP_HAS_EXCEPTIONS
    try {
        return run_example();
    } catch (...) {
        return 2;
    }
#else
    return run_example();
#endif
}

// end::anchors[]

namespace {
struct script_pair {
    std::array<digest, 2> hashes{};
    std::size_t used = 0;
};

result<digest> script_leaf(std::size_t leaf_index) {
    constexpr std::array public_keys{
        from_hex("72ea6adcf1d371dea8fba1035a09f3d24ed5a059799bae114084130ee5898e69"),
        from_hex("2352d137f2f3ab38d1eaa976758873377fa5ebb817372c71e2c542313d4abda8"),
        from_hex("7337c0dd4253cb86f2c43a2351aadd82cccb12a172cd120452b9bb8324f2186a"),
    };
    // In this fixture a script pushes an x-only key and performs OP_CHECKSIG.
    std::array<std::uint8_t, 34> script_bytes{};
    script_bytes.front() = 32;
    script_bytes.back() = 0xac;
    auto const& leaf_key = public_keys[leaf_index];
    std::ranges::copy(leaf_key, script_bytes.begin() + 1);
    return btc::tapleaf_hash(0xc0, script_bytes);
}

// tag::script-root[]
result<digest> script_root(bool reverse_pair) {
    // Two child positions per branch. The grouping is (A, (B, C)).
    auto children = [reverse_pair](unsigned node_id,
                                   std::size_t child_id) -> result<std::optional<unsigned>> {
        if (node_id < 3 || child_id >= 2) {
            return std::nullopt;
        }
        auto const side_index = reverse_pair ? 1 - child_id : child_id;
        constexpr std::array branch_links{1u, 2u, 0u, 3u};
        return branch_links[((static_cast<std::size_t>(node_id) - 3) * 2) + side_index];
    };
    auto start = [](unsigned) -> result<script_pair> { return script_pair{}; };
    auto accept = [](script_pair& current_pair, digest child_hash) -> result<void> {
        if (current_pair.used == 2) {
            return wi::error::invalid_parameters;
        }
        current_pair.hashes[current_pair.used++] = child_hash;
        return {};
    };
    auto const finish = [](unsigned node_id, script_pair const& completed) -> result<digest> {
        if (node_id < 3) {
            return script_leaf(node_id);
        }
        if (completed.used != 2) {
            return wi::error::missing_node;
        }
        auto const& pair_values = completed.hashes;
        return btc::tapbranch_hash(pair_values[0], pair_values[1]);
    };
    auto const discard = [](unsigned, digest const&) -> result<void> { return {}; };
    std::array<wi::fold_frame<unsigned, script_pair>, 3> stack_frames;
    return wi::fold_hashes(4u, children, start, accept, finish, discard, std::span(stack_frames));
}

// end::script-root[]
}  // namespace
