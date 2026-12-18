# WebTorrent in Node.js

The [WebTorrent bencode 4.0.1 decoder](https://github.com/webtorrent/node-bencode/blob/41336c98902a1ac2646373f8906c7559648c1969/lib/decode.js)
accepts a Node `Buffer` and returns a JavaScript tree. It has no indexed
view API. The harness checks full consumption and byte-identical re-encoding
of all four C++ fixtures. For the ping ID and the 262,140-byte metadata
payload it also overwrites the input and the decoder's internal copy in
turn. The decoded `Uint8Array` values remain unchanged. This is an owning
parse for these cases. The tree uses text keys and JavaScript numbers, so
the result does not establish general equivalence for binary keys or large
integers.

## Owning decode on Node 24.22.3

<!-- begin node -->
| Input | Bytes | Median (µs) | p95 (µs) | Retained B/tree |
| --- | ---: | ---: | ---: | ---: |
| KRPC ping | 56 | 3.449 | 6.191 | 1,024.1 |
| Metadata | 262,219 | 93.086 | 918.966 | 262,692.0 |
| 48 nested arrays | 99 | 1.290 | 5.372 | 8,832.0 |
| 256 keys | 5,378 | 157.980 | 258.971 | 12,376.0 |
<!-- end node -->

Retained memory estimates the footprint of a live result after collection.
The C++ tables measure peak allocation requests during the operation.

## Reproduce

Use Node 24.22.3 (V8 13.6.233.17-node.63) with `bencode` 4.0.1 and
`uint8-util` 2.3.3 from the [locked probe packages](../../research/probes/package-lock.json).
Run these commands from the reference source directory on Linux. Select an
available logical CPU. The recorded run used CPU 2 on a shared x86-64 VM
with an Intel Xeon Platinum 8573C.

```sh
work=$(mktemp -d)
cp ../research/probes/package*.json bench/webtorrent.mjs "$work/"
g++ -std=c++23 bench/export_cases.cpp -o "$work/export_cases"
cd "$work"
npm ci --ignore-scripts --no-audit --no-fund
./export_cases > cases.bin
sha256sum cases.bin
taskset -c 2 node webtorrent.mjs timing < cases.bin > webtorrent-timing.csv
taskset -c 2 node --expose-gc webtorrent.mjs retention < cases.bin > webtorrent-retention.csv
```

The fixture stream's SHA-256 in this run was
`49f73e08702ac5824f60c1425c11d3b089ddcc672a46bb504ea82e238646df32`.
[The exporter](export_cases.cpp) uses [the same generator](cases.hpp) as
the native executables, including the number of decodes in each batch.

## Interpretation

[Timings](../../measurements/webtorrent-timing.csv) measure 31 batches
after 40 warmup batches per fixture. The reported median and nearest-rank
p95 are the 16th and 30th sorted batch means in nanoseconds per decode.
Only the latest output is retained. JIT compilation and automatic garbage
collection can affect elapsed time. The runtime can defer reclamation
beyond a sample. The checks and encoding are outside the timed loops.

[Retained bytes](../../measurements/webtorrent-retention.csv) come from a
separate process. A preallocated array holds many decoded roots. We request
two full collections before and after populating it and sample
`process.memoryUsage()` each time. Per-root retention is the change in
`heapUsed` plus the change in `arrayBuffers`, divided by the root count.
The table uses the middle trial by total retention across five trials.
The CSV gives the components of that trial and the range of the totals.
The input and the decoder's most recent working copy already exist at
baseline. They contribute no per-root charge. The estimate excludes
temporary copies and runtime startup. Background allocation and collection
can affect both readings. Comparing these values directly to the C++ peak
of simultaneously live allocation requests would mix two different metrics.
