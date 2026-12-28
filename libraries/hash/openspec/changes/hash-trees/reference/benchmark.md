# Tree measurement record

## Procedure

[Raw data](benchmark.csv) includes each operation, its sample times in
temporal order, counters and dimensions. The baseline is an in-place
level-by-level reduction of the current row. The other two streaming
paths each use the same 21-slot frontier. The range overload receives
a lazy iota and transform view. The explicit loop appends one value at
a time. For all three, index i supplies a 32-byte commitment with i+1
encoded little-endian in the low eight bytes, all others zero. They
measure construction from existing commitments with BEP 52 padding.
The separate block and pair measurements cover payload hashing.

The materialized benchmark fills external slots, invalidating ancestors
as each leaf is set, then recomputes all parents once. Cold-cache timing
excludes filling leaves. Hot-cache timing reuses a valid root. Point
edits change leaf zero, leaves zero and one, or the first and final
leaves. Each restoration runs outside the timed region. The path proof
authenticates the first leaf and the multiproof both ends. The two
snapshots compared are copies, first identical and then with the last
leaf changed. The largest dense snapshot has 100,000 leaves. Construction
uses up to 1,000,000. Each size gets a new corpus and preallocated buffers.

Additional cases cover a seven-node MLS fold with public blanks, removal
of a singleton Utreexo peak followed by a carry into the remaining trees,
and a pair of MS-SMT assets that diverge at the root. MS-SMT uses BranchV1
and a precomputed table, so removal skips SHA-256 on 255 pairs of empty
children. Each MS-SMT key still visits all 256 heights.

Each invocation first checks each result against either a known answer
or an independently computed baseline and then warms up once. A smaller
correctness-only mode omits timing when no arguments are passed. Each
sample executes once, including the result comparison to keep the work
observable. Median wall-clock time uses steady_clock. At up to 10,000
leaves the nearest-rank p95 is sample 20 of 21 sorted times. Larger cases
use five samples and leave p95 blank. Measurements ran in a shared Linux
x86-64 KVM guest reporting Intel Xeon Platinum 8573C, five vCPUs and a
four-core CPU quota. The four targets ran one at a time. Scheduling noise
remains visible in the raw times. Sub-microsecond timings include clock and
validation overhead. Repeat on an idle host before ranking variants.

## Reproduction

Use the WebCPP toolchain with Boost 1.93.0. From the superproject root,
use the release target for each configured toolset.

```sh
for ts in gcc clang-wasip2 clang-wasip3 emscripten
do
    extra=
    if test "$ts" = emscripten
    then
        extra=linkflags=-sALLOW_MEMORY_GROWTH=1
    fi
    b2 -j1 --user-config=.local/user-config.jam --build-dir=bin/bench-trees \
        toolset="$ts" variant=release optimization=speed libs/hash/bench//trees $extra
done
find bin/bench-trees -name trees -o -name trees.wasm -o -name trees.js
```

Run the corresponding executable first with no argument and then with
`--measure`. Use `tools/boost/asio-wasip2/run.sh` or
`tools/boost/asio-wasip3/run.sh` on the respective WebAssembly component
and `.local/emscripten/node` on the JavaScript launcher. The program emits
CSV on stdout. The collector fills in binary_size from file metadata.
Compilation was C++23 with release speed optimization (-O3 on GCC and
wasi-sdk), using Boost.Hash2. The Utreexo parent uses SHA-512/256.
The other scenarios use SHA-256.

## Reading the columns

- Each target has 131 measurements. Empty cells indicate unavailable or
  inapplicable values. Bytes per second and decimal Mbit/s refer to logical
  input size. MiB/s uses 1,048,576 bytes per MiB. Time per leaf and leaves
  per second are limited to full reductions. Node count is logical occupancy,
  excluding virtual padding, or the larger populated state for MS-SMT.
- Hash calls are exact schedule counts derived from tree geometry. Missing
  BEP 52 siblings incur one SHA-256 per edge up from the all-zero digest.
  Each complete binary carry or ordinary pair costs one hash. The hot cache
  lookup takes one hit with no misses. Other cache counters are unreported.
- Workspace peak records reserved algorithm buffers from sizeof, in bytes.
  This excludes local variables, compiler-generated stack frames, inlined
  hash state and test inputs. Proof generation includes its output buffer
  capacity. Multiproof verification reserves one optional 32-byte digest
  for each value bit of `size_t` in the iterative reduction. On these builds
  the array takes 2,112 bytes on x86-64 and 1,056 bytes on wasm32. This
  reports reserved capacity, even on short paths where few slots are live.
  MS-SMT codec workspace budgets a temporary path and a bitmap.
  Storage bytes count the caller's backing slots or snapshot and any cached
  empty table. Proof bytes are the occupied in-memory witness bytes for
  dense proofs or canonical encoded bytes for the sparse adapter.
- The allocation window excludes preparation. Allocation counters use the
  project's test/support/counting.hpp. Only a zero count is accepted and
  therefore allocated bytes are zero too. WASI counters are blank because
  allocation tests use a dedicated linker configuration. Binary size is the
  whole benchmark image before stripping, with the JavaScript launcher
  excluded. Peak RSS is the OS high-water mark across the two runs using
  resource.getrusage(RUSAGE_CHILDREN), including runtime and caller buffers.
  It is distinct from WASM linear memory and algorithm workspace.
- File hashes identify these measurement binaries on this host. The binaries
  themselves stay out of the proposal.

## WebAssembly memory

Wasmtime 50.0.1 ran both WASI components. The Node.js 24.22.3 launcher
runs the Emscripten 6.0.11 module. Reading the core memory section of
each image gave these limits. A page is 65,536 bytes.

| Target | Initial pages | Initial bytes | Declared maximum pages |
|---|---:|---:|---:|
| WASIp2 | 2 | 131072 | unspecified |
| WASIp3 | 2 | 131072 | unspecified |
| Emscripten | 258 | 16908288 | 32768 |

The Emscripten JavaScript launcher adds 58,008 bytes. The runtime can grow
memory to accommodate the temporary 32 MB row. Maximum observed linear
memory and reserved address space were not instrumented.

## Observations

The explicit frontier and the range calculation have the same carry schedule,
same per-leaf conversion, number of hashes and workspace. Large differences
in their times here cannot be attributed to algorithmic work alone. Streaming
eliminates the 32,000,000-byte temporary row at one million leaves. At 100,000
leaves one edit and a pair of adjacent edits each recompute 17 parents, while
two distant edits also reconstruct the right edge's padding. Reading a
materialized root hashes nothing. The stripped GCC executable was 154,240
bytes. The RSS column is in KiB.

| Target | Binary bytes | Peak RSS | SHA-256 |
|---|---:|---:|---|
| native | 175504 | 36008 | 76a540d59a91aef9b87cc0ae77f51aa232b215feafc7170f6b4bcf9531459af1 |
| wasip2 | 559570 | 51512 | 22c2e61966d1894f9fa04d330491704a50c7791a025f91205930f8869b2b67fc |
| wasip3 | 581961 | 50780 | 764eccbff37ea28924d75c09f6111831043ee37d54002a2b2da8edc7a6e7aa1b |
| emscripten | 255634 | 72600 | 5c908dcba03af2095396a8004463302c7844843ac4ae8e0f54ad3028a0036d02 |

| Target | Profile | Operation | Leaves | Median ns | Workspace B | Storage B | Proof B |
|---|---|---|---:|---:|---:|---:|---:|
| native | BEP52 | block | 1 | 50448 | 0 | 0 | 0 |
| native | BEP52 | pair | 2 | 494 | 0 | 0 | 0 |
| native | MS-SMT-V1 | compress | 2 | 578 | 10272 | 10280 | 74 |
| native | MS-SMT-V1 | expand | 2 | 1021 | 10272 | 10280 | 74 |
| native | MS-SMT-V1 | insert | 2 | 121374 | 10240 | 43112 | 0 |
| native | MS-SMT-V1 | replace | 2 | 121565 | 10240 | 43112 | 0 |
| native | MS-SMT-V1 | remove | 2 | 4020 | 10240 | 43112 | 0 |
| native | MLS | reduce | 4 | 2515 | 288 | 0 | 0 |
| native | Utreexo | delete_insert | 15 | 1505 | 584 | 2088 | 0 |
| native | BEP52 | reference | 100000 | 48942172 | 3200000 | 0 | 0 |
| native | BEP52 | compute_root | 100000 | 47398699 | 704 | 0 | 0 |
| native | BEP52 | frontier | 100000 | 55672009 | 704 | 0 | 0 |
| native | BEP52 | materialize | 100000 | 53780585 | 0 | 8912862 | 0 |
| native | BEP52 | cold_cache | 100000 | 51599814 | 0 | 8912862 | 0 |
| native | BEP52 | hot_cache | 100000 | 38 | 0 | 8912862 | 0 |
| native | BEP52 | lookup | 100000 | 32 | 0 | 8912862 | 0 |
| native | BEP52 | make_inclusion | 100000 | 342 | 2024 | 8912862 | 816 |
| native | BEP52 | verify_inclusion | 100000 | 7752 | 0 | 0 | 816 |
| native | BEP52 | make_multi | 100000 | 304 | 2024 | 8912862 | 1200 |
| native | BEP52 | verify_multi | 100000 | 44740 | 2112 | 0 | 1200 |
| native | BEP52 | one_leaf | 100000 | 7896 | 0 | 8912862 | 0 |
| native | BEP52 | adjacent | 100000 | 8089 | 0 | 8912862 | 0 |
| native | BEP52 | dispersed | 100000 | 45972 | 0 | 8912862 | 0 |
| native | BEP52 | equal | 100000 | 36 | 0 | 17825724 | 0 |
| native | BEP52 | different | 100000 | 398 | 0 | 17825724 | 0 |
| native | BEP52 | reference | 1000000 | 488364624 | 32000000 | 0 | 0 |
| native | BEP52 | compute_root | 1000000 | 497303340 | 704 | 0 | 0 |
| native | BEP52 | frontier | 1000000 | 484083716 | 704 | 0 | 0 |
| wasip2 | BEP52 | block | 1 | 55487 | 0 | 0 | 0 |
| wasip2 | BEP52 | pair | 2 | 700 | 0 | 0 | 0 |
| wasip2 | MS-SMT-V1 | compress | 2 | 1164 | 10272 | 10280 | 74 |
| wasip2 | MS-SMT-V1 | expand | 2 | 1730 | 10272 | 10280 | 74 |
| wasip2 | MS-SMT-V1 | insert | 2 | 156076 | 10240 | 39008 | 0 |
| wasip2 | MS-SMT-V1 | replace | 2 | 158917 | 10240 | 39008 | 0 |
| wasip2 | MS-SMT-V1 | remove | 2 | 5405 | 10240 | 39008 | 0 |
| wasip2 | MLS | reduce | 4 | 3553 | 240 | 0 | 0 |
| wasip2 | Utreexo | delete_insert | 15 | 1978 | 552 | 2088 | 0 |
| wasip2 | BEP52 | reference | 100000 | 69469016 | 3200000 | 0 | 0 |
| wasip2 | BEP52 | compute_root | 100000 | 59008521 | 700 | 0 | 0 |
| wasip2 | BEP52 | frontier | 100000 | 59369352 | 700 | 0 | 0 |
| wasip2 | BEP52 | materialize | 100000 | 69060950 | 0 | 8912862 | 0 |
| wasip2 | BEP52 | cold_cache | 100000 | 64792690 | 0 | 8912862 | 0 |
| wasip2 | BEP52 | hot_cache | 100000 | 186 | 0 | 8912862 | 0 |
| wasip2 | BEP52 | lookup | 100000 | 142 | 0 | 8912862 | 0 |
| wasip2 | BEP52 | make_inclusion | 100000 | 295 | 1684 | 8912862 | 680 |
| wasip2 | BEP52 | verify_inclusion | 100000 | 14391 | 0 | 0 | 680 |
| wasip2 | BEP52 | make_multi | 100000 | 531 | 1684 | 8912862 | 1000 |
| wasip2 | BEP52 | verify_multi | 100000 | 75054 | 1056 | 0 | 1000 |
| wasip2 | BEP52 | one_leaf | 100000 | 15513 | 0 | 8912862 | 0 |
| wasip2 | BEP52 | adjacent | 100000 | 10315 | 0 | 8912862 | 0 |
| wasip2 | BEP52 | dispersed | 100000 | 58589 | 0 | 8912862 | 0 |
| wasip2 | BEP52 | equal | 100000 | 166 | 0 | 17825724 | 0 |
| wasip2 | BEP52 | different | 100000 | 650 | 0 | 17825724 | 0 |
| wasip2 | BEP52 | reference | 1000000 | 745671553 | 32000000 | 0 | 0 |
| wasip2 | BEP52 | compute_root | 1000000 | 640568207 | 700 | 0 | 0 |
| wasip2 | BEP52 | frontier | 1000000 | 601811998 | 700 | 0 | 0 |
| wasip3 | BEP52 | block | 1 | 55783 | 0 | 0 | 0 |
| wasip3 | BEP52 | pair | 2 | 701 | 0 | 0 | 0 |
| wasip3 | MS-SMT-V1 | compress | 2 | 1151 | 10272 | 10280 | 74 |
| wasip3 | MS-SMT-V1 | expand | 2 | 1647 | 10272 | 10280 | 74 |
| wasip3 | MS-SMT-V1 | insert | 2 | 155603 | 10240 | 39008 | 0 |
| wasip3 | MS-SMT-V1 | replace | 2 | 155269 | 10240 | 39008 | 0 |
| wasip3 | MS-SMT-V1 | remove | 2 | 5292 | 10240 | 39008 | 0 |
| wasip3 | MLS | reduce | 4 | 3481 | 240 | 0 | 0 |
| wasip3 | Utreexo | delete_insert | 15 | 2019 | 552 | 2088 | 0 |
| wasip3 | BEP52 | reference | 100000 | 59363394 | 3200000 | 0 | 0 |
| wasip3 | BEP52 | compute_root | 100000 | 61001211 | 700 | 0 | 0 |
| wasip3 | BEP52 | frontier | 100000 | 59570269 | 700 | 0 | 0 |
| wasip3 | BEP52 | materialize | 100000 | 69724846 | 0 | 8912862 | 0 |
| wasip3 | BEP52 | cold_cache | 100000 | 64968593 | 0 | 8912862 | 0 |
| wasip3 | BEP52 | hot_cache | 100000 | 173 | 0 | 8912862 | 0 |
| wasip3 | BEP52 | lookup | 100000 | 129 | 0 | 8912862 | 0 |
| wasip3 | BEP52 | make_inclusion | 100000 | 284 | 1684 | 8912862 | 680 |
| wasip3 | BEP52 | verify_inclusion | 100000 | 9876 | 0 | 0 | 680 |
| wasip3 | BEP52 | make_multi | 100000 | 568 | 1684 | 8912862 | 1000 |
| wasip3 | BEP52 | verify_multi | 100000 | 57660 | 1056 | 0 | 1000 |
| wasip3 | BEP52 | one_leaf | 100000 | 10434 | 0 | 8912862 | 0 |
| wasip3 | BEP52 | adjacent | 100000 | 10321 | 0 | 8912862 | 0 |
| wasip3 | BEP52 | dispersed | 100000 | 60559 | 0 | 8912862 | 0 |
| wasip3 | BEP52 | equal | 100000 | 174 | 0 | 17825724 | 0 |
| wasip3 | BEP52 | different | 100000 | 504 | 0 | 17825724 | 0 |
| wasip3 | BEP52 | reference | 1000000 | 607001045 | 32000000 | 0 | 0 |
| wasip3 | BEP52 | compute_root | 1000000 | 599472727 | 700 | 0 | 0 |
| wasip3 | BEP52 | frontier | 1000000 | 627889378 | 700 | 0 | 0 |
| emscripten | BEP52 | block | 1 | 378364 | 0 | 0 | 0 |
| emscripten | BEP52 | pair | 2 | 1129 | 0 | 0 | 0 |
| emscripten | MS-SMT-V1 | compress | 2 | 1690 | 10272 | 10280 | 74 |
| emscripten | MS-SMT-V1 | expand | 2 | 2336 | 10272 | 10280 | 74 |
| emscripten | MS-SMT-V1 | insert | 2 | 175533 | 10240 | 39008 | 0 |
| emscripten | MS-SMT-V1 | replace | 2 | 153894 | 10240 | 39008 | 0 |
| emscripten | MS-SMT-V1 | remove | 2 | 6259 | 10240 | 39008 | 0 |
| emscripten | MLS | reduce | 4 | 3621 | 240 | 0 | 0 |
| emscripten | Utreexo | delete_insert | 15 | 10454 | 552 | 2088 | 0 |
| emscripten | BEP52 | reference | 100000 | 59107639 | 3200000 | 0 | 0 |
| emscripten | BEP52 | compute_root | 100000 | 58672370 | 700 | 0 | 0 |
| emscripten | BEP52 | frontier | 100000 | 64043111 | 700 | 0 | 0 |
| emscripten | BEP52 | materialize | 100000 | 68879814 | 0 | 8912862 | 0 |
| emscripten | BEP52 | cold_cache | 100000 | 64730699 | 0 | 8912862 | 0 |
| emscripten | BEP52 | hot_cache | 100000 | 256 | 0 | 8912862 | 0 |
| emscripten | BEP52 | lookup | 100000 | 194 | 0 | 8912862 | 0 |
| emscripten | BEP52 | make_inclusion | 100000 | 392 | 1684 | 8912862 | 680 |
| emscripten | BEP52 | verify_inclusion | 100000 | 9872 | 0 | 0 | 680 |
| emscripten | BEP52 | make_multi | 100000 | 1287 | 1684 | 8912862 | 1000 |
| emscripten | BEP52 | verify_multi | 100000 | 56914 | 1056 | 0 | 1000 |
| emscripten | BEP52 | one_leaf | 100000 | 10113 | 0 | 8912862 | 0 |
| emscripten | BEP52 | adjacent | 100000 | 10472 | 0 | 8912862 | 0 |
| emscripten | BEP52 | dispersed | 100000 | 57384 | 0 | 8912862 | 0 |
| emscripten | BEP52 | equal | 100000 | 294 | 0 | 17825724 | 0 |
| emscripten | BEP52 | different | 100000 | 926 | 0 | 17825724 | 0 |
| emscripten | BEP52 | reference | 1000000 | 652424539 | 32000000 | 0 | 0 |
| emscripten | BEP52 | compute_root | 1000000 | 586569667 | 700 | 0 | 0 |
| emscripten | BEP52 | frontier | 1000000 | 592383395 | 700 | 0 | 0 |

## Cost of inclusion

A Linux x86-64 consumer compiled an empty main with `webcpp/hash.hpp`.
For the original include path a scratch directory supplied that header
from d60c59290343f03a9e92106db244e843efccd6e2. No other pre-existing
public header changed. The second build used the umbrella at 0205413.
The third built and ran `example/trees_quick_start.cpp` and checked the
complete output against `trees_quick_start.expected`. Each run used GCC
14.2.0, `-std=c++23 -O3 -DNDEBUG -Wall -Wextra -Werror`, public include
paths for hash, config and secure, and Boost as a system include.
Times include the link. CPU seconds sum child user and system time.
GNU strip 2.44 wrote separate copies.

Three rounds rotated the starting input. Each cell reports the three
observations in order and their median in parentheses. Sizes were
constant across rounds.

| Translation unit | Wall seconds | CPU seconds | Executable bytes | Stripped bytes |
|---|---|---|---:|---:|
| Original umbrella | 2.231, 1.474, 1.515 (1.515) | 2.224, 1.472, 1.507 (1.507) | 19016 | 14696 |
| Candidate umbrella | 2.163, 1.915, 1.770 (1.915) | 2.145, 1.903, 1.768 (1.903) | 19016 | 14696 |
| Two-leaf example | 2.509, 2.596, 2.291 (2.509) | 2.506, 2.587, 2.288 (2.506) | 59752 | 51720 |

The empty consumer retained the same executable size. The median wall
time rose from 1.515 to 1.915 seconds. Three samples in a shared guest
give only a local indication of the cost of including the umbrella.
