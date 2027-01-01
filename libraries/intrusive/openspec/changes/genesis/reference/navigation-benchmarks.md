# Native navigation, Patricia and commitment measurements

[Standalone client](controls/navigation.cpp) · [Raw samples](evidence/navigation.csv) ·
[Other controls](benchmarks.md)

## Reproduction

Run from this reference directory. Set `WEB_CPP` to the superproject and
`BOOST_INCLUDE` to the directory containing Boost headers. The reference
source tree stays separate. The client includes the public intrusive
headers and uses the example digest adapter for the hashing workloads.

```sh
set -eu
out=$(mktemp -d)
time g++ -std=c++23 -Wall -Wextra -Werror \
    -I"$WEB_CPP/libs/hash/include" -I"$WEB_CPP/libs/config/include" \
    -I"$WEB_CPP/libs/secure/include" -isystem "$BOOST_INCLUDE" \
    -I"$PWD/source/include" -I"$PWD/source/example" -O3 -DNDEBUG \
    controls/navigation.cpp -o "$out/navigation"
"$out/navigation"
stat -c %s "$out/navigation"
size "$out/navigation"
"$out/navigation" --measure > "$out/navigation.csv"
wc -l "$out/navigation.csv"
```

The local run used a shared Intel Xeon Platinum 8573C host with a four-CPU
quota, Debian 13 x86-64, Linux 6.18.64, glibc 2.41, native GCC 14.2.0,
libstdc++, exceptions enabled, Boost 1.93.0 and WebCPP.Hash
`020541374a5d4e434c80e26a64277cc207949837`. Compiler and linker wall time
for this complete client was 17.625 s, with 8.198 s of user time and
0.601 s of system time. The unstripped executable was 108,976 bytes.
GNU size reported 87,197 text bytes, 1,904 data bytes and 576 BSS bytes.
The client includes its input generator, checks, clocks and reporting.
This build gives no isolated measurement of header parsing or library code size.

The no-argument run checks two input phases per case and exits on any error.
The timed run performs two warmups, then 21 samples in fixed method order.
Each sample uses a steady clock around one complete batch, including checks
inside the operation. Inputs, expected values, vector construction and
preparation between batches are outside the timer. The client checks ordinary
scalar and array C++ allocation counts across every timed region, including
the clock reads. A positive allocation control runs before any cases.
A nonzero increase fails the run. In a successful run both the call count
and peak bytes from these new allocations are therefore zero. This check
does not observe aligned allocation, C allocator calls, host RSS or stack
bytes. Scratch and table sizes count required array elements only. Caller
inputs, handle objects, oracle tables, vector capacity slack and allocator
metadata are separate.

## Workloads and comparability

The sweep uses 0, 1, 2, 3, 7, 8, 9, 31, 32, 33, 255, 256, 257, 1,000,
1,023, 1,024, 1,025, 4,095, 4,096, 4,097, 10,000 and 100,000. All input
rules are deterministic. For zero, the client checks shape rejection and
measures only the empty trie. At positive size N the perfect geometry has
W leaves, with W the smallest power of two at least N.

* The cursor enumerates 2W−1 vertices depth first, left before right, with
  a budget of 4,096 callbacks per step. A separate recursive bisection of
  the in-order interval builds expected entry and exit checksums and two
  child indices per node. Arithmetic geometry and prebuilt adjacency use
  the same external cursor stack. The pending variant uses adjacency and
  returns one missing-node response per edge. It acknowledges the exact
  suspended parent, ordinal and version immediately before retry. No
  network or storage latency is simulated. The chain uses N vertices,
  capped at 1,024 because the cursor scans the active stack for cycles on
  each descent. A chain and a balanced tree of the same N have different
  vertex counts.
* Each path operation consumes all direct path and copath pairs for one
  real leaf. The batch covers all N real leaves. Both variants check the
  sequence of parent and sibling indices against an independently built
  upward table. The copy variant materializes one path in a reusable buffer
  before reading it. The CSV counts two reported positions and one ascent
  per step, including repeated positions across different paths.
* Patricia keys have a shared 224-bit zero prefix and a 32-bit big-endian
  suffix `i * 2654435761` modulo 2³², starting at zero. The payload is
  `i + 1`. All N keys are distinct. Insert starts on cleared slots,
  successful lookup checks both pointer identity and value, and erase
  starts on a rebuilt index. Clearing and relinking for setup are excluded.
  Each 64-byte external slot stores a fixed prefix, two links and a payload
  pointer. The N keys and N caller records occupy separate arrays. The
  CSV leaves vertices and edges at zero because slot visits were uncounted.
* The hash input has N precomputed 32-byte commitments followed by zero
  commitments to width W. The low eight bytes hold the one-based ordinal
  in little-endian order. The final byte of leaf `N/2` alternates between
  zero and one. An independent row-wise implementation checks the complete
  32-byte root for each phase with the same SHA-256 backend, Boost.Hash2.
  The CSV keeps the low eight bytes as a compact checksum. All internal
  combinations hash exactly 64 bytes, left child first.
* A dense rebuild rewrites all W leaf slots, including padding, into an
  already bound in-order table, then calls `recompute_dirty`. The point
  update assigns one leaf and refreshes its ancestors. Both publish the
  result. The complete generic fold returns a root and counts emissions.
  The pruned fold stops at unchanged siblings, reading internal commitments
  from a previously populated dense view. The same target changes every
  time so all off-path cache entries remain valid. The fold leaves this
  cache unchanged. It computes a candidate root without publishing the path.
  Each method checks the expected number of hashes, W−1 for a complete
  reduction and log₂(W) for a point change. Vertex and edge counts describe
  the reduction work and exclude leaf assignment.

The median is sample 11 after sorting, and nearest-rank p95 is sample 20.
The CSV retains minimum, maximum and all samples in original order.
Nanoseconds per operation divide median time by the operations in the
batch. Empty batches have a blank per-operation field. Throughputs use
median elapsed time. The depth field counts active levels for cursor,
dense refresh and fold. Other methods use zero for that field. CSV
checksums represent ordered events, paired path positions, trie occupancy,
lookup values or a root prefix as appropriate.

## Observations

Both runs returned zero. All 270 measurement rows had exactly 21 samples
and matching minimum, median, p95 and maximum when independently sorted.
The file contains 271 lines including the header. Each size had matching
checksums within the three balanced walks, the two path workloads and
the four commitment calculations. The default run covered 22 trie sizes
and 21 positive geometry sizes.

At N = 100,000 the enclosing perfect tree has 131,072 leaves and 262,143
vertices. The following times are in nanoseconds per batch.

| Method | Median | p95 | Table bytes | Scratch bytes |
|---|---:|---:|---:|---:|
| `walk_implicit` | 7,738,790 | 24,359,860 | 0 | 576 |
| `walk_adjacency` | 7,856,880 | 23,662,785 | 4,194,288 | 576 |
| `walk_pending` | 13,341,267 | 34,002,262 | 4,194,288 | 576 |
| `path_view` | 5,437,270 | 6,203,885 | 0 | 0 |
| `path_copy` | 6,879,319 | 23,502,128 | 0 | 272 |
| `radix_insert` | 69,556,098 | 122,047,766 | 12,799,936 | 0 |
| `radix_find` | 79,751,767 | 100,506,232 | 12,799,936 | 0 |
| `radix_erase` | 104,659,981 | 204,687,111 | 12,799,936 | 0 |
| `dense_rebuild` | 187,294,320 | 333,262,644 | 8,912,862 | 0 |
| `dense_point` | 17,957 | 18,823 | 8,912,862 | 0 |
| `fold_complete` | 203,992,412 | 331,698,320 | 0 | 1,728 |
| `fold_pruned` | 19,072 | 19,914 | 8,912,862 | 1,728 |

The implicit cursor and explicit adjacency walked 33.87 and 33.36 million
vertices per second respectively. The memory difference is exactly 16
bytes per vertex. Servicing 262,142 immediate suspensions brought median
throughput to 19.65 million vertices per second. A 1,024-vertex chain
required 32,768 external stack bytes, with median 385,800 ns and p95
489,506 ns. The much deeper active path matters to cycle checking.

At the largest size, reading the path view cost 54.37 ns per real leaf
and copying then reading cost 68.79 ns. Successful Patricia lookup took
797.52 ns per key, including the pointer check and checksum. The long
shared prefix consumes no extra split records. Each key comparison can
still involve all 256 significant bits.

The strongest result is the verified work count. Reusing off-path
commitments cut the number of parent hashes from 131,071 to 17. The
complete generic fold needed 18 scratch frames of 96 bytes each. The
dense table spent 34 bytes per node, including its 32-byte commitment,
and retained the result. Complete dense and fold workloads fed 44.79 and
41.12 million bytes per second respectively to SHA-256. These rates count
the two digest fields of every hashed pair.

The host also ran compiler jobs. The complete timed invocation took
24.986 seconds elapsed and 17.555 seconds user time. Long tails and fixed
method order limit performance inferences. Short samples include timer
and branch costs. The data do not establish a general speed ranking or
equivalence to a C implementation. This control covers one native
toolchain and backend. It leaves graph, owning-container and WebAssembly
timing to separate experiments.
