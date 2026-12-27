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
four-core CPU quota, concurrently with unrelated builds. Scheduling noise
is visible in the raw times. Sub-microsecond timings include clock and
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
  capacity. MS-SMT codec workspace budgets a temporary path and a bitmap.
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
- File hashes identify these measurement binaries on this host. Subsequent
  formatting and lint edits are outside the measured behavior. The binaries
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
materialized root hashes nothing. The stripped GCC executable was 150,248
bytes. The RSS column is in KiB.

| Target | Binary bytes | Peak RSS | SHA-256 |
|---|---:|---:|---|
| native | 172152 | 35972 | 53d12d212e617b117c02cba54b3a4ded9324ceeef9afa093249449d34b27e211 |
| wasip2 | 553373 | 52260 | f479282e025a11a06eb268a1e8c19f314476604745395a809ca0e881c08c57a3 |
| wasip3 | 575793 | 58776 | d0cc6aa3596f52ef9726ada757c987b0e2ef85a9c79243046ae4cdbe9dfecc86 |
| emscripten | 253868 | 72684 | c73f93341cdacab9fe0e53cece1c6c18324b6bb25f2dc0375e87ca7994c117fb |

| Target | Profile | Operation | Leaves | Median ns | Workspace B | Storage B | Proof B |
|---|---|---|---:|---:|---:|---:|---:|
| native | BEP52 | block | 1 | 84102 | 0 | 0 | 0 |
| native | BEP52 | pair | 2 | 760 | 0 | 0 | 0 |
| native | MS-SMT-V1 | compress | 2 | 844 | 10272 | 10280 | 74 |
| native | MS-SMT-V1 | expand | 2 | 2014 | 10272 | 10280 | 74 |
| native | MS-SMT-V1 | insert | 2 | 220192 | 10240 | 43112 | 0 |
| native | MS-SMT-V1 | replace | 2 | 226454 | 10240 | 43112 | 0 |
| native | MS-SMT-V1 | remove | 2 | 5467 | 10240 | 43112 | 0 |
| native | MLS | reduce | 4 | 4353 | 288 | 0 | 0 |
| native | Utreexo | delete_insert | 15 | 2225 | 584 | 2088 | 0 |
| native | BEP52 | reference | 100000 | 681868106 | 3200000 | 0 | 0 |
| native | BEP52 | compute_root | 100000 | 499461494 | 704 | 0 | 0 |
| native | BEP52 | frontier | 100000 | 577597429 | 704 | 0 | 0 |
| native | BEP52 | materialize | 100000 | 601614966 | 0 | 8912862 | 0 |
| native | BEP52 | cold_cache | 100000 | 656631501 | 0 | 8912862 | 0 |
| native | BEP52 | hot_cache | 100000 | 40 | 0 | 8912862 | 0 |
| native | BEP52 | lookup | 100000 | 51 | 0 | 8912862 | 0 |
| native | BEP52 | make_inclusion | 100000 | 406 | 2024 | 8912862 | 816 |
| native | BEP52 | verify_inclusion | 100000 | 13282 | 0 | 0 | 816 |
| native | BEP52 | make_multi | 100000 | 610 | 2024 | 8912862 | 1200 |
| native | BEP52 | verify_multi | 100000 | 73361 | 0 | 0 | 1200 |
| native | BEP52 | one_leaf | 100000 | 14728 | 0 | 8912862 | 0 |
| native | BEP52 | adjacent | 100000 | 14640 | 0 | 8912862 | 0 |
| native | BEP52 | dispersed | 100000 | 93639 | 0 | 8912862 | 0 |
| native | BEP52 | equal | 100000 | 45 | 0 | 17825724 | 0 |
| native | BEP52 | different | 100000 | 675 | 0 | 17825724 | 0 |
| native | BEP52 | reference | 1000000 | 4298998949 | 32000000 | 0 | 0 |
| native | BEP52 | compute_root | 1000000 | 6441520924 | 704 | 0 | 0 |
| native | BEP52 | frontier | 1000000 | 4265846326 | 704 | 0 | 0 |
| wasip2 | BEP52 | block | 1 | 75558 | 0 | 0 | 0 |
| wasip2 | BEP52 | pair | 2 | 1077 | 0 | 0 | 0 |
| wasip2 | MS-SMT-V1 | compress | 2 | 1729 | 10272 | 10280 | 74 |
| wasip2 | MS-SMT-V1 | expand | 2 | 2626 | 10272 | 10280 | 74 |
| wasip2 | MS-SMT-V1 | insert | 2 | 259764 | 10240 | 39008 | 0 |
| wasip2 | MS-SMT-V1 | replace | 2 | 264000 | 10240 | 39008 | 0 |
| wasip2 | MS-SMT-V1 | remove | 2 | 9686 | 10240 | 39008 | 0 |
| wasip2 | MLS | reduce | 4 | 4747 | 240 | 0 | 0 |
| wasip2 | Utreexo | delete_insert | 15 | 2878 | 552 | 2088 | 0 |
| wasip2 | BEP52 | reference | 100000 | 594531079 | 3200000 | 0 | 0 |
| wasip2 | BEP52 | compute_root | 100000 | 584218663 | 700 | 0 | 0 |
| wasip2 | BEP52 | frontier | 100000 | 542442406 | 700 | 0 | 0 |
| wasip2 | BEP52 | materialize | 100000 | 800662257 | 0 | 8912862 | 0 |
| wasip2 | BEP52 | cold_cache | 100000 | 1027779671 | 0 | 8912862 | 0 |
| wasip2 | BEP52 | hot_cache | 100000 | 251 | 0 | 8912862 | 0 |
| wasip2 | BEP52 | lookup | 100000 | 221 | 0 | 8912862 | 0 |
| wasip2 | BEP52 | make_inclusion | 100000 | 485 | 1684 | 8912862 | 680 |
| wasip2 | BEP52 | verify_inclusion | 100000 | 15353 | 0 | 0 | 680 |
| wasip2 | BEP52 | make_multi | 100000 | 1366 | 1684 | 8912862 | 1000 |
| wasip2 | BEP52 | verify_multi | 100000 | 99163 | 0 | 0 | 1000 |
| wasip2 | BEP52 | one_leaf | 100000 | 15408 | 0 | 8912862 | 0 |
| wasip2 | BEP52 | adjacent | 100000 | 24436 | 0 | 8912862 | 0 |
| wasip2 | BEP52 | dispersed | 100000 | 117272 | 0 | 8912862 | 0 |
| wasip2 | BEP52 | equal | 100000 | 216 | 0 | 17825724 | 0 |
| wasip2 | BEP52 | different | 100000 | 1091 | 0 | 17825724 | 0 |
| wasip2 | BEP52 | reference | 1000000 | 6462683329 | 32000000 | 0 | 0 |
| wasip2 | BEP52 | compute_root | 1000000 | 2225675861 | 700 | 0 | 0 |
| wasip2 | BEP52 | frontier | 1000000 | 2425274430 | 700 | 0 | 0 |
| wasip3 | BEP52 | block | 1 | 90334 | 0 | 0 | 0 |
| wasip3 | BEP52 | pair | 2 | 1328 | 0 | 0 | 0 |
| wasip3 | MS-SMT-V1 | compress | 2 | 1935 | 10272 | 10280 | 74 |
| wasip3 | MS-SMT-V1 | expand | 2 | 2815 | 10272 | 10280 | 74 |
| wasip3 | MS-SMT-V1 | insert | 2 | 285782 | 10240 | 39008 | 0 |
| wasip3 | MS-SMT-V1 | replace | 2 | 294711 | 10240 | 39008 | 0 |
| wasip3 | MS-SMT-V1 | remove | 2 | 9363 | 10240 | 39008 | 0 |
| wasip3 | MLS | reduce | 4 | 5085 | 240 | 0 | 0 |
| wasip3 | Utreexo | delete_insert | 15 | 3004 | 552 | 2088 | 0 |
| wasip3 | BEP52 | reference | 100000 | 466490147 | 3200000 | 0 | 0 |
| wasip3 | BEP52 | compute_root | 100000 | 380622440 | 700 | 0 | 0 |
| wasip3 | BEP52 | frontier | 100000 | 400292676 | 700 | 0 | 0 |
| wasip3 | BEP52 | materialize | 100000 | 392914129 | 0 | 8912862 | 0 |
| wasip3 | BEP52 | cold_cache | 100000 | 402539861 | 0 | 8912862 | 0 |
| wasip3 | BEP52 | hot_cache | 100000 | 238 | 0 | 8912862 | 0 |
| wasip3 | BEP52 | lookup | 100000 | 195 | 0 | 8912862 | 0 |
| wasip3 | BEP52 | make_inclusion | 100000 | 433 | 1684 | 8912862 | 680 |
| wasip3 | BEP52 | verify_inclusion | 100000 | 15873 | 0 | 0 | 680 |
| wasip3 | BEP52 | make_multi | 100000 | 1554 | 1684 | 8912862 | 1000 |
| wasip3 | BEP52 | verify_multi | 100000 | 89170 | 0 | 0 | 1000 |
| wasip3 | BEP52 | one_leaf | 100000 | 15952 | 0 | 8912862 | 0 |
| wasip3 | BEP52 | adjacent | 100000 | 16054 | 0 | 8912862 | 0 |
| wasip3 | BEP52 | dispersed | 100000 | 96838 | 0 | 8912862 | 0 |
| wasip3 | BEP52 | equal | 100000 | 208 | 0 | 17825724 | 0 |
| wasip3 | BEP52 | different | 100000 | 967 | 0 | 17825724 | 0 |
| wasip3 | BEP52 | reference | 1000000 | 6416460158 | 32000000 | 0 | 0 |
| wasip3 | BEP52 | compute_root | 1000000 | 3054203089 | 700 | 0 | 0 |
| wasip3 | BEP52 | frontier | 1000000 | 2606383483 | 700 | 0 | 0 |
| emscripten | BEP52 | block | 1 | 56502 | 0 | 0 | 0 |
| emscripten | BEP52 | pair | 2 | 1110 | 0 | 0 | 0 |
| emscripten | MS-SMT-V1 | compress | 2 | 1714 | 10272 | 10280 | 74 |
| emscripten | MS-SMT-V1 | expand | 2 | 2478 | 10272 | 10280 | 74 |
| emscripten | MS-SMT-V1 | insert | 2 | 150683 | 10240 | 39008 | 0 |
| emscripten | MS-SMT-V1 | replace | 2 | 147660 | 10240 | 39008 | 0 |
| emscripten | MS-SMT-V1 | remove | 2 | 6510 | 10240 | 39008 | 0 |
| emscripten | MLS | reduce | 4 | 3388 | 240 | 0 | 0 |
| emscripten | Utreexo | delete_insert | 15 | 10041 | 552 | 2088 | 0 |
| emscripten | BEP52 | reference | 100000 | 225827813 | 3200000 | 0 | 0 |
| emscripten | BEP52 | compute_root | 100000 | 269974730 | 700 | 0 | 0 |
| emscripten | BEP52 | frontier | 100000 | 184802015 | 700 | 0 | 0 |
| emscripten | BEP52 | materialize | 100000 | 220484217 | 0 | 8912862 | 0 |
| emscripten | BEP52 | cold_cache | 100000 | 133113288 | 0 | 8912862 | 0 |
| emscripten | BEP52 | hot_cache | 100000 | 233 | 0 | 8912862 | 0 |
| emscripten | BEP52 | lookup | 100000 | 183 | 0 | 8912862 | 0 |
| emscripten | BEP52 | make_inclusion | 100000 | 423 | 1684 | 8912862 | 680 |
| emscripten | BEP52 | verify_inclusion | 100000 | 9553 | 0 | 0 | 680 |
| emscripten | BEP52 | make_multi | 100000 | 1885 | 1684 | 8912862 | 1000 |
| emscripten | BEP52 | verify_multi | 100000 | 55978 | 0 | 0 | 1000 |
| emscripten | BEP52 | one_leaf | 100000 | 9950 | 0 | 8912862 | 0 |
| emscripten | BEP52 | adjacent | 100000 | 10012 | 0 | 8912862 | 0 |
| emscripten | BEP52 | dispersed | 100000 | 56138 | 0 | 8912862 | 0 |
| emscripten | BEP52 | equal | 100000 | 242 | 0 | 17825724 | 0 |
| emscripten | BEP52 | different | 100000 | 1240 | 0 | 17825724 | 0 |
| emscripten | BEP52 | reference | 1000000 | 4329609372 | 32000000 | 0 | 0 |
| emscripten | BEP52 | compute_root | 1000000 | 4682674323 | 700 | 0 | 0 |
| emscripten | BEP52 | frontier | 1000000 | 3902298057 | 700 | 0 | 0 |

## Cost of inclusion

An additional Linux test compiled and linked an empty main that includes
`webcpp/hash.hpp`. The first build selected a scratch copy of the original
umbrella from hash d60c59290343f03a9e92106db244e843efccd6e2. The second used the
candidate. A third built and ran `example/trees_quick_start.cpp`, comparing
the complete output to `trees_quick_start.expected`. This was one observation
per input with GCC 14.2.0, `-std=c++23 -O3 -DNDEBUG -Wall -Wextra -Werror`,
the public include paths for hash, config and secure, and Boost as a system
include directory. Times include the link. CPU seconds sum child user and
system time for that invocation. GNU strip wrote a separate copy.

| Translation unit | Wall seconds | CPU seconds | Executable bytes | Stripped bytes |
|---|---:|---:|---:|---:|
| Original umbrella | 9.650 | 4.333 | 19016 | 14696 |
| Candidate umbrella | 15.512 | 4.531 | 19016 | 14696 |
| Two-leaf example | 17.185 | 5.143 | 59696 | 51720 |

The empty consumer's file size was unchanged. Build contention and the
single observation per input preclude a reliable estimate of the change
in compile time.
