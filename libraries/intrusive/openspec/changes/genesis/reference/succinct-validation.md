# External bit tables and dictionaries, candidate evidence

For the subsequent run on the reviewed sources, see
[final measurements](final-measurements.md). The figures below describe
the earlier builds identified in this report. Their timing samples stay
separate from the final campaign.

## Trace

The tests live under `source/test`. All three targets use the ordinary
`intrusive-run` rule. See [the initial failures](evidence/succinct-red.log)
for the TDD sequence. After declaring the interfaces, the compiler accepted
the type selection tests and rejected calls to the missing definitions.

| Acceptance | Header | Target and checks |
|---|---|---|
| BIT-001, BIT-002 | `bit_vector.hpp` | `bit_vector`, compile-time 65-bit extent and a bit-by-bit scan across 14 lengths for all ones, all zeros and mixed words |
| BIT-003, BIT-004 | `bit_vector.hpp` | `bit_vector`, plain, ranked and sampled select, optional single-value samples, untouched short buffers, malformed lengths, long gaps and sentinel positions |
| SUC-001, SUC-002, SUC-003 | `succinct.hpp` | `succinct`, `compare`, `compare_paths` and `compare_queries`. Sort a separate copy of the reference keys, compare pointers to input records, reconstruct into exact or short output and compare all four query types |
| SUC-004, SUC-005 | `succinct.hpp` | `succinct`, `malformed` and `capacities`. Test premature queue closure, label order, flags, rank columns, ordinals, tail boundaries, duplicates, short columns, immovable records and workspace overflow |
| SUC-006 | `succinct.hpp` | `succinct` static assertions for zero and four methods, exact dimensions, copied records, constexpr exact and longest hits, absence and unavailable rvalue views |
| SUC-007, SUC-008 | `succinct.hpp` | `succinct`, `build`. Each plain or compact form runs with and without rank directories. Cases include empty, singleton, permuted, sorted and 60 generated binary keys with seed 0x412. Every byte prefix is queried |
| BIT-003, SUC-001, SUC-003, SUC-005 | Both | `succinct_allocation`, count ordinary scalar and array C++ allocations and releases around building, binding, searching, enumeration, reverse lookup, bit indexing and selected failure paths |

The first GCC and Clang native tests passed before cleanup. GCC's address and
undefined behavior checks passed for the initial bit queries. The allocation
target measured zero ordinary allocations and releases in its region. See
the aggregate lane reports for the exact final build matrix. Compiler probes
are additional checks, separate from the registered test count.

## Reproduce

Run in the reference directory with `WEBCPP` pointing at the superproject and
`BOOST_INCLUDE` at the directory containing `boost/version.hpp`. The two scripts
use `GXX` and `CLANGXX` for the native C++ compilers and the code generation
control uses GNU `OBJDUMP` and `SIZE`. The assembly control needs x86-64
Linux with POPCNT and BMI2. The compiler used for the Clang measurements
was the LLVM 24 driver configured for native x86-64 and the system C++
standard library. Build and link options must apply to the corresponding
driver phases.

```sh
python3 controls/succinct_bench.py --webcpp "$WEBCPP" --boost "$BOOST_INCLUDE" \
    --output "$TMPDIR/succinct-bench.csv"
python3 controls/succinct_codegen.py --webcpp "$WEBCPP" --boost "$BOOST_INCLUDE" \
    --output "$TMPDIR/succinct-codegen.md"
```

## Measure the optional representations

[Raw native samples summarized by operation](evidence/succinct-bench.csv)
record compiler, flags, CPU, target, compile time, executable size, table
bytes, scratch, 21 measured batches, median, nearest-rank P95 and throughput.
Both clients check answers before timing. Each measurement has a warmup.
Layouts rotate between batches. A volatile sink consumes the batch result.
The shared build host was busy. P95 includes scheduling delays and varies
substantially. Avoid interpreting small differences as speedups or these
runs as a ranking of compilers.

The bit fixture uses 65,535 meaningful bits in 1,024 native words generated
by a 64-bit linear congruential sequence seeded with 0x412. Each timed
batch asks 1,024 rank or select questions. The index control times one
whole directory construction. Bytes include logical words rounded to
64 bits. The sampled case includes one-bit samples only.

| Directory | Column bytes | Rank median ns, GCC / Clang | Select median ns, GCC / Clang |
| --- | ---: | ---: | ---: |
| None | 8,192 | 1888.39 / 448.39 | 9822.41 / 1757.21 |
| Rank before each word | 16,384 | 6.93 / 4.52 | 89.97 / 87.74 |
| Rank and each 256th one | 17,408 | 6.23 / 4.37 | 44.95 / 45.25 |

The byte fixtures use 1,000 keys numbered 1000 through 1999, permuted
by a step of 37. In the long case each number has the literal suffix
`/resource/manifest-v1.json`. Queries include exact hits, missing final
bytes, reverse lookup by record ordinal and full iteration. A timing
is per key. Columns include both rank directories and the original-ID
table. They exclude the caller's 8,000 bytes of record ordinals, input
strings, view object, allocation metadata and library runtime. The build
workspace uses 32,000 bytes. Reverse queries use a 64-byte output buffer.

| Layout | Nodes | Column bytes | Build median ns, GCC / Clang | Hit median ns, GCC / Clang |
| --- | ---: | ---: | ---: | ---: |
| Short paths | 1,112 | 9,959 | 181.71 / 176.61 | 214.71 / 211.43 |
| Short paths with tails | 1,112 | 17,967 | 190.64 / 177.39 | 217.18 / 218.22 |
| Long paths | 27,112 | 55,463 | 563.82 / 614.68 | 37899.12 / 5685.99 |
| Long paths with tails | 1,112 | 43,967 | 205.00 / 207.61 | 245.23 / 226.68 |

The short corpus has no bytes left after its unique prefixes. It pays
8,008 bytes for 1,001 offsets with no fewer nodes. In the long corpus
the tail pool retains all 26,000 literal suffix bytes. Removing their
individual LOUDS decisions saves 11,496 net bytes (20.7%) and many
directory probes. The experiment justifies opt-in tails. Compare both
`succinct_requirements` results before choosing. This implementation
does not deduplicate equal suffixes. The repeated-suffix corpus would
favor such a method, so testing an auxiliary dictionary on less uniform
data remains a separate experiment. No recursive trie or cache is enabled.
