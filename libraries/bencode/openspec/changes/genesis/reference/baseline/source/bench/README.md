# Comparing Bencode readers

A torrent client may want just the original bytes of one field. An editor
needs an independent, mutable tree. We timed those two operations separately
with the same four inputs. The view comparison starts with a buffer and
ends with an index. The DOM comparison starts with that buffer and ends
with an owning document. Both timings include destroying the result.
Neither includes field lookup or serialization.

The tables show the median time per document in microseconds and the
corresponding documents per second. Peak bytes and allocation calls come
from a separate executable. Peak means the largest sum of live byte requests
through global C++ allocation functions. Input, setup, stack, direct C
allocations and allocator overhead are excluded. Keep the source alive for
views. A DOM can release it.

## Views with a dynamically allocated index

Compare WebCPP `views::parse_view`, libtorrent `bdecode` and fbdtemme
`decode_view`. All construct a navigable index. A length prefix lets
the parser skip an entire binary payload.

<!-- begin views -->
| Input | Library | Time (µs) | Docs/s | Peak (B) | Calls |
| --- | --- | ---: | ---: | ---: | ---: |
| Ping (56 B) | WebCPP | 0.234 | 4,273,140 | 192 | 1 |
| Ping (56 B) | libtorrent | 0.196 | 5,102,130 | 192 | 5 |
| Ping (56 B) | fbdtemme | 0.189 | 5,304,290 | 952 | 7 |
| Metadata (262,219 B) | WebCPP | 0.276 | 3,619,910 | 192 | 1 |
| Metadata (262,219 B) | libtorrent | 0.234 | 4,268,940 | 192 | 5 |
| Metadata (262,219 B) | fbdtemme | 0.197 | 5,069,710 | 952 | 7 |
| 48 arrays (99 B) | WebCPP | 0.993 | 1,007,370 | 1,152 | 3 |
| 48 arrays (99 B) | libtorrent | 0.538 | 1,859,380 | 1,536 | 8 |
| 48 arrays (99 B) | fbdtemme | 0.879 | 1,137,980 | 3,640 | 11 |
| 256 keys (5,378 B) | WebCPP | 9.046 | 110,548 | 18,432 | 7 |
| 256 keys (5,378 B) | libtorrent | 6.295 | 158,853 | 12,288 | 11 |
| 256 keys (5,378 B) | fbdtemme | 4.614 | 216,738 | 25,144 | 13 |
<!-- end views -->

## Owning documents

Compare WebCPP `parse`, libtorrent `bdecode` followed by `entry` construction
and fbdtemme `decode_value`. The libtorrent time includes its intermediate
index. Validation policies differ, including how readers treat key order.

<!-- begin dom -->
| Input | Library | Time (µs) | Docs/s | Peak (B) | Calls |
| --- | --- | ---: | ---: | ---: | ---: |
| Ping (56 B) | WebCPP | 0.922 | 1,084,720 | 736 | 7 |
| Ping (56 B) | libtorrent | 0.508 | 1,966,590 | 639 | 11 |
| Ping (56 B) | fbdtemme | 0.570 | 1,753,180 | 2,341 | 12 |
| Metadata (262,219 B) | WebCPP | 7.481 | 133,668 | 262,814 | 8 |
| Metadata (262,219 B) | libtorrent | 7.117 | 140,514 | 262,749 | 11 |
| Metadata (262,219 B) | fbdtemme | 7.115 | 140,558 | 264,461 | 12 |
| 48 arrays (99 B) | WebCPP | 5.118 | 195,402 | 10,192 | 58 |
| 48 arrays (99 B) | libtorrent | 2.409 | 415,153 | 2,944 | 56 |
| 48 arrays (99 B) | fbdtemme | 2.362 | 423,348 | 4,544 | 60 |
| 256 keys (5,378 B) | WebCPP | 36.011 | 27,770 | 37,872 | 15 |
| 256 keys (5,378 B) | libtorrent | 41.268 | 24,232 | 32,768 | 267 |
| 256 keys (5,378 B) | fbdtemme | 37.021 | 27,012 | 32,440 | 262 |
<!-- end dom -->

## WebCPP with preallocated records

An earlier untimed parse determined the number of records for each input.
The workspace is reserved before the timer starts. Its size is the record
count multiplied by 40 bytes on this ABI. The default parser's local
64-frame workspace and the original input also need storage.

<!-- begin fixed -->
| Input | Records | Workspace (B) | Time (µs) | Peak (B) | Calls |
| --- | ---: | ---: | ---: | ---: | ---: |
| Ping (56 B) | 11 | 440 | 0.184 | 0 | 0 |
| Metadata (262,219 B) | 11 | 440 | 0.222 | 0 | 0 |
| 48 arrays (99 B) | 49 | 1,960 | 0.849 | 0 | 0 |
| 256 keys (5,378 B) | 513 | 20,520 | 7.825 | 0 | 0 |
<!-- end fixed -->

## Building a document from fragments

Each row starts with a new WebCPP `stream_parser` and the same 262,219-byte
metadata input. The loop supplies fragments of the specified size, then a
possible shorter fragment. It checks consumption, calls `finish`, releases
the DOM and destroys it. The write count excludes `finish`. Before timing,
the harness serializes each result and verifies the original bytes.

<!-- begin chunks -->
| Fragment (B) | Writes | Time (µs) | p95 (µs) | Peak (B) | Calls |
| --- | ---: | ---: | ---: | ---: | ---: |
| 16 | 16,389 | 328.059 | 479.955 | 262,833 | 8 |
| 64 | 4,098 | 83.474 | 177.429 | 262,814 | 8 |
| 256 | 1,025 | 28.230 | 102.609 | 262,814 | 8 |
| 1,024 | 257 | 12.486 | 32.908 | 262,814 | 8 |
| 4,096 | 65 | 9.136 | 21.060 | 262,814 | 8 |
| 16,384 | 17 | 7.832 | 14.674 | 262,814 | 8 |
| 65,536 | 5 | 7.697 | 29.504 | 262,814 | 8 |
<!-- end chunks -->

The large string now grows in its final byte string object. A fragment
inside the payload can be copied without returning to the token dispatch
loop. Each write still has a cost. At the smallest fragment size, allocator
growth may request a slightly different capacity. These runs come from
a separate executable, so its 64-byte median can differ from the main run.

## Selecting a single field

Both methods validate the entire document and return the same original
bytes. Index + lookup measures `views::parse_view` followed by `at` and
`encoded_bytes`. Find field calls `views::find_view` and `encoded_bytes`.
The keys are `a` for the ping, `info` for metadata and `common__1255`
for the last dictionary entry. The nested arrays have no root key.

<!-- begin select -->
| Input | Reader | Time (µs) | p95 (µs) | Peak (B) | Calls |
| --- | --- | ---: | ---: | ---: | ---: |
| Ping | Index + lookup | 0.252 | 0.654 | 192 | 1 |
| Ping | Find field | 0.141 | 0.366 | 0 | 0 |
| Metadata | Index + lookup | 0.290 | 0.311 | 192 | 1 |
| Metadata | Find field | 0.180 | 0.199 | 0 | 0 |
| 256 keys | Index + lookup | 10.512 | 29.444 | 18,432 | 7 |
| 256 keys | Find field | 7.830 | 17.457 | 0 | 0 |
<!-- end select -->

The field-only reader uses parser frames without a token table. Multiple
lookups would repeat validation. For repeated access, build an index once
and keep it alive with the input.

## Reading the results

The metadata field accounts for 262,140 of the 262,219 bytes. An indexed
read leaves the field in the source. The strict reader uses 12 bytes per
record here. The initial allocation held 16 records for 192 bytes. With
256 short keys the dynamic index peaked at 18,432 bytes and the DOM at
37,872 bytes.

See the [before and after measurements](OPTIMIZATION.md) for all four
read paths, including the incremental DOM. The monolithic and incremental
builders now store each byte string in its final owner.

[WebTorrent in Node.js](WEBTORRENT.md) reports a separate measurement
of owning decode time and retained JavaScript memory for the same bytes.
It has no equivalent view parser. Boost.JSON is a design reference and
cannot read Bencode. The [WASI run](../../measurements/wasi/README.md)
measures WebCPP separately.

The Linux VM is shared. The native run used logical CPU 4. Other jobs
could use that CPU and memory system. Treat these results as observations
for the tested inputs and host.

## Reproduce

From the reference source directory, set `BOOST_INCLUDE` to the directory
containing Boost 1.93.0's `boost/` and `CONFIG_INCLUDE` to the include directory
of [webcpp::config](https://github.com/webcpporg/config/tree/9fb4210bdd9099d0f825732daf9b34afa9f5e6e8).
Use absolute paths. The script uses GCC, Bash, Python 3.10+ and Linux.
New runs use C++23 for every driver. The recorded WebCPP sample used
Boost 1.92.0 and GCC 14.2.0 with `-std=c++20 -O2 -DNDEBUG -ffunction-sections`,
`-fdata-sections` and `-Wl,--gc-sections`. The allocation builds add
`-DCOUNT_HEAP` and link the allocation hooks. Choose an available logical CPU.

```sh
export CONFIG_INCLUDE=/absolute/path/to/webcpp/libs/config/include
export BOOST_INCLUDE=/absolute/path/to/boost_1_93_0
bash bench/build.sh "$PWD/bench-bin"
taskset -c 4 python3 bench/run.py "$PWD/bench-bin" "$PWD/results"
```

For the comparison, set `REFS` to the absolute directory of the source
checkouts created by the bundled [research driver](../../research/probes/run.sh),
set `WORKLOADS=1` for the build and append `--peers --workloads --rounds 9`
to the Python command. The additional harness is run separately after
the three-library rotation. It uses the same warmups and batch counts,
checks reported key intervals and verifies byte-identical streamed trees.
See the [workload aggregates](../../measurements/workloads/native.csv) and
[all workload rounds](../../measurements/workloads/rounds.csv).
`build.sh` checks the repository commits and specifies all compile flags.
No peer source enters the WebCPP target. The reference readers and their
validation policies differ. Only valid inputs in their common domain are timed.

- [libtorrent 2.1.3](https://github.com/arvidn/libtorrent/tree/87b77c039e98200e0e7625ddc5bdc55b44c7f2c1)
  uses the three upstream sources listed in the script. The recorded run used
  Boost 1.83. New builds share `BOOST_INCLUDE` with WebCPP. `lt_index` calls `bdecode`, `lt_index_to_dom` adds
  owning `entry` construction, and `lt_write` writes to a string.
- [fbdtemme/bencode 1.0.1](https://github.com/fbdtemme/bencode/tree/8dea2346b88ae7f64bdb8a5b22fb6d83487d1e67)
  uses the pinned fmt, gsl-lite and expected-lite headers plus the release's
  SWAR integer and serial length decoder. The [probe setup](../../research/probes/README.md)
  explains the explicit expected-lite selection under C++23. `temme_index`, `temme_dom` and
  `temme_write` use `decode_view`, `decode_value` and `encode`.
- WebCPP compares owning parsing, dynamic and preallocated indexes, event
  counting, streaming DOM construction with 64-byte input chunks, complete
  serialization, fixed output and 64-byte incremental output. The two fixed
  destinations and token workspace are allocated outside the measured call.
  Input and previously parsed data used by writers also stay outside timing.

## Interpret the data

`cases.hpp` generates a 56-byte ping, a metadata-shaped dictionary with
262140 opaque payload bytes, 48 nested arrays and a dictionary of 256
common-prefix keys. These are serialization fixtures without application
validity claims. Each implementation verifies byte-identical owning output.
The compiler barrier preserves computed results. An index or event consumer
can skip a whole string payload, so logical bytes per second can exceed the
bandwidth for physically copying the same bytes.

In the main comparison the [nine rounds](../../measurements/rounds.csv) rotate which library runs
first. Within each round, four warmup calls precede 31 timed batches per
operation. The batch column gives calls per batch. The 16th and 30th
sorted batch means are the median and nearest-rank p95, in nanoseconds
per call. Operations and logical bytes per second use that round's median.
No loop overhead is subtracted. The [aggregate](../../measurements/native.csv)
takes the median across rounds independently for each timing and rate.
Its p95 column is the median of nine p95 values. All nine allocation
measurements must agree. An [earlier run](../../measurements/initial/native.csv)
under [different load](../../measurements/initial/machine.txt) used the
initial WebCPP build, before either optimization round. Its values are excluded from the nine-round
comparison.

A separate binary with the same compiler flags plus `COUNT_HEAP` and
`heap.cpp` records one warmed operation with standard global C++ allocation
and deallocation hooks, including aligned forms. The run checks that tracked
bytes return to zero. The peak column counts simultaneously live requested
bytes. It excludes allocator bookkeeping, alignment padding, direct C
allocations, stacks and setup storage. A zero describes the observed hooks
only. [Object sizes](../../measurements/sizes.csv) include inline buffers.
[Executable sizes](../../measurements/machine.txt) are unstripped file lengths
of the timing harnesses. They depend on the selected operations and linkage.
The machine record also gives the affinity mask and SHA-256 of each binary.

[Process trials](../../measurements/process.csv) measure Python launching a
fresh WebCPP process through completion of one ping parse and process exit.
This includes loader and scheduling costs. OS caches were left warm.
The [WASI results](../../measurements/wasi/README.md) use the same fixtures
for a separate Wasmtime study. Engine startup, instantiation and execution
are included in its process timings. Isolating them requires further study.

Fresh process time had a median of 2.56 ms and a p95 of 3.25 ms.
For the 56-byte ping, complete serialization took 0.559 µs in WebCPP,
0.166 µs in libtorrent and 0.175 µs in fbdtemme. The preallocated index,
event receiver, fixed output and incremental writer issued no observed
global C++ allocation requests on the four inputs.

From the source directory, run `python3 bench/tables.py --check` to compare
the guide and Markdown tables with the stored CSV files. After replacing
the measurements, run it without `--check` to update the tables and review
the accompanying observations.
