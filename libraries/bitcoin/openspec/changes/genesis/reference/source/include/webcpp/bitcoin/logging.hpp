// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BITCOIN_LOGGING_HPP
#define WEBCPP_BITCOIN_LOGGING_HPP

#include <webcpp/bitcoin/chain.hpp>

namespace webcpp::bitcoin {
enum class log_category : byte {
    all,
    bench,
    storage,
    coins,
    leveldb,
    mempool,
    prune,
    random,
    reindex,
    validation,
    kernel
};
enum class log_level : byte { trace, debug, info };

struct log_format {
    bool time = true, micros = false, threads = false, locations = false, levels = false;
};

/** A subscription to the process-wide logger. Coordinate configuration with every kernel user. */
class logger {
    std::shared_ptr<event_queue> queue;
    std::unique_ptr<btck_LoggingConnection, decltype(&btck_logging_connection_destroy)> connection{
        nullptr, btck_logging_connection_destroy};

    explicit logger(resource* r)
        : queue(
              std::allocate_shared<event_queue>(std::pmr::polymorphic_allocator<event_queue>(r))) {}

public:
    logger(logger&&) = default;
    logger& operator=(logger&&) = delete;

    static result<logger> connect(resource* r = std::pmr::get_default_resource()) {
        logger log(r);
        log.connection.reset(btck_logging_connection_create(
            [](void* q, const char* msg, size_t n) noexcept {
                event_queue::text(q, event_kind::log, msg, n);
            },
            log.queue.get(), nullptr));
        if (!log.connection)
            return failure(error::backend);
        return log;
    }

    auto events() const { return queue; }

    static void format(log_format f) {
        btck_logging_set_options({f.time, f.micros, f.threads, f.locations, f.levels});
    }

    static result<void> configure(log_category c, log_level l, bool on) {
        auto k = static_cast<byte>(c), level = static_cast<byte>(l);
        if (k > btck_LogCategory_KERNEL || level > btck_LogLevel_INFO)
            return failure(error::range);
        btck_logging_set_level_category(k, level);
        if (on)
            btck_logging_enable_category(k);
        else
            btck_logging_disable_category(k);
        return {};
    }

    static void disable_process_logging() { btck_logging_disable(); }
};
}  // namespace webcpp::bitcoin

#endif  // WEBCPP_BITCOIN_LOGGING_HPP
