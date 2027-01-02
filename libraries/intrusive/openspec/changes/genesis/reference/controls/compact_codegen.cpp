// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <intrusive/examples/mssmt/tree.hpp>
#include <webcpp/intrusive/compressed_sparse_tree.hpp>

#include <boost/system/error_code.hpp>
#include <boost/system/result.hpp>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <span>

// This control uses the same SHA-256, zero chain, ordered sums, checked result
// and secure state cleanup as the wrapped operations. Both paths publish the
// outgoing value only after every callback succeeds.
namespace codegen {
namespace wi = webcpp::intrusive;
namespace ms = wi::examples::mssmt;
using result = boost::system::result<ms::sum>;
using status = boost::system::error_code;
using reducer = wi::trees::reduction_traits<wi::lifted_layout>;
using storage = wi::compressed_sparse_aos<ms::sum, 256, std::uint16_t>;
using model = wi::basic_compressed_sparse_tree<
    ms::sum, wi::storage<storage>,
    wi::materialization<wi::compressed_commitments<wi::patricia_paths>>,
    wi::sparse_empty<ms::zero_table>, wi::sparse_parent<ms::branch>>;
using workspace = std::array<model::frame_type, model::workspace_size>;

struct path {
    ms::key address{};
    ms::sum leaf{};
    std::size_t source{};
    std::size_t target{};
    ms::zero_table zeros{};
    ms::branch parent{};
};

struct singleton {
    ms::key address{};
    ms::sum leaf{};
    ms::sum root{};
};

result manual(path const& p) {
    if (p.source > 256 || p.target > p.source)
        return wi::error::invalid_parameters;
    ms::sum current = p.leaf;
    for (auto d = p.source; d > p.target; --d) {
        auto empty = p.zeros(256 - d);
        if (!empty)
            return empty.error();
        bool right = ((p.address[(d - 1) / 8] >> ((d - 1) % 8)) & 1u) != 0;
        auto next = p.parent(257 - d, right ? *empty : current, right ? current : *empty);
        if (!next)
            return next.error();
        current = *next;
    }
    return current;
}

bool deliver(result const& candidate, ms::sum& output, status& ec) {
    if (!candidate) {
        ec = candidate.error();
        return false;
    }
    output = *candidate;
    ec.clear();
    return true;
}

extern "C" bool direct_lift(path const& p, ms::sum& out, status& ec) {
    return deliver(manual(p), out, ec);
}

extern "C" bool trait_lift(path const& p, ms::sum& out, status& ec) {
    return deliver(reducer::lift<256>(p.leaf, p.address, p.source, p.target, wi::lsb_path<256>{},
                                      p.zeros, p.parent),
                   out, ec);
}

// For both update probes the tree has exactly one slot and already holds
// a single key. The control can thus specialize the general edit path.
extern "C" bool direct_replace(singleton& tree, path const& p, status& ec) {
    // Preflight resources before checking a proposed commitment.
    if (p.address != tree.address) {
        ec = wi::error::insufficient_capacity;
        return false;
    }
    auto zero = p.zeros(0);
    if (!zero) {
        ec = zero.error();
        return false;
    }
    if (p.leaf == *zero) {
        ec = wi::error::invalid_parameters;
        return false;
    }
    auto next = manual({p.address, p.leaf, 256, 0, p.zeros, p.parent});
    if (!deliver(next, tree.root, ec))
        return false;
    tree.leaf = p.leaf;
    return true;
}

extern "C" bool generic_replace(model& tree, path const& p, workspace& work, status& ec) {
    auto update = tree.insert_or_assign(p.address, p.leaf, work);
    ec = update.error();
    return update.has_value();
}
}  // namespace codegen

#if defined(WEBCPP_TEST_COMPACT_DRIVER)
int main() {
    using namespace codegen;
    ms::empty_chain chain{};
    if (!ms::fill(chain))
        return 1;
    path p{ms::key{0x80, 0x03}, *ms::leaf("replacement", 5), 256, 0, {&chain}, {&chain, false}};
    singleton direct{p.address, p.leaf, {}};
    std::array<storage::slot_type, 1> slots{};
    storage arena{slots};
    model generic{arena, p.zeros, p.parent};
    workspace work{};
    if (!generic.insert_or_assign(p.address, p.leaf, work))
        return 2;
    ms::sum a{}, b{};
    status left, right;
    for (std::size_t target = 0; target <= 257; ++target) {
        p.target = target;
        if (direct_lift(p, a, left) != trait_lift(p, b, right) || a != b || left != right)
            return 3;
    }
    p.target = 0;
    if (!direct_replace(direct, p, left) || !generic_replace(generic, p, work, right) ||
        left != right || generic.root() != direct.root)
        return 4;
    auto previous = direct.root;
    p.leaf = chain[0];
    if (direct_replace(direct, p, left) || generic_replace(generic, p, work, right) ||
        left != right || generic.root() != previous || direct.root != previous)
        return 5;
    p.address[31] ^= 0x80;
    if (direct_replace(direct, p, left) || generic_replace(generic, p, work, right) ||
        left != wi::error::insufficient_capacity || left != right || generic.root() != previous ||
        direct.root != previous)
        return 7;
    p.leaf = *ms::leaf("next", 7);
    if (direct_replace(direct, p, left) || generic_replace(generic, p, work, right) ||
        left != right || generic.root() != previous || direct.root != previous)
        return 6;
    p.address[31] ^= 0x80;

    std::puts("name,round,repetitions,ns_per_call,cpu_ns_per_call,check");
    for (std::size_t round = 0; round <= 21; ++round) {
        for (std::size_t i = 0; i < 4; ++i) {
            auto id = (round + i) % 4;
            auto cpu_start = std::clock();
            auto start = std::chrono::steady_clock::now();
            std::uint64_t digest = 0;
            for (std::uint8_t j = 0; j < 16; ++j) {
                p.leaf.digest[0] = j;
                switch (id) {
                    case 0:
                        if (!direct_lift(p, a, left))
                            return 7;
                        digest += a.digest[0];
                        break;
                    case 1:
                        if (!trait_lift(p, b, right))
                            return 8;
                        digest += b.digest[0];
                        break;
                    case 2:
                        if (!direct_replace(direct, p, left))
                            return 9;
                        digest += direct.root.digest[0];
                        break;
                    default:
                        if (!generic_replace(generic, p, work, right))
                            return 10;
                        digest += generic.root()->digest[0];
                        break;
                }
            }
            auto delta =
                std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - start);
            auto cpu_delta = std::clock() - cpu_start;
            if (cpu_delta <= 0)
                return 12;
            if (round)
                std::printf("%zu,%zu,16,%.3f,%.3f,%llu\n", id, round, delta.count() / 16.,
                            1.e9 * static_cast<double>(cpu_delta) / (16. * CLOCKS_PER_SEC),
                            static_cast<unsigned long long>(digest));
        }
        if (a != b || a != direct.root || generic.root() != direct.root)
            return 11;
    }
}
#endif
