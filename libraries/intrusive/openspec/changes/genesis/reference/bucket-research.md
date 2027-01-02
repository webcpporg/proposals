# Byte dictionaries and lookup controls

These are implementation references for DIC-001, DIC-002 and BKT-001 through BKT-005.
The candidate does not ship external trie code or require these packages. Private observations
refer to the revisions below. Each dictionary comparison uses explicit lengths, including zero
bytes, rather than C string termination.

| Reference, revision and license | Behavior studied and decision |
| --- | --- |
| [GNU PBDS](https://gcc.gnu.org/onlinedocs/libstdc++/manual/policy_data_structures.html), [Patricia internals](https://github.com/gcc-mirror/gcc/tree/releases/gcc-14.2.0/libstdc%2B%2B-v3/include/ext/pb_ds/detail/pat_trie_), installed GCC 14.2.0, GPL-3.0-or-later with GCC Runtime Library Exception 3.1 | String access traits choose the alphabet and traversal direction. The branch stores an array of child pointers with an extra termination position. Prefix compression saves branches but this fanout is costly for random bytes. Experimental GNU extension and allocator requirements make this a native control only. |
| [Boost.Container](https://www.boost.org/doc/libs/1_93_0/doc/html/container.html), [Boost.Intrusive](https://www.boost.org/doc/libs/1_93_0/doc/html/intrusive.html), 1.93.0, BSL-1.0 | Ordered flat containers can index borrowed string views and pointers. Arbitrary insertion shifts elements. Intrusive hooks supply object lifetime control but do not implement suffix redistribution. Compare ordered lookups separately from constructing an ordered sequence in bulk. |
| [Boost.Parser](https://github.com/boostorg/parser/blob/boost-1.93.0/include/boost/parser/detail/text/trie.hpp), [Boost.DynamicBitset](https://www.boost.org/doc/libs/1_93_0/libs/dynamic_bitset/), [Boost.Graph CSR](https://www.boost.org/doc/libs/1_93_0/libs/graph/doc/compressed_sparse_row.html), 1.93.0, BSL-1.0 | Parser's private trie uses vectors of owning pointers. DynamicBitset owns its words. CSR row offsets inspire packed child addressing, but mutable burst operations require different update and failure contracts. Use external fixed words and rank. |
| [Tessil HAT-trie](https://github.com/Tessil/hat-trie/tree/f1380d704eccf753db5f9df175789fff8ff353e0), MIT | The pure HAT implementation counts first symbols before redistributing an overflowing array hash. A zero-length suffix becomes an internal value. Other suffixes lose one symbol and enter separate array hashes. Its exception-safe moving branch records rollback information. The tests exercise exact, prefix, longest, erase and serialization paths. Use the header as a differential control, replacing owned byte arrays and heap allocation in our design with caller-supplied storage and preflight. |
| [Tessil array-hash](https://github.com/Tessil/array-hash/tree/06f7c454ef18f16ab2af0073733a5639d95d537e), MIT | Contiguous collision chains reduce pointer chasing. Rehash copies owned strings, so transition memory exceeds steady state. Power-of-two and prime policies exercise different hash distributions. HAT comparison uses its own bundled version. No implicit rehash in the candidate. |
| [MARISA](https://github.com/s-yata/marisa-trie/tree/38180f6d3653cd2c88dd7047711e75f48f84527c), 0.3.1, BSD-2-Clause OR LGPL-2.1-or-later | Static LOUDS with optional recursive label representation and binary tails. The builder assigns identifiers in its own order. Include a translation table so positive queries must recover the same identifiers. The native C++ control needs compiled support and exception handling. Mutation timings do not apply. |
| [Adaptive Radix Tree](https://github.com/armon/libart/tree/301046804af165269e37da6725f5a4aec9ecc881), BSD-3-Clause | C99 with prefix compression and 4, 16, 48 and 256-way node classes. The compact 48-way form uses a byte index table. Growth and shrink transitions require replacement records. Compare fixed direct addressing with packed child IDs before adding four storage classes. The upstream tests cover iteration, prefix iteration and churn. |
| [Crit-bit CWEB](https://github.com/agl/critbit/tree/4bb69901a9813de05331bd3afc5085e00050f701), public domain statement in `critbit.w` | A branch stores the discriminating byte and bit mask with two pointers. Tests and implementation assume NUL-terminated strings. Internal allocation, pointer tagging and key termination prevent direct substitution for an external byte index with embedded zeros. |
| [Judy](https://github.com/netdata/libjudy/tree/777c9f4a8faf3f524d0afa39fb4577876b6b646d), LGPL-2.1-or-later | `JudyPrivateBranch.h` separates linear branches of up to seven pointers, bitmap spans and full 256-way branches. `Judy1LTime.c` and `StringCompare.c` exercise different key models. Dynamic C ownership, word-specific packing and branch transformations are outside the bounded ABI. We test equivalent child-addressing choices, without importing the allocator or tags. |

For the distinction between splitting buckets and indexing every symbol see Heinz, Zobel and
Williams, [Burst tries](https://doi.org/10.1145/506309.506312), ACM TOIS 20(2), 2002, and
Askitis and Sinha, [HAT-trie](https://crpit.scem.westernsydney.edu.au/abstracts/CRPITV62Askitis.html),
ACSC 2007. The HAT prototype here uses a suffix hash per bucket with open addressing.
Collision handling, key ownership, load bounds and thresholds differ from Tessil.
The comparison concerns equivalent query semantics and reports each implementation separately.

No timing for a static implementation is evidence of mutation cost. No data structure ordering
is inferred from exact-match timings. Optional controls must compile only when explicitly selected.

## DIC-001 controls

The native check is `dictionary_check` under `source/bench`. It exercises embedded
zero and high bytes without external packages. The optional script builds a temporary
benchmark for the current source, verifies a smoke corpus, and checks every ID and miss on
an unmeasured run before a measured run. For each corpus every method is a separate process.
Methods rotate each repetition. Each measured hit and miss loop executes a whole number of
passes with at least 4,096 queries. Longest queries append one zero to an existing key. The
generator verifies that this query cannot be an exact match. Common and predictive search
use the first eight keys and up to two-byte prefixes respectively. Linear scans verify
returned record sums. Churn erases and reinserts the first 1,024 keys or all keys if fewer.
It includes the success check. The bulk vector is immutable after sorting.

Optional native sources go into `$EXTERNAL/{hat-trie,marisa-trie,libart}` at the
revisions above, outside the repository. From the MARISA checkout compile a native
control library. Then run the script from `reference`.

```sh
g++ -std=c++20 -O3 -Iinclude -Ilib -c $(find lib -name '*.cc')
ar rcs "$EXTERNAL/libmarisa.a" ./*.o
```

```sh
python3 controls/dictionary_bench.py --webcpp "$WEBCPP" --boost "$BOOST_INCLUDE" \
  --external "$EXTERNAL" --sizes 10000 --output "$OUTPUT.csv"
```

The legacy files preserve the first baseline before the new layouts, with records
1 through 10,000 and the same binary input as the radix files. Each row includes raw
timed batch nanoseconds. The reported p95 uses nearest rank so it is the maximum
when only five observations were collected. Linux x86-64, Intel Xeon Platinum 8573C,
shared virtual CPUs, Debian GCC 14.2 and Clang 24.0.0git (f718ebe87341), both with
libstdc++ 14, C++23, `-O3 -DNDEBUG -Wall -Wextra -Werror`. Both link the GCC-compiled
MARISA archive. Input bytes and the shared caller-owned record array are excluded from
allocation totals. A record ID occupies one size_t. A prepared radix query occupies
`sizeof(radix_key<17>)` or `sizeof(radix_key<128>)`, separate from index storage.
The recorded hash covers each input length as one byte followed by that key.

Only ordinary C++ new and new[] are counted. Peak and live bytes are requested bytes
through construction, with the latter including retained builder workspaces. Counts
exclude allocator headers, over-aligned allocations, C allocation and runtime overhead.
Tessil uses C allocation for bucket payloads, so the instrumentation undercounts its
storage. Zero in the nodes field denotes an unreported quantity. The allocation
interceptor affects absolute build timings. `--time-only` omits it and reports zeros
for those columns. Neither RSS nor cache events are inferred from these measurements.
