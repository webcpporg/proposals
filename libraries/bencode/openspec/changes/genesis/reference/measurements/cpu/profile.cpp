// Copyright (c) 2026 WebCpp.org
// Distributed under the Boost Software License, Version 1.0.
// Linux x86-64 software CPU sampling. Use -g -no-pie for offline symbolization.
#include <webcpp/bencode/parse.hpp>
#include <webcpp/bencode/views.hpp>
#include "cases.hpp"
#include <atomic>
#include <csignal>
#include <cstdlib>
#include <dlfcn.h>
#include <map>
#include <sys/time.h>
#include <ucontext.h>

namespace bc = webcpp::bencode;
using sample::observe;
using sample::require;
namespace {
std::atomic<unsigned> count{0};
constexpr unsigned limit = 3000;
std::atomic<std::uintptr_t> pcs[limit]{};
static_assert(decltype(count)::is_always_lock_free && std::atomic<std::uintptr_t>::is_always_lock_free);

void record(int, siginfo_t*, void* context) {
    auto n = count.load(std::memory_order_relaxed);
    if (n < limit) {
        auto uc = static_cast<ucontext_t*>(context);
        pcs[n].store(uc->uc_mcontext.gregs[REG_RIP], std::memory_order_relaxed);
        count.store(n+1, std::memory_order_release);
    }
}
template <class Run>
void collect(std::string const& name, char const* mode, Run run) {
    for (int i = 0; i < 4; ++i) run();
    count.store(0);
    itimerval timer{{0, 997}, {0, 997}};
    require(setitimer(ITIMER_PROF, &timer, nullptr) == 0);
    while (count.load(std::memory_order_acquire) < limit) run();
    timer = {};
    require(setitimer(ITIMER_PROF, &timer, nullptr) == 0);
    std::map<std::uintptr_t, unsigned> hits;
    for (auto& pc : pcs) ++hits[pc.load()];
    for (auto [pc, n] : hits) {
        Dl_info sym{};
        auto found = dladdr(reinterpret_cast<void*>(pc), &sym) != 0;
        std::string_view image = found ? sym.dli_fname : "unknown";
        image.remove_prefix(image.rfind('/') + 1);
        auto addr = pc;
        if (found && image.ends_with(".so.6"))
            addr -= reinterpret_cast<std::uintptr_t>(sym.dli_fbase);
        std::cout << name << ',' << mode << ',' << n << ',' << image << ",0x" << std::hex
                  << addr << std::dec << ',' << (sym.dli_sname ? sym.dli_sname : "") << '\n';
    }
    std::cout.flush();
}
}  // namespace

int main() {
    struct sigaction sa{};
    sa.sa_flags = SA_SIGINFO | SA_RESTART;
    sa.sa_sigaction = record;
    sigemptyset(&sa.sa_mask);
    require(sigaction(SIGPROF, &sa, nullptr) == 0);
    std::cout << "fixture,mode,samples,image,pc,symbol\n";
    sample::fixtures([](sample::fixture const& f) {
        if (f.name != "metadata" && f.name != "keys256") return;
        auto input = bc::as_bytes(f.input);
        auto doc = bc::views::parse_view(input);
        require(doc && doc->root().encoded_size() == input.size());
        std::vector<bc::views::index_record> index(doc->token_count());
        collect(f.name,"stream64",[&] {
            bc::stream_parser stream;
            auto rest = input;
            while (!rest.empty()) {
                auto chunk = rest.first((std::min)(rest.size(), std::size_t(64)));
                auto part = stream.write(chunk);
                require(part && part->consumed == chunk.size());
                rest = rest.subspan(chunk.size());
            }
            require(stream.finish().has_value());
            auto root = stream.release();
            require(root.has_value());
            observe(*root);
        });
        collect(f.name,"view",[&] {
            auto root = bc::views::parse_view(input);
            require(root.has_value());
            observe(*root);
        });
        collect(f.name,"fixed_view",[&] {
            auto root = bc::views::parse_view(input,index);
            require(root.has_value());
            observe(*root);
        });
    });
}
