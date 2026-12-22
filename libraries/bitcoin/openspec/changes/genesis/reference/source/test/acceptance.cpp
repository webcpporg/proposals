// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <boost/core/lightweight_test.hpp>
#include <chrono>
#include <filesystem>
#include <thread>
#include <webcpp/bitcoin.hpp>
#include <webcpp/bitcoin/kernel.hpp>
#include <webcpp/bitcoin/test_clock.hpp>
#include "vectors.hpp"
using namespace webcpp::bitcoin;
namespace f = fixtures;

void transactions() {
    std::pmr::monotonic_buffer_resource pool;
    std::array<unsigned char, 81> bad{};
    BOOST_TEST(!header::parse(wire(bad)));
    BOOST_TEST(!transaction::parse({}));
    BOOST_TEST(!block::parse({}));
    for (size_t len = 0; len < sizeof(f::simple); ++len)
        BOOST_TEST(!transaction::parse_exact({f::simple, len}));
    for (size_t len = 0; len < sizeof(f::a1); ++len)
        BOOST_TEST(!block::parse_exact({f::a1, len}));
    auto negative = transaction::parse_exact(f::negative, &pool);
    if (!BOOST_TEST(negative.has_value()))
        return;
    auto child = negative->output({0});
    auto moved = std::move(*negative);
    BOOST_TEST(!negative->output({0}));
    BOOST_TEST(!moved.output({1}));
    BOOST_TEST(child->amount.value == -1);
    BOOST_TEST(!money::make(child->amount));
    auto duplicate = transaction::parse(f::duplicate);
    if (!BOOST_TEST(duplicate.has_value()))
        return;
    auto result = duplicate->check();
    if (!BOOST_TEST(result.has_value()))
        return;
    BOOST_TEST(!result->accepted);
    BOOST_TEST(result->mode == btck_ValidationMode_INVALID);
    auto native = btck_transaction_create(f::duplicate, sizeof(f::duplicate));
    auto state = btck_tx_validation_state_create();
    BOOST_TEST(btck_transaction_check(native, state) == 0);
    BOOST_TEST(result->reason == btck_tx_validation_state_get_tx_validation_result(state));
    btck_tx_validation_state_destroy(state);
    btck_transaction_destroy(native);
    bytes extra(std::begin(f::simple), std::end(f::simple));
    extra.push_back(1);
    BOOST_TEST(transaction::parse(extra).has_value());
    BOOST_TEST(!transaction::parse_exact(extra));
    auto a = transaction::parse_exact(f::w1), b = transaction::parse_exact(f::w2);
    if (!BOOST_TEST(a && b))
        return;
    BOOST_TEST(*a->id() == *b->id());
    BOOST_TEST(*a->serialize() != *b->serialize());
    BOOST_TEST(a->input({0})->stack[0][0] == 1);
    BOOST_TEST(b->input({0})->stack[0][0] == 2);
    auto t = transaction::parse_exact(f::simple);
    if (!BOOST_TEST(t.has_value()))
        return;
    BOOST_TEST(t->check()->accepted.has_value());
    BOOST_TEST(!profile::make(0x80000000));
    BOOST_TEST(!profile::make(btck_ScriptVerificationFlags_WITNESS));
    auto p = profile::fixed<btck_ScriptVerificationFlags_ALL>();
    prevout prev{{}, money::constant<101>(), {{81}}};
    BOOST_TEST(!prepare(*t, std::span(&prev, 1), p));
    prev.point = t->input({0})->point;
    auto prepared = prepare(*t, std::span(&prev, 1), p);
    if (!BOOST_TEST(prepared.has_value()))
        return;
    BOOST_TEST(!prepared->verify({1}));
    BOOST_TEST(prepared->verify({0})->passed);
    prev.script.data[0] = 0;
    auto fail = prepare(*t, std::span(&prev, 1), p);
    BOOST_TEST(!fail->verify({0})->passed);
    BOOST_TEST(prepared->verify({0})->passed);
    draft_input in{prev.point, {}, {UINT32_MAX}};
    draft_output out{money::constant<1>(), {{81}}};
    auto single = materialize_fixed(std::array{in}, std::array{out});
    if (!BOOST_TEST(single && single->accepted))
        return;
    auto built = single->accepted->get().serialize();
    bytes expected(std::begin(f::simple), std::end(f::simple));
    expected[0] = 2;
    expected[47] = 1;
    BOOST_TEST(built && *built == expected);
    BOOST_TEST(!materialize({}, {}));
    std::array twice{in, in};
    auto rejected = materialize(twice, std::span(&out, 1));
    BOOST_TEST(rejected && !rejected->accepted);
    auto signet1 = parameters<signet>::custom({81}), signet2 = parameters<signet>::custom({82});
    BOOST_TEST(!(signet1 == signet2));
    BOOST_TEST(!test_clock::set(-1));
    BOOST_TEST(test_clock::set(0));
}

void chains(std::filesystem::path const& root) {
    using db = chainstate<kernel, regtest>;
    auto start = [&](const char* name) {
        auto path = root / name;
        std::filesystem::create_directories(path / "blocks");
        auto d = path.string(), b = (path / "blocks").string();
        return db::open({d, b});
    };
    auto x = start("x"), y = start("y");
    if (!BOOST_TEST(x && y))
        return;
    auto genesis = x->tip();
    if (!BOOST_TEST(genesis.has_value()))
        return;
    BOOST_TEST(genesis->height.value == 0);
    BOOST_TEST(!y->read(*genesis));
    BOOST_TEST(x->read(*genesis).has_value());
    auto a = block::parse_exact(f::a1);
    if (!BOOST_TEST(a.has_value()))
        return;
    BOOST_TEST(a->check(parameters<regtest>{})->accepted.has_value());
    BOOST_TEST(!a->check(parameters<mainnet>{})->accepted);
    auto ah = a->inspect();
    if (!BOOST_TEST(ah.has_value()))
        return;
    auto hr = y->process_header(ah->data);
    if (!BOOST_TEST(hr && hr->mode == btck_ValidationMode_VALID))
        return;
    auto partial = y->lookup(ah->hash);
    if (!BOOST_TEST(partial.has_value()))
        return;
    auto absent = y->read(*partial);
    BOOST_TEST(!absent && absent.error() == failure(error::unavailable));
    BOOST_TEST(y->inspect(*partial)->hash == ah->hash);
    BOOST_TEST(y->previous(*partial)->hash == genesis->hash);
    BOOST_TEST(y->ancestor(*partial, {0})->hash == genesis->hash);
    BOOST_TEST(!y->ancestor(*partial, {2}));
    BOOST_TEST(y->best()->hash == ah->hash);
    auto r = x->process(*a->check(parameters<regtest>{})->accepted);
    if (!BOOST_TEST(r && r->disposition == 0 && r->fresh))
        return;
    auto old = x->tip();
    auto repeat = x->process(*a);
    BOOST_TEST(repeat && !repeat->fresh);
    BOOST_TEST(a->at({0})->input({0})->point.is_null());
    BOOST_TEST(!a->at({1}));
    auto changed = bytes(std::begin(f::a1), std::end(f::a1));
    changed.back() ^= 1;
    auto altered = block::parse_exact(changed);
    if (!BOOST_TEST(altered.has_value()))
        return;
    BOOST_TEST(*altered->hash() == *a->hash());
    BOOST_TEST(!altered->check(parameters<regtest>{})->accepted);

    auto side = x->process(*block::parse_exact(f::b1));
    BOOST_TEST(side && side->disposition == 0);
    BOOST_TEST(x->tip()->hash == old->hash);
    auto second = block::parse_exact(f::b2);
    BOOST_TEST(x->process(*second)->disposition == 0);
    BOOST_TEST(!x->process(*a, old->stamp));
    BOOST_TEST(x->tip()->hash == *second->hash());
    BOOST_TEST(!*x->contains(*old));
    bool disconnected = false, connected = false;
    for (int tries = 0; tries < 100 && !(disconnected && connected); ++tries) {
        while (auto e = x->events()->pop()) {
            BOOST_TEST(e->instance == old->stamp.instance);
            if (e->kind == event_kind::disconnect && e->hash == old->hash)
                disconnected = true;
            if (e->kind == event_kind::connect && e->hash == *second->hash())
                connected = true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    BOOST_TEST(disconnected && connected);
    for (unsigned i = 2; i < 101; ++i) {
        auto next = block::parse_exact({f::branch[i], f::sizes[i]});
        if (!BOOST_TEST(next && x->process(*next)->disposition == 0))
            return;
    }
    auto last = x->tip();
    if (!BOOST_TEST(last->height.value == 101))
        return;
    auto spent = x->undo(*last, {1}, {0});
    if (!BOOST_TEST(spent.has_value()))
        return;
    BOOST_TEST(spent->created.value == 1 && spent->coinbase);
    BOOST_TEST(!x->undo(*last, {0}, {0}));
    auto stream = x->events();
    auto by_height = x->ancestor(*last, {1});
    BOOST_TEST(by_height && by_height->hash == *block::parse_exact(f::b1)->hash());
    BOOST_TEST(!x->undo(*last, {1}, {1}));
    BOOST_TEST(!x->lookup({}));
    auto replay = x->process(*a);
    BOOST_TEST(replay && replay->lost_events > 0);
    auto before = stream->lost();
    BOOST_TEST(before > 0);
    x->close();
    BOOST_TEST(stream->lost() > 0);
    BOOST_TEST(!x->tip());
    BOOST_TEST(stream->lost() >= before);
    unsigned drained = 0;
    while (stream->pop())
        ++drained;
    BOOST_TEST(drained == 64);
    auto reopened = start("x");
    if (BOOST_TEST(reopened.has_value())) {
        BOOST_TEST(reopened->tip()->height.value == 101);
        BOOST_TEST(!reopened->read(*last));
    }
    BOOST_TEST(y->interrupt());
}

void signets(std::filesystem::path const& root) {
    using db = chainstate<kernel, signet>;
    auto one = parameters<signet>::custom({81}), two = parameters<signet>::custom({82});
    auto create = [&](const char* name, auto params) {
        auto path = root / name;
        std::filesystem::create_directories(path / "blocks");
        auto d = path.string(), b = (path / "blocks").string();
        return db::open({d, b}, params);
    };
    auto a = create("signet-a", one), b = create("signet-b", two);
    if (!BOOST_TEST(a && b))
        return;
    auto x = a->tip(), y = b->tip();
    if (!BOOST_TEST(x && y && x->hash == y->hash))
        return;
    auto genesis = a->read(*x);
    if (!BOOST_TEST(genesis.has_value()))
        return;
    auto checked = genesis->check(one);
    if (!BOOST_TEST(checked && checked->accepted))
        return;
    auto mismatch = b->process(*checked->accepted);
    BOOST_TEST(!mismatch && mismatch.error() == failure(error::parameters));
    BOOST_TEST(b->tip()->stamp == y->stamp);
}

void atomic_follow_up(std::filesystem::path const& root) {
    using db = chainstate<kernel, regtest>;
    auto path = root / "race";
    std::filesystem::create_directories(path / "blocks");
    auto d = path.string(), b = (path / "blocks").string();
    auto manager = db::open({d, b});
    if (!BOOST_TEST(manager.has_value()))
        return;
    auto expected = manager->tip()->stamp;
    auto first = block::parse_exact(f::a1);
    if (!BOOST_TEST(first.has_value()))
        return;
    std::atomic_int ok{}, stale{};
    auto attempt = [&] {
        auto result = manager->process(*first, expected);
        if (result && result->disposition == 0)
            ++ok;
        if (!result && result.error() == failure(error::stale))
            ++stale;
    };
    std::thread a(attempt), c(attempt);
    a.join();
    c.join();
    BOOST_TEST(ok == 1 && stale == 1);
}

void lifetime() {
    std::pmr::monotonic_buffer_resource pool;
    auto detached = [&]() -> result<output_view> {
        auto obj = transaction::parse_exact(f::simple, &pool);
        if (!obj)
            return obj.error();
        return obj->output({0});
    }();
    if (!BOOST_TEST(detached.has_value()))
        return;
    BOOST_TEST(detached->script.data.get_allocator().resource() == &pool);
    BOOST_TEST(detached->script.data.size() == 1 && detached->script.data[0] == 81);
    auto child = []() -> result<transaction> {
        auto parent = block::parse_exact(f::a1);
        if (!parent)
            return parent.error();
        return parent->at({0});
    }();
    BOOST_TEST(child && child->check()->accepted.has_value());
}

void signed_inputs(wire tx, wire script, money amount, bool corrupt = false) {
    auto decoded = transaction::parse_exact(tx);
    if (!BOOST_TEST(decoded && decoded->inputs().value == 1))
        return;
    auto input = decoded->input({0});
    if (!BOOST_TEST(input.has_value()))
        return;
    prevout spent{input->point, amount, {bytes(script.begin(), script.end())}};
    auto policy = profile::fixed<btck_ScriptVerificationFlags_ALL>();
    auto verify_tx = prepare(*decoded, std::span(&spent, 1), policy);
    if (!BOOST_TEST(verify_tx.has_value()))
        return;
    auto checked = verify_tx->verify({0});
    if (!BOOST_TEST(checked.has_value()))
        return;
    BOOST_TEST(checked->passed == !corrupt);
    auto native = btck_transaction_create(tx.data(), tx.size());
    auto key = btck_script_pubkey_create(script.data(), script.size());
    auto out = btck_transaction_output_create(key, amount.value());
    const btck_TransactionOutput* list[] = {out};
    auto cache = btck_precomputed_transaction_data_create(native, list, 1);
    btck_ScriptVerifyStatus status{};
    int ok =
        btck_script_pubkey_verify(key, amount.value(), native, cache, 0, policy.value(), &status);
    BOOST_TEST((ok == 1) == checked->passed && status == checked->status);
    btck_precomputed_transaction_data_destroy(cache);
    btck_transaction_output_destroy(out);
    btck_script_pubkey_destroy(key);
    btck_transaction_destroy(native);
}

void signatures() {
    signed_inputs(f::legacy_tx, f::legacy_script, money::constant<0>());
    signed_inputs(f::segwit_tx, f::segwit_script, money::constant<18393430>());
    signed_inputs(f::taproot_tx, f::taproot_script, money::constant<88480>());
    bytes corrupted(std::begin(f::taproot_tx), std::end(f::taproot_tx));
    corrupted[corrupted.size() - 12] ^= 1;
    signed_inputs(corrupted, f::taproot_script, money::constant<88480>(), true);
}

int main() {
    auto logs = logger::connect();
    BOOST_TEST(logs.has_value());
    logger::format({});
    BOOST_TEST(logger::configure(log_category::kernel, log_level::debug, true));
    BOOST_TEST(!logger::configure(static_cast<log_category>(255), log_level::debug, true));
    transactions();
    signatures();
    auto path = std::filesystem::temp_directory_path() /
                ("webcpp-regtest-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if (BOOST_TEST(std::filesystem::create_directory(path))) {
        chains(path);
        signets(path);
        atomic_follow_up(path);
        lifetime();
        std::filesystem::remove_all(path);
    }
    return boost::report_errors();
}
