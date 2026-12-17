// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BITCOIN_CONSENSUS_HPP
#define WEBCPP_BITCOIN_CONSENSUS_HPP

#include <webcpp/bitcoin/primitives.hpp>

namespace webcpp::bitcoin {
/** A requested set of script flags. This does not establish historical activation. */
class profile {
    std::uint32_t flags;

    constexpr explicit profile(std::uint32_t f) : flags(f) {}

    static constexpr bool allowed(std::uint32_t f) {
        return !(f & ~btck_ScriptVerificationFlags_ALL) &&
               (!(f & btck_ScriptVerificationFlags_WITNESS) ||
                (f & btck_ScriptVerificationFlags_P2SH));
    }

public:
    static result<profile> make(std::uint32_t f) {
        if (!allowed(f))
            return failure(error::profile);
        return profile(f);
    }

    template <std::uint32_t F>
        requires(allowed(F))
    static consteval profile fixed() {
        return profile(F);
    }

    constexpr auto value() const { return flags; }
};

/** Caller-supplied previous output. Alignment does not establish UTXO existence. */
struct prevout {
    outpoint point;
    money amount;
    script_pubkey script;
};

/** The script verdict and native status are reported independently. */
struct verification {
    bool passed;
    byte status;
};

/** Owns the exact transaction, aligned outputs and precomputation used by verify. */
template <script_backend B, class P = profile>
class prepared_transaction {
    using output_owner =
        std::unique_ptr<btck_TransactionOutput, decltype(&btck_transaction_output_destroy)>;
    using cache_owner = std::unique_ptr<btck_PrecomputedTransactionData,
                                        decltype(&btck_precomputed_transaction_data_destroy)>;
    transaction tx;
    P policy;
    std::pmr::vector<output_owner> retained;
    std::shared_ptr<std::mutex> gate;
    cache_owner cache{nullptr, btck_precomputed_transaction_data_destroy};

    prepared_transaction(transaction const& t, P p)
        : tx(t),
          policy(p),
          retained(t.mem),
          gate(std::allocate_shared<std::mutex>(
              std::pmr::polymorphic_allocator<std::mutex>(t.mem))) {}

public:
    static result<prepared_transaction> make(transaction const& t, std::span<const prevout> prev,
                                             P policy)
        requires std::same_as<P, profile>
    {
        if (prev.empty() || prev.size() != t.inputs().value)
            return failure(error::alignment);
        prepared_transaction prepared(t, policy);
        std::pmr::vector<const btck_TransactionOutput*> refs(t.mem);
        for (auto const& item : prev) {
            auto in = t.input({static_cast<std::uint32_t>(refs.size())});
            if (!in)
                return in.error();
            if (in->point != item.point)
                return failure(error::alignment);
            auto& raw = item.script.data;
            auto script = detail::own<btck_script_pubkey_destroy>(
                btck_script_pubkey_create(raw.data(), raw.size()));
            if (!script)
                return failure(error::backend);
            auto o = detail::own<btck_transaction_output_destroy>(
                btck_transaction_output_create(script.get(), item.amount.value()));
            if (!o)
                return failure(error::backend);
            refs.push_back(o.get());
            prepared.retained.push_back(std::move(o));
        }
        prepared.cache.reset(
            btck_precomputed_transaction_data_create(t.ptr.get(), refs.data(), refs.size()));
        if (!prepared.cache)
            return failure(error::backend);
        return prepared;
    }

    result<verification> verify(input_index i) const {
        if (!cache || i.value >= retained.size())
            return failure(error::range);
        std::lock_guard lock(*gate);
        auto o = retained[i.value].get();
        btck_ScriptVerifyStatus status{};
        auto ok = btck_script_pubkey_verify(btck_transaction_output_get_script_pubkey(o),
                                            btck_transaction_output_get_amount(o), tx.ptr.get(),
                                            cache.get(), i.value, policy.value(), &status);
        return verification{ok == 1, status};
    }
};

template <script_backend B = kernel>
inline auto prepare(transaction const& t, std::span<const prevout> prev, profile p) {
    return prepared_transaction<B>::make(t, prev, p);
}

struct draft_input {
    outpoint point;
    script_sig script;
    sequence seq;
};

struct draft_output {
    money amount;
    script_pubkey script;
};

inline result<verdict<checked_transaction>> materialize(
    std::span<const draft_input> inputs, std::span<const draft_output> outputs,
    resource* r = std::pmr::get_default_resource()) {
    if (inputs.empty() || outputs.empty() || inputs.size() > 100000 || outputs.size() > 111111)
        return failure(error::size);
    bytes v(r);
    auto put = [&](std::uint64_t n, unsigned width) {
        while (width--) {
            v.push_back(static_cast<byte>(n));
            n >>= 8;
        }
    };
    auto compact = [&](size_t n) {
        if (n < 253)
            put(n, 1);
        else if (n <= 65535) {
            put(253, 1);
            put(n, 2);
        } else {
            put(254, 1);
            put(n, 4);
        }
    };
    auto script = [&](bytes const& data) {
        compact(data.size());
        v.insert(v.end(), data.begin(), data.end());
    };
    put(2, 4);
    compact(inputs.size());
    for (auto const& in : inputs) {
        if (in.script.data.size() > 1000000 || v.size() > 1000000)
            return failure(error::size);
        auto& id = in.point.id.value;
        v.insert(v.end(), id.begin(), id.end());
        put(in.point.index.value, 4);
        script(in.script.data);
        put(in.seq.value, 4);
    }
    compact(outputs.size());
    auto total = money::constant<0>();
    for (auto const& out : outputs) {
        if (out.script.data.size() > 1000000 || v.size() > 1000000)
            return failure(error::size);
        auto sum = total.add(out.amount);
        if (!sum)
            return sum.error();
        total = *sum;
        put(out.amount.value(), 8);
        script(out.script.data);
    }
    put(0, 4);
    if (v.size() > 1000000)
        return failure(error::size);
    auto t = transaction::parse_exact(v, r);
    if (!t)
        return t.error();
    return t->check();
}

template <std::size_t Inputs, std::size_t Outputs>
    requires(Inputs > 0 && Outputs > 0)
inline auto materialize_fixed(std::array<draft_input, Inputs> const& ins,
                              std::array<draft_output, Outputs> const& outs,
                              resource* r = std::pmr::get_default_resource()) {
    return materialize(ins, outs, r);
}
}  // namespace webcpp::bitcoin

#endif  // WEBCPP_BITCOIN_CONSENSUS_HPP
