// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BITCOIN_PRIMITIVES_HPP
#define WEBCPP_BITCOIN_PRIMITIVES_HPP

#include <bitcoinkernel.h>
#include <algorithm>
#include <memory>
#include <mutex>
#include <ranges>
#include <variant>
#include <webcpp/bitcoin/values.hpp>

namespace webcpp::bitcoin {
namespace detail {
template <auto Destroy, class T>
auto own(T* p) {
    return std::unique_ptr<T, decltype(Destroy)>(p, Destroy);
}

template <auto Destroy, class T>
std::shared_ptr<const T> retain(T* p, resource* r) {
    return {p, Destroy, std::pmr::polymorphic_allocator<T>(r)};
}

inline int append(const void* p, std::size_t n, void* ctx) noexcept {
    if (!n)
        return 0;
#ifndef WEBCPP_BITCOIN_NO_EXCEPTIONS
    try {
#endif
        auto& v = *static_cast<bytes*>(ctx);
        auto first = static_cast<const byte*>(p);
        v.insert(v.end(), first, first + n);
        return 0;
#ifndef WEBCPP_BITCOIN_NO_EXCEPTIONS
    } catch (...) {
        return -1;
    }
#endif
}

inline block_hash hash(const btck_BlockHash* h) {
    block_hash out;
    btck_block_hash_to_bytes(h, out.value.data());
    return out;
}

inline txid id(const btck_Txid* h) {
    txid out;
    btck_txid_to_bytes(h, out.value.data());
    return out;
}
}  // namespace detail

/** A network family and optional Signet challenge. Equality compares the complete domain. */
template <network N>
class parameters {
    std::optional<bytes> challenge;

public:
    static parameters custom(bytes data)
        requires std::same_as<N, signet>
    {
        parameters p;
        p.challenge.emplace(std::move(data));
        return p;
    }

    bool operator==(parameters const&) const = default;

private:
    friend class block;
    template <class, network>
    friend class chainstate;

    auto native() const {
        constexpr auto type = std::same_as<N, mainnet>    ? btck_ChainType_MAINNET
                              : std::same_as<N, testnet>  ? btck_ChainType_TESTNET
                              : std::same_as<N, testnet4> ? btck_ChainType_TESTNET_4
                              : std::same_as<N, regtest>  ? btck_ChainType_REGTEST
                                                          : btck_ChainType_SIGNET;
        return detail::own<btck_chain_parameters_destroy>(
            challenge ? btck_chain_parameters_create_signet(challenge->data(), challenge->size())
                      : btck_chain_parameters_create(type));
    }
};

struct header {
    header_bytes data;
    block_hash hash, previous;
    timestamp time;
    bits difficulty;
    version format;
    nonce proof;

    static result<header> parse(wire w) {
        if (w.size() != 80)
            return failure(error::size);
        auto h = detail::own<btck_block_header_destroy>(btck_block_header_create(w.data(), 80));
        if (!h)
            return failure(error::malformed);
        auto id = detail::own<btck_block_hash_destroy>(btck_block_header_get_hash(h.get()));
        header out{};
        if (!id || btck_block_header_to_bytes(h.get(), out.data.data()))
            return failure(error::backend);
        out.hash = detail::hash(id.get());
        out.previous = detail::hash(btck_block_header_get_prev_hash(h.get()));
        out.time = {btck_block_header_get_timestamp(h.get())};
        out.difficulty = {btck_block_header_get_bits(h.get())};
        out.format = {btck_block_header_get_version(h.get())};
        out.proof = {btck_block_header_get_nonce(h.get())};
        return out;
    }

    template <size_t N>
        requires(N != 80)
    static result<header> parse(std::array<byte, N> const&) = delete;
    template <size_t N>
        requires(N != 80 && N != std::dynamic_extent)
    static result<header> parse(std::span<const byte, N>) = delete;
};

/** Detached output data. Its allocation resource must outlive the script buffer. */
struct output_view {
    raw_satoshi_value amount;
    script_pubkey script;
};

/** Detached input data with an ordered witness stack. */
struct input_view {
    outpoint point;
    sequence seq;
    script_sig unlocking;
    std::pmr::vector<bytes> stack;
};

namespace detail {
inline result<output_view> output(const btck_TransactionOutput* o, resource* r) {
    if (!o)
        return failure(error::unavailable);
    bytes v(r);
    if (btck_script_pubkey_to_bytes(btck_transaction_output_get_script_pubkey(o), append, &v))
        return failure(error::backend);
    return output_view{{btck_transaction_output_get_amount(o)}, {std::move(v)}};
}
}  // namespace detail

/** A completed check. Only a successful check issues immutable evidence. */
template <class T>
struct verdict {
    std::optional<T> accepted;
    byte mode;
    std::uint32_t reason;
};
class transaction;
class block;

/** Proof of one specific completed check. The referenced object lives as long as its evidence. */
template <class T, class Domain = std::monostate>
class evidence {
    friend T;
    std::shared_ptr<const T> object;
    Domain domain;

    explicit evidence(T const& t, resource* r, Domain d = {})
        : object(std::allocate_shared<T>(std::pmr::polymorphic_allocator<T>(r), t)),
          domain(std::move(d)) {}

public:
    evidence(evidence const&) = default;
    evidence& operator=(evidence const&) = default;

    T const& get() const& { return *object; }

    bool matches(Domain const& d) const { return domain == d; }
};

using checked_transaction = evidence<transaction>;

/** An immutable imported transaction. A moved-from handle reports zero counts and rejects
 * operations. */
class transaction {
    friend class block;
    template <script_backend, class>
    friend class prepared_transaction;
    std::shared_ptr<const btck_Transaction> ptr;
    resource* mem;

    transaction(btck_Transaction* p, resource* r)
        : ptr(detail::retain<btck_transaction_destroy>(p, r)), mem(r) {}

public:
    static result<transaction> parse(wire w, resource* r = std::pmr::get_default_resource()) {
        auto p = btck_transaction_create(w.data(), w.size());
        if (!p)
            return failure(error::malformed);
        return transaction(p, r);
    }

    result<bytes> serialize() const {
        if (!ptr)
            return failure(error::empty);
        bytes v(mem);
        if (btck_transaction_to_bytes(ptr.get(), detail::append, &v))
            return failure(error::backend);
        return v;
    }

    static result<transaction> parse_exact(wire w, resource* r = std::pmr::get_default_resource()) {
        auto t = parse(w, r);
        if (!t)
            return t.error();
        auto v = t->serialize();
        if (!v)
            return v.error();
        if (!std::ranges::equal(*v, w))
            return failure(error::encoding);
        return t;
    }

    result<txid> id() const {
        if (!ptr)
            return failure(error::empty);
        return detail::id(btck_transaction_get_txid(ptr.get()));
    }

    result<locktime> lock() const {
        if (!ptr)
            return failure(error::empty);
        return locktime{btck_transaction_get_locktime(ptr.get())};
    }

    input_count inputs() const { return {ptr ? btck_transaction_count_inputs(ptr.get()) : 0}; }

    output_count outputs() const { return {ptr ? btck_transaction_count_outputs(ptr.get()) : 0}; }

    result<output_view> output(output_index i) const {
        if (i.value >= outputs().value)
            return failure(error::range);
        return detail::output(btck_transaction_get_output_at(ptr.get(), i.value), mem);
    }

    result<input_view> input(input_index i) const {
        if (i.value >= inputs().value)
            return failure(error::range);
        auto in = btck_transaction_get_input_at(ptr.get(), i.value);
        auto op = btck_transaction_input_get_out_point(in);
        input_view v{{detail::id(btck_transaction_out_point_get_txid(op)),
                      {btck_transaction_out_point_get_index(op)}},
                     {btck_transaction_input_get_sequence(in)},
                     {bytes(mem)},
                     std::pmr::vector<bytes>(mem)};
        if (btck_transaction_input_get_script_sig(in, detail::append, &v.unlocking.data))
            return failure(error::backend);
        auto stack = btck_transaction_input_get_witness_stack(in);
        for (size_t j = 0; j < btck_witness_stack_count_items(stack); ++j)
            if (btck_witness_stack_get_item_at(stack, j, detail::append, &v.stack.emplace_back()))
                return failure(error::backend);
        return v;
    }

    result<verdict<checked_transaction>> check() const {
        if (!ptr)
            return failure(error::empty);
        auto s = detail::own<btck_tx_validation_state_destroy>(btck_tx_validation_state_create());
        if (!s)
            return failure(error::backend);
        bool ok = btck_transaction_check(ptr.get(), s.get());
        verdict<checked_transaction> v{{},
                                       btck_tx_validation_state_get_validation_mode(s.get()),
                                       btck_tx_validation_state_get_tx_validation_result(s.get())};
        if (ok)
            v.accepted = checked_transaction(*this, mem);
        return v;
    }
};

template <network N>
using checked_block = evidence<block, parameters<N>>;

/** An immutable block. Each check uses an independent native representation to isolate caches. */
class block {
    template <class, network>
    friend class chainstate;
    std::shared_ptr<const btck_Block> ptr;
    resource* mem;

    block(btck_Block* p, resource* r) : ptr(detail::retain<btck_block_destroy>(p, r)), mem(r) {}

public:
    static result<block> parse(wire w, resource* r = std::pmr::get_default_resource()) {
        auto p = btck_block_create(w.data(), w.size());
        if (!p)
            return failure(error::malformed);
        return block(p, r);
    }

    result<bytes> serialize() const {
        if (!ptr)
            return failure(error::empty);
        bytes v(mem);
        if (btck_block_to_bytes(ptr.get(), detail::append, &v))
            return failure(error::backend);
        return v;
    }

    static result<block> parse_exact(wire w, resource* r = std::pmr::get_default_resource()) {
        auto t = parse(w, r);
        if (!t)
            return t.error();
        auto v = t->serialize();
        if (!v)
            return v.error();
        if (!std::ranges::equal(*v, w))
            return failure(error::encoding);
        return t;
    }

    result<block_hash> hash() const {
        if (!ptr)
            return failure(error::empty);
        auto h = detail::own<btck_block_hash_destroy>(btck_block_get_hash(ptr.get()));
        if (!h)
            return failure(error::backend);
        return detail::hash(h.get());
    }

    result<header> inspect() const {
        if (!ptr)
            return failure(error::empty);
        auto h = detail::own<btck_block_header_destroy>(btck_block_get_header(ptr.get()));
        header_bytes buf;
        if (!h || btck_block_header_to_bytes(h.get(), buf.data()))
            return failure(error::backend);
        return header::parse(buf);
    }

    transaction_count size() const { return {ptr ? btck_block_count_transactions(ptr.get()) : 0}; }

    result<transaction> at(transaction_index i) const {
        if (i.value >= size().value)
            return failure(error::range);
        return transaction(btck_transaction_copy(btck_block_get_transaction_at(ptr.get(), i.value)),
                           mem);
    }

    template <network N>
    result<verdict<checked_block<N>>> check(parameters<N> const& p) const {
        auto w = serialize();
        if (!w)
            return w.error();
        auto isolated = parse(*w, mem);
        if (!isolated)
            return isolated.error();
        auto params = p.native();
        auto s =
            detail::own<btck_block_validation_state_destroy>(btck_block_validation_state_create());
        if (!params || !s)
            return failure(error::backend);
        bool ok = btck_block_check(isolated->ptr.get(),
                                   btck_chain_parameters_get_consensus_params(params.get()),
                                   btck_BlockCheckFlags_ALL, s.get());
        verdict<checked_block<N>> v{
            {},
            btck_block_validation_state_get_validation_mode(s.get()),
            btck_block_validation_state_get_block_validation_result(s.get())};
        if (ok)
            v.accepted = checked_block<N>(*this, mem, p);
        return v;
    }
};
}  // namespace webcpp::bitcoin

#endif  // WEBCPP_BITCOIN_PRIMITIVES_HPP
