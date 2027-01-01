# Native benchmark results for the Intrusive candidate

The measurements of graph, sparse and sequence storage below predate the
separation of algorithm headers. They describe those specific runs.
See [the algorithm review](algorithms.md) and [current frontier
measurements](frontier-performance.md) for the independent public headers.
The [matched comparison](#matched-comparison) uses only the current
structural implementation.

For a million precomputed leaf digests, the borrowed frontier needed **717
bytes of explicit state** and reached **809,932 leaves/s**. The row reducer
kept a 32,000,000-byte buffer and reached 674,459 leaves/s in the same
executable. The frontier's median elapsed time was 16.7% lower in this
run.

## Measurement scope

These are native Linux x86-64 observations on a shared Intel Xeon Platinum
8573C host. The main runs used GCC 14.2.0, C++23, Boost 1.93.0 and the
WebCPP B2 release configuration with `<optimization>speed`. The commitment
clients use WebCPP.Hash with Boost.Hash2. The graph comparison runs Boost.Graph
directly. Inputs are deterministic and need no random seed. Timing uses
`std::chrono::steady_clock`. All times below are elapsed nanoseconds per
complete operation unless a column gives another unit.

| Run and raw evidence | Data rows | Native executable bytes | Timed work |
|---|---:|---:|---|
| [Sequence](evidence/measure-sequence.csv) | 18 | 65,392 | Generate ordered digests and compute a root |
| [Graph](evidence/measure-graph.csv) | 12 | 56,760 | One breadth-first visit, including visitor callbacks |
| [Sparse](evidence/measure-sparse.csv) | 34 | 86,168 | Generate addresses and insert a complete batch of asset commitments |

Executable sizes are file lengths of the corresponding B2 outputs before
any separate stripping step. Different executables expose different
operations. These figures cannot isolate the size cost of a header, one
template instantiation or one hash call. Data rows count workload
configurations, independently of the number of timed samples or test cases.

## Sequence reduction and the cost of abstraction

[The sequence benchmark](source/bench/sequence.cpp) starts at ordinal one.
It writes each ordinal as a little-endian 64-bit integer in the first eight
bytes of a zero-filled 32-byte digest. Both algorithms generate these bytes
inside the timed section. Both use the same ordered SHA-256 pair operation
and the same height-dependent BEP 52 empty digests. Throughput counts the
32-byte inputs. A file reader hashing raw 16 KiB blocks would perform
additional work.

The row algorithm overwrites the input buffer one level at a time. The
frontier consumes a projected integer range, combines equal-height subtrees
by binary carries and closes any remaining gaps on the right. The driver
compares the final commitment with the row result, checks the leaf count,
performs a warmup for each method and checks every timed result after the
clock stops. The CSV retains the individual samples in collection order.
There are 21 samples through 10,000 leaves and five above that. A nearest-rank
p95 on five observations is simply the maximum.

| Leaves | Row median | Frontier median | Row workspace, bytes | Frontier workspace, bytes |
|---:|---:|---:|---:|---:|
| 1 | 38 | 50 | 32 | 717 |
| 10 | 11,230 | 11,928 | 320 | 717 |
| 100 | 98,546 | 95,401 | 3,200 | 717 |
| 1,000 | 912,027 | 979,105 | 32,000 | 717 |
| 5,000 | 4,992,432 | 4,873,259 | 160,000 | 717 |
| 10,000 | 10,076,807 | 10,107,881 | 320,000 | 717 |
| 50,000 | 79,307,308 | 66,871,124 | 1,600,000 | 717 |
| 100,000 | 131,759,183 | 128,730,378 | 3,200,000 | 717 |
| 1,000,000 | 1,482,670,786 | 1,234,671,668 | 32,000,000 | 717 |

At one million inputs the row samples ranged from 1.365 to 1.656 seconds
and the frontier samples from 1.158 to 1.379 seconds. Dividing 32,000,000
bytes by the median gives about 21,582,674 and 25,917,822 bytes/s respectively.
At 10,000 inputs the medians differed by only 31,074 ns, about 0.31% of
the row time. Relative performance changes with the input size.

The frontier total includes 21 optional slots plus the handle. The fixed
budget covers the maximum input. A caller sizing for exactly one
million leaves needs 20 levels. The row total counts the vector payload.
Both buffers exist in this process, including during the streaming
measurement. The difference describes what each algorithm needs from the
caller. It cannot be read as a measured reduction in process RSS. Temporary
digest values, backend state, stack frames and allocator metadata are
outside these two numbers.

## Graph representation

[The graph benchmark](source/bench/graph.cpp) constructs a perfect tree
with 1, 4, 256 or 16,384 leaves. It calls the same
`boost::breadth_first_visit` with the same visitor, queue policy, initial
colors and left-before-right order for each representation. Construction,
edge insertion, resetting colors and calculating the independent in-order
level enumeration happen outside the timer. Each visit must match the
expected discovery count, examined edges, queue peak and order-sensitive
checksum. Two warmup visits precede 21 observations.

The largest case visits 32,767 vertices and 32,766 directed edges. All
three models produced checksum 9,773,168,214,016 and peaked at 16,384
queued descriptors. Rates divide each count by median elapsed seconds.

| Representation | Median ns | p95 ns | Million vertices/s | Million edges/s | Record bytes |
|---|---:|---:|---:|---:|---:|
| Implicit geometry | 53,749 | 109,261 | 609.63 | 609.61 | 0 |
| Linked records | 251,995 | 456,968 | 130.03 | 130.03 | 3,669,848 |
| Boost adjacency_list | 132,625 | 185,444 | 247.07 | 247.06 | Unmeasured |

Each visit reserved 393,204 bytes for the full queue and colors. The
implicit view derives incidence arithmetically and needs no per-vertex
or per-edge records. The linked case used 56 bytes per vertex and 56 per
edge on this ABI. It supports externally maintained connectivity. The
implicit shape is suitable when the tree geometry is fixed. The
adjacency-list implementation owns its internal storage and the benchmark
does not count that storage. The linked traversal took 4.69 times the
implicit median on this shape. All three used the same Boost traversal,
so the contrast concerns how neighbors are represented and accessed.

Two additional standalone runs used `-O3 -DNDEBUG`. On the same largest
shape the [GCC run](linked-bfs-gcc.csv) reported medians of 148,010,
642,246 and 242,541 ns in the table's order. The [Clang run](linked-bfs-clang.csv)
reported 88,569, 293,486 and 204,389 ns. Clang 24.0.0git from the SDK
targeted native Linux x86-64. The [standalone procedure](linked-contract.md)
records its flags. The GCC linked maximum exceeded 40 milliseconds. The
large variation across and within runs makes a compiler ranking premature.

## Sparse commitments

[The sparse benchmark](source/bench/sparse.cpp) uses a depth-256 Taproot
Assets BranchV0 tree, externally supplied array-of-structures storage and
a table of empty commitments. Addresses contain successive ordinals starting
at zero, low byte first, with remaining bytes zero. The payloads alternate
between `left` with sum 3 and `right` with sum 5. The driver prepares both
leaf hashes, the empty table, arena and rollback frames outside the timer.
It clears the tree before each batch. The timed part constructs keys and
performs all 256 parent operations per insertion. The driver checks the
total for each case and the independent two-leaf digest. The CSV records
the resulting root. One warmup precedes 21 measured batches per case.

The sweep covers 0, 1, 2, 3, 7, 8, 9, 255, 256, 257, 1,000 and 10,000
leaves. The 16-bit series stops at 257. The index maximum denotes absence,
and the larger populations exceed its representable arena. At 257 leaves
all three widths used 64,247 slots. Alignment made both 16-bit and 32-bit
slots 56 bytes here. Choosing the narrowest integer alone would therefore
reduce the available capacity without saving any slot bytes on this host.

| Index width | Leaves | Live slots | Slot bytes | Arena payload bytes | Scratch bytes | Median ns | p95 ns |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 32 bits | 10,000 | 2,446,383 | 56 | 136,997,448 | 14,392 | 1,466,754,564 | 2,815,991,064 |
| 64 bits | 10,000 | 2,446,383 | 64 | 156,568,512 | 16,448 | 1,464,648,977 | 2,071,306,063 |

Both widths produced the same root beginning `18a60345fffb6160`. On this
corpus the 32-bit representation saved 19,571,064 arena bytes and 2,056
bytes across 257 transaction frames. Median times differed by less than
0.15%. A separate [standalone run](sparse-benchmark.csv) produced medians
of 1.684 and 1.406 seconds. Its [measurement notes](sparse-results.md)
describe that build. Prefer a width that can address the required arena
and measure the actual layout before assuming a timing benefit. No
structure-of-arrays or compressed trie timing appears in these files.

## Reproduction

Use a WebCPP checkout with this candidate's [source](source/) registered
as `libs/intrusive`, Boost 1.93.0 and the configured B2 toolchain. Run from the
superproject root. Choose a fresh output path for each experiment. The
candidate [Jamfile](source/bench/Jamfile) marks the three optimized
executables as explicit targets. A no-argument invocation runs a shorter
correctness sweep. A failing invocation must stop measurement.

```sh
set -eu
out=$(mktemp -d)
b2 -j2 variant=release --user-config=.local/user-config.jam \
    --build-dir="$out/candidate" libs/intrusive/bench//sequence \
    libs/intrusive/bench//graph libs/intrusive/bench//sparse
for name in sequence graph sparse
do
    exe=$(find "$out/candidate" -type f -name "$name" -executable -print -quit)
    test -n "$exe"
    "$exe"
    "$exe" --measure > "$out/measure-$name.csv"
done

wc -l "$out"/*.csv
```

Including one header per file, expect 19 sequence, 13 graph and 35 sparse
lines. Inspect both successful exit status and row counts.
The sequence file includes raw samples. The graph and sparse files retain
minimum, median, nearest-rank p95 and maximum. A timing row certifies only
the checks performed in that executable.

## Additional workloads and cost of including headers

The first 64 workload rows were collected before the closing lint refactor.
The [supplementary measurements](navigation-benchmarks.md) cover 270
configurations with 21 observations each. They include degenerate trees,
explicit path walks, Patricia search, shared and cyclic graphs, CSR, parallel
channels, suspended cursors, view and copy controls, and full and incremental
commitment work. Keep the two series separate. The native test and example
reports use a fresh build of the review snapshot.

For a minimal caller computing the in-order root from an argument, compile
and link once to warm up each input and take five more samples, alternating
the order. Record child process user plus system CPU time. This measures a
complete compiler and linker invocation with GCC 14.2.0 on Linux x86-64,
C++23, -O3, -DNDEBUG and -fno-exceptions, without LTO. The same compiler,
linker, standard library and include paths are used in each pair. See
[the samples](evidence/header-cost.csv) and [disassembly](evidence/assembly.log).

| Include under webcpp | Median CPU ms | File bytes | Stripped bytes | Text bytes |
|---|---:|---:|---:|---:|
| intrusive/geometry.hpp | 902.383 | 15,864 | 14,280 | 1,283 |
| intrusive.hpp | 5,539.407 | 18,728 | 14,488 | 5,537 |

The instruction bytes of the exported root_of function matched across the
two headers within GCC 14 and within Clang 24. Whole executable sizes differed
under GCC. Prefer the granular header for a client that only needs this
geometry. The function performs integer arithmetic and makes no digest call.
This comparison says nothing about the cost of a backend or secure cleanup.

From the reference directory, with the variables from [validation.md](validation.md)
and a Clang installation that targets x86-64 Linux, run the following.

```bash
python3 -B controls/header_cost.py "$WEB_CPP" "$BOOST_INCLUDE"
python3 -B controls/assembly.py "$WEB_CPP" "$BOOST_INCLUDE" --clang "$CLANG_CPP"
```

## Remaining evidence

There are no timings here for WebAssembly, a browser, another operating
system, another cryptographic backend or an owning WebCPP container.
None of the figures estimates RSS, WebAssembly pages, maximum stack
consumption or allocator overhead. These measurements contain no direct C
control. They cannot substantiate a claim of zero abstraction overhead.

## Matched comparison

The [sequence](evidence/closing-sequence.csv), [graph](evidence/closing-graph.csv)
and [sparse](evidence/closing-sparse.csv) records repeat 64 configurations
from the earlier storage measurements. They provide a separate baseline.

The [streaming client](controls/stream.cpp) receives precomputed block
digests. It compares three ways of invoking one structural reduction.
The free operations clear the table, append the input range and finalize.
The member calls do the same work with bound rules for precomputed leaves.
The third form calls `compute_root`. All three use the example's ordered
parent and padding operations. No caller computes the digest of a block
again. Setup, formatting and verification occur outside the timed interval.

An [independent reducer](controls/stream_oracle.py) pads a row explicitly
and computes the expected roots before either executable starts. Each
executable checks all three roots for 1, 3, 17, 65,537 and 1,000,000 inputs.
The last two sizes have 21 and nine timed trials in rotating order. Every
root is rechecked. The [GCC samples](evidence/matched-gcc.csv) and
[Clang samples](evidence/matched-clang.csv) include the order and value per
trial. [The summary](evidence/supplemental.log) prints the median and the
95th percentile only for sufficiently large samples. Elapsed time on a
shared build machine includes scheduling delays. These observations do
not determine a ranking between the three call forms.

```bash
cd "$REF"
flags=(-std=c++23 -O3 -DNDEBUG -Wall -Wextra -Werror -isystem "$BOOST_INCLUDE"
    -I"$WEB_CPP/libs/config/include" -I"$WEB_CPP/libs/secure/include"
    -I"$WEB_CPP/libs/hash/include" -I"$PWD/source/include"
    -I"$PWD/source/example")
python3 -B controls/stream_oracle.py > "$OUT/anchors"
g++ "${flags[@]}" controls/stream.cpp -o "$OUT/matched-gcc"
"$CLANG_CPP" --target=x86_64-linux-gnu --sysroot=/ --gcc-toolchain=/usr \
    --ld-path=/usr/bin/ld "${flags[@]}" controls/stream.cpp -o "$OUT/matched-clang"
for compiler in gcc clang; do
    "$OUT/matched-$compiler" < "$OUT/anchors"
    "$OUT/matched-$compiler" --measure < "$OUT/anchors" > "$OUT/matched-$compiler.csv"
done
python3 -B controls/results.py
```

The summary reads the evidence directory in this review. To summarize a
later run, use a separate copy of the review and replace its matching CSVs.
