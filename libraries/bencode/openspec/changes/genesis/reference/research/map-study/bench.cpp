// Independent comparison of two existing containers. GCC or Clang, Linux.
#include <boost/container/flat_map.hpp>
#include <boost/container/map.hpp>
#include <boost/version.hpp>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <stdexcept>
#include <vector>

static_assert(BOOST_VERSION == 109200);
using Key = std::array<unsigned char, 16>;
using Word = std::uint64_t;
using Clock = std::chrono::steady_clock;
struct Less {
    bool operator()(Key const& a, Key const& b) const noexcept {
        return std::memcmp(a.data(), b.data(), a.size()) < 0;
    }
};
using Flat = boost::container::flat_map<Key, Word, Less>;
using Tree = boost::container::map<Key, Word, Less>;
using Keys = std::vector<Key>;

struct Inputs {
    Keys sorted, shuffled, queries;
    explicit Inputs(std::size_t n) {
        std::mt19937_64 rng(0x9876 + n);
        for (std::size_t i = 0; i < 2 * n; ++i) {
            Key key;
            for (auto& byte : key) byte = static_cast<unsigned char>(rng());
            queries.push_back(key);
        }
        auto check = queries;
        std::sort(check.begin(), check.end(), Less{});
        if (std::adjacent_find(check.begin(), check.end()) != check.end())
            throw std::runtime_error("duplicate generated key");
        shuffled.assign(queries.begin(), queries.begin() + n);
        sorted = shuffled;
        std::sort(sorted.begin(), sorted.end(), Less{});
        std::shuffle(queries.begin(), queries.end(), rng);
    }
};

enum Mode { sorted_hint, sorted_plain, random_plain, mixed_find, ordered_scan, end_modes };
constexpr char const* labels[] = {"sorted_hint", "sorted", "shuffled", "find", "scan"};

template<class Map, bool hint>
void populate(Map& m, Keys const& keys) {
    for (auto const& key : keys) {
        auto value = Word(key.back()) + 1;
        if constexpr (hint) m.emplace_hint(m.end(), key, value);
        else m.emplace(key, value);
    }
}

template<class Map, Mode mode>
std::pair<Word, Word> sample(Inputs const& data, Map const& prebuilt, Word repeats) {
    Word sum = 0;
    auto start = Clock::now();
    for (Word i = 0; i < repeats; ++i) {
        asm volatile("" ::: "memory");
        if constexpr (mode == mixed_find) {
            for (auto const& key : data.queries) {
                auto it = prebuilt.find(key);
                if (it != prebuilt.end()) sum += it->second;
            }
        } else if constexpr (mode == ordered_scan) {
            for (auto const& entry : prebuilt) sum += entry.second + entry.first[0];
        } else {
            Map m;
            populate<Map, mode == sorted_hint>(m,
                mode == random_plain ? data.shuffled : data.sorted);
            asm volatile("" : : "g"(&m) : "memory");
            sum += m.size();
        } // Includes container destruction for construction workloads.
    }
    asm volatile("" : : "g"(sum) : "memory");
    auto nanos = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start);
    return {static_cast<Word>(nanos.count()), sum};
}

template<class Map>
auto run(Inputs const& data, Map const& prebuilt, int mode, Word repeats) {
    using Fn = decltype(&sample<Map, sorted_hint>);
    static constexpr Fn fns[] = {
        sample<Map, sorted_hint>, sample<Map, sorted_plain>, sample<Map, random_plain>,
        sample<Map, mixed_find>, sample<Map, ordered_scan>
    };
    return fns[mode](data, prebuilt, repeats);
}

int main() {
    std::puts("n,container,case,round,repeats,operations,nanoseconds,checksum");
    for (auto n : {8, 64, 512, 4096}) {
        Inputs data(n);
        Flat flat;
        Tree tree;
        populate<Flat, true>(flat, data.sorted);
        populate<Tree, true>(tree, data.sorted);
        std::array<int, 2 * end_modes> order{};
        std::array<Word, 2 * end_modes> reps{};
        Word expected_find = 0, expected_scan = 0;
        for (auto const& k : data.sorted) {
            expected_find += Word(k.back()) + 1;
            expected_scan += Word(k.back()) + 1 + k[0];
        }
        auto measure = [&](int id, Word count) {
            int mode = id % end_modes;
            auto result = id < end_modes ? run(data, flat, mode, count)
                                         : run(data, tree, mode, count);
            Word expected = mode == mixed_find ? expected_find
                          : mode == ordered_scan ? expected_scan : Word(n);
            if (result.second != expected * count) throw std::runtime_error("bad checksum");
            return result;
        };
        for (int id = 0; id < 2 * end_modes; ++id) {
            order[id] = id;
            reps[id] = 1;
            while (measure(id, reps[id]).first < 2'000'000) reps[id] *= 2;
        }
        std::mt19937_64 rng(0x51aa + n);
        for (int round = 1; round <= 15; ++round) {
            std::shuffle(order.begin(), order.end(), rng);
            for (auto id : order) {
                auto [ns, sum] = measure(id, reps[id]);
                int mode = id % end_modes;
                Word ops = reps[id] * n * (mode == mixed_find ? 2 : 1);
                std::printf("%d,%s,%s,%d,%llu,%llu,%llu,%llu\n", n,
                     id < end_modes ? "flat_map" : "map", labels[mode], round,
                     (unsigned long long) reps[id], (unsigned long long) ops,
                     (unsigned long long) ns, (unsigned long long) sum);
            }
        }
    }
}
