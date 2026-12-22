// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BITCOIN_CHAIN_HPP
#define WEBCPP_BITCOIN_CHAIN_HPP

#include <atomic>
#include <string_view>
#include <webcpp/bitcoin/primitives.hpp>

namespace webcpp::bitcoin {
/** Instance and mutation sequence. A stamp is meaningful only in its originating manager. */
struct revision {
    std::uint64_t instance, number;
    bool operator==(revision const&) const = default;
};
enum class event_kind {
    check,
    pow,
    connect,
    disconnect,
    tip,
    warning,
    fatal,
    flush,
    progress,
    header,
    unset,
    log
};

/** Notification copied before the native callback returns. Text truncation is explicit. */
struct event {
    event_kind kind;
    block_hash hash{};
    std::uint64_t instance{};
    std::uint32_t reason{};
    byte mode{};
    std::array<char, 192> message{};
    bool truncated{};
};

namespace detail {
inline std::atomic_uint64_t next_instance{1};
}

/** Owns at most 64 copied events. Full queues drop new arrivals and count each loss. */
class event_queue {
    std::mutex gate;
    std::array<event, 64> buf{};
    size_t first{}, used{};
    std::atomic_uint64_t dropped{};
    template <class, network>
    friend class chainstate;
    friend class logger;

    void push(event e) noexcept {
        std::lock_guard lock(gate);
        if (used == buf.size()) {
            ++dropped;
            return;
        }
        e.instance = instance;
        buf[(first + used++) % buf.size()] = e;
    }

    static void text(void* q, event_kind k, const char* p, size_t n, unsigned code = 0) noexcept {
        event e{k};
        e.reason = code;
        e.truncated = n >= e.message.size();
        if (n)
            std::copy_n(p, std::min(n, e.message.size() - 1), e.message.begin());
        static_cast<event_queue*>(q)->push(e);
    }

    template <event_kind K>
    static void deliver(void* q, btck_Block* b, const btck_BlockTreeEntry* entry) noexcept {
        auto owner = detail::own<btck_block_destroy>(b);
        static_cast<event_queue*>(q)->push(
            {K, detail::hash(btck_block_tree_entry_get_block_hash(entry))});
    }

    static void checked(void* q, btck_Block* b, const btck_BlockValidationState* s) noexcept {
        auto owner = detail::own<btck_block_destroy>(b);
        auto h = detail::own<btck_block_hash_destroy>(btck_block_get_hash(b));
        auto& queue = *static_cast<event_queue*>(q);
        if (!h) {
            ++queue.dropped;
            return;
        }
        queue.push({event_kind::check, detail::hash(h.get()), 0,
                    btck_block_validation_state_get_block_validation_result(s),
                    btck_block_validation_state_get_validation_mode(s)});
    }

    auto validation() {
        return btck_ValidationInterfaceCallbacks{this,
                                                 nullptr,
                                                 checked,
                                                 deliver<event_kind::pow>,
                                                 deliver<event_kind::connect>,
                                                 deliver<event_kind::disconnect>};
    }

    auto notifications() {
        return btck_NotificationInterfaceCallbacks{
            this,
            nullptr,
            [](void* q, byte, const btck_BlockTreeEntry* i, double) noexcept {
                static_cast<event_queue*>(q)->push(
                    {event_kind::tip, detail::hash(btck_block_tree_entry_get_block_hash(i))});
            },
            [](void* q, byte, std::int64_t, std::int64_t, int) noexcept {
                static_cast<event_queue*>(q)->push({event_kind::header});
            },
            [](void* q, const char* p, size_t n, int pc, int) noexcept {
                text(q, event_kind::progress, p, n, pc);
            },
            [](void* q, byte w, const char* p, size_t n) noexcept {
                text(q, event_kind::warning, p, n, w);
            },
            [](void* q, byte w) noexcept { text(q, event_kind::unset, nullptr, 0, w); },
            [](void* q, const char* p, size_t n) noexcept { text(q, event_kind::flush, p, n); },
            [](void* q, const char* p, size_t n) noexcept { text(q, event_kind::fatal, p, n); }};
    }

public:
    const std::uint64_t instance = detail::next_instance++;

    auto lost() const { return dropped.load(); }

    std::optional<event> pop() {
        std::lock_guard lock(gate);
        if (!used)
            return {};
        auto e = buf[first];
        first = (first + 1) % buf.size();
        --used;
        return e;
    }
};
enum class rebuild { none, chain, all };

/** Directories are borrowed through open. Database rebuild options may erase state. */
struct settings {
    std::string_view data, blocks;
    int workers = 0;
    std::uint64_t cache = 0;
    bool memory_index = false, memory_chain = false;
    rebuild wipe = rebuild::none;
};

/** Records native disposition and the submitted body. Consult the chain separately for membership.
 */
struct receipt {
    revision operation;
    block submitted;
    int disposition;
    bool fresh;
    // Cumulative event loss at return. Further asynchronous events may still arrive.
    std::uint64_t lost_events;
};

struct coin {
    webcpp::bitcoin::height created;
    bool coinbase;
    output_view output;
};

/** A shared manager. Copies serialize operations on the same revision and close together. */
template <class B, network N>
class chainstate {
    static_assert(supports_v<B, capability::chain>);
    using entry = btck_BlockTreeEntry const*;

    struct state {
        resource* mem;
        std::mutex gate;
        std::shared_ptr<event_queue> queue;
        revision current;
        parameters<N> params;
        std::unique_ptr<btck_Context, decltype(&btck_context_destroy)> context{
            nullptr, btck_context_destroy};
        std::unique_ptr<btck_ChainstateManager, decltype(&btck_chainstate_manager_destroy)> manager{
            nullptr, btck_chainstate_manager_destroy};

        state(resource* r, parameters<N> p)
            : mem(r),
              queue(std::allocate_shared<event_queue>(
                  std::pmr::polymorphic_allocator<event_queue>(r))),
              current{queue->instance, 0},
              params(std::move(p)) {}
    };

    std::shared_ptr<state> s;

    explicit chainstate(std::shared_ptr<state> v) : s(std::move(v)) {}

    entry find(block_hash h) const {
        auto id = detail::own<btck_block_hash_destroy>(btck_block_hash_create(h.value.data()));
        return btck_chainstate_manager_get_block_tree_entry_by_hash(s->manager.get(), id.get());
    }

public:
    struct observation {
        block_hash hash;
        webcpp::bitcoin::height height;
        revision stamp;
    };

private:
    result<observation> observe(entry i) const {
        if (!i)
            return failure(error::unavailable);
        return observation{detail::hash(btck_block_tree_entry_get_block_hash(i)),
                           {btck_block_tree_entry_get_height(i)},
                           s->current};
    }

    result<entry> resolve(observation const& o) const {
        if (o.stamp.instance != s->current.instance)
            return failure(error::instance);
        if (!s->manager)
            return failure(error::closed);
        auto i = find(o.hash);
        if (!i)
            return failure(error::unavailable);
        return i;
    }

public:
    chainstate(chainstate const&) = default;
    chainstate& operator=(chainstate const&) = default;

    static result<chainstate> open(settings opts, parameters<N> p = {},
                                   resource* r = std::pmr::get_default_resource()) {
        if (opts.data.empty() || opts.blocks.empty() || opts.data.find(char{}) != opts.data.npos ||
            opts.blocks.find(char{}) != opts.blocks.npos || opts.workers < 0 || opts.workers > 15)
            return failure(error::range);
        auto st =
            std::allocate_shared<state>(std::pmr::polymorphic_allocator<state>(r), r, std::move(p));
        auto params = st->params.native();
        auto co = detail::own<btck_context_options_destroy>(btck_context_options_create());
        if (!params || !co)
            return failure(error::backend);
        btck_context_options_set_chainparams(co.get(), params.get());
        btck_context_options_set_validation_interface(co.get(), st->queue->validation());
        btck_context_options_set_notifications(co.get(), st->queue->notifications());
        st->context.reset(btck_context_create(co.get()));
        if (!st->context)
            return failure(error::backend);
        auto mo = detail::own<btck_chainstate_manager_options_destroy>(
            btck_chainstate_manager_options_create(st->context.get(), opts.data.data(),
                                                   opts.data.size(), opts.blocks.data(),
                                                   opts.blocks.size()));
        if (!mo)
            return failure(error::backend);
        btck_chainstate_manager_options_set_worker_threads_num(mo.get(), opts.workers);
        if (opts.cache &&
            btck_chainstate_manager_options_set_database_cache_bytes(mo.get(), opts.cache))
            return failure(error::range);
        btck_chainstate_manager_options_update_block_tree_db_in_memory(mo.get(), opts.memory_index);
        btck_chainstate_manager_options_update_chainstate_db_in_memory(mo.get(), opts.memory_chain);
        if (btck_chainstate_manager_options_set_wipe_dbs(mo.get(), opts.wipe == rebuild::all,
                                                         opts.wipe != rebuild::none))
            return failure(error::backend);
        st->manager.reset(btck_chainstate_manager_create(mo.get()));
        if (!st->manager ||
            btck_chainstate_manager_import_blocks(st->manager.get(), nullptr, nullptr, 0))
            return failure(error::backend);
        return chainstate(st);
    }

    auto events() const { return s->queue; }

    void close() {
        std::lock_guard l(s->gate);
        s->manager.reset();
        s->context.reset();
    }

    result<void> interrupt() {
        std::lock_guard l(s->gate);
        if (!s->context)
            return failure(error::closed);
        if (btck_context_interrupt(s->context.get()))
            return failure(error::backend);
        return {};
    }

    result<observation> previous(observation o) const {
        std::lock_guard l(s->gate);
        auto i = resolve(o);
        if (!i)
            return i.error();
        return observe(btck_block_tree_entry_get_previous(*i));
    }

    result<header> inspect(observation o) const {
        std::lock_guard l(s->gate);
        auto i = resolve(o);
        if (!i)
            return i.error();
        auto h = detail::own<btck_block_header_destroy>(btck_block_tree_entry_get_block_header(*i));
        header_bytes buf;
        if (!h || btck_block_header_to_bytes(h.get(), buf.data()))
            return failure(error::unavailable);
        return header::parse(buf);
    }

    struct header_receipt {
        revision operation;
        block_hash submitted;
        byte mode;
        std::uint32_t reason;
    };

    result<header_receipt> process_header(header_bytes const& raw,
                                          std::optional<revision> expected = {}) {
        std::lock_guard l(s->gate);
        if (!s->manager)
            return failure(error::closed);
        if (expected && *expected != s->current)
            return failure(error::stale);
        auto h = detail::own<btck_block_header_destroy>(
            btck_block_header_create(raw.data(), raw.size()));
        if (!h)
            return failure(error::malformed);
        auto id = detail::own<btck_block_hash_destroy>(btck_block_header_get_hash(h.get()));
        if (!id)
            return failure(error::backend);
        ++s->current.number;
        auto v = detail::own<btck_block_validation_state_destroy>(
            btck_chainstate_manager_process_block_header(s->manager.get(), h.get()));
        if (!v)
            return failure(error::backend);
        return header_receipt{s->current, detail::hash(id.get()),
                              btck_block_validation_state_get_validation_mode(v.get()),
                              btck_block_validation_state_get_block_validation_result(v.get())};
    }

    result<revision> import_files(std::span<const std::string_view> paths,
                                  std::optional<revision> expected = {}) {
        std::lock_guard l(s->gate);
        if (!s->manager)
            return failure(error::closed);
        if (expected && *expected != s->current)
            return failure(error::stale);
        if (paths.size() > UINT32_MAX)
            return failure(error::range);
        std::pmr::vector<const char*> names(s->mem);
        std::pmr::vector<std::size_t> lengths(s->mem);
        for (auto p : paths) {
            if (p.empty() || p.find(char{}) != p.npos)
                return failure(error::range);
            names.push_back(p.data());
            lengths.push_back(p.size());
        }
        ++s->current.number;
        if (btck_chainstate_manager_import_blocks(s->manager.get(), names.data(), lengths.data(),
                                                  paths.size()))
            return failure(error::backend);
        return s->current;
    }

    result<observation> tip() const {
        std::lock_guard l(s->gate);
        if (!s->manager)
            return failure(error::closed);
        auto c = btck_chainstate_manager_get_active_chain(s->manager.get());
        auto n = btck_chain_get_height(c);
        if (n < 0)
            return failure(error::unavailable);
        return observe(btck_chain_get_by_height(c, n));
    }

    result<observation> lookup(block_hash h) const {
        std::lock_guard l(s->gate);
        if (!s->manager)
            return failure(error::closed);
        return observe(find(h));
    }

    result<observation> best() const {
        std::lock_guard l(s->gate);
        if (!s->manager)
            return failure(error::closed);
        return observe(btck_chainstate_manager_get_best_entry(s->manager.get()));
    }

    result<observation> ancestor(observation o, height h) const {
        std::lock_guard l(s->gate);
        auto i = resolve(o);
        if (!i)
            return i.error();
        if (h.value < 0 || h.value > btck_block_tree_entry_get_height(*i))
            return failure(error::range);
        return observe(btck_block_tree_entry_get_ancestor(*i, h.value));
    }

    result<bool> contains(observation o) const {
        std::lock_guard l(s->gate);
        auto i = resolve(o);
        if (!i)
            return i.error();
        return btck_chain_contains(btck_chainstate_manager_get_active_chain(s->manager.get()),
                                   *i) == 1;
    }

    result<block> read(observation o) const {
        std::lock_guard l(s->gate);
        auto i = resolve(o);
        if (!i)
            return i.error();
        auto b = btck_block_read(s->manager.get(), *i);
        if (!b)
            return failure(error::unavailable);
        return block(b, s->mem);
    }

    result<receipt> process(block const& b, std::optional<revision> expected = {}) {
        std::lock_guard l(s->gate);
        if (!s->manager)
            return failure(error::closed);
        if (expected && *expected != s->current)
            return failure(error::stale);
        auto data = b.serialize();
        if (!data)
            return data.error();
        auto fresh = block::parse(*data, s->mem);
        if (!fresh)
            return fresh.error();
        int added = 0;
        ++s->current.number;
        int code =
            btck_chainstate_manager_process_block(s->manager.get(), fresh->ptr.get(), &added);
        return receipt{s->current, b, code, added != 0, s->queue->lost()};
    }

    result<receipt> process(checked_block<N> const& b, std::optional<revision> expected = {}) {
        if (!b.matches(s->params))
            return failure(error::parameters);
        return process(b.get(), expected);
    }

    result<coin> undo(observation o, transaction_index tx, input_index in) const {
        std::lock_guard l(s->gate);
        auto i = resolve(o);
        if (!i)
            return i.error();
        if (!tx.value)
            return failure(error::range);
        auto u = detail::own<btck_block_spent_outputs_destroy>(
            btck_block_spent_outputs_read(s->manager.get(), *i));
        if (!u)
            return failure(error::unavailable);
        if (tx.value > btck_block_spent_outputs_count(u.get()))
            return failure(error::range);
        auto spent =
            btck_block_spent_outputs_get_transaction_spent_outputs_at(u.get(), tx.value - 1);
        if (in.value >= btck_transaction_spent_outputs_count(spent))
            return failure(error::range);
        auto c = btck_transaction_spent_outputs_get_coin_at(spent, in.value);
        auto out = detail::output(btck_coin_get_output(c), s->mem);
        if (!out)
            return out.error();
        return coin{{static_cast<std::int32_t>(btck_coin_confirmation_height(c))},
                    btck_coin_is_coinbase(c) != 0,
                    std::move(*out)};
    }
};
}  // namespace webcpp::bitcoin

#endif  // WEBCPP_BITCOIN_CHAIN_HPP
