# Reproduce the Bencode view comparison

The [recorded measurements](../summary.csv) compare borrowed indexes on ten
inputs. For a strict comparison with no estimate, use `automatic` and
`lt_matched`. For an application using the public libtorrent API, compare
`automatic` and `lt_strict`. Compare `base` and `automatic` to isolate the
effect of the WebCPP changes. The separate [native suite](../../native/tables.md)
times plain `bdecode` on valid inputs with different validation policies.

## Reproduce a run

Run from this directory in a proposals checkout containing the baseline
commit. [run.sh](run.sh) extracts the original headers from
`e40d2224e9a7139fb2e6fba7342773e46b71f9e7` with `git archive` into scratch
storage. It reads the new headers from [reference/source](../../../source/).
The optimized snapshot is `dc10f001a2edeeee56a06a0b40839debbe6c2db7`.
The script leaves both checkouts intact and records source digests for the
actual build, including any local edits.

The [recorded system](../environment.txt) used Linux x86-64, GCC 14.2,
Clang 19.1 with libstdc++, Boost 1.93.0 and Valgrind 3.24. The study also
uses Bash, GNU tools, Git, Python 3.10+, taskset, WebCPP Config and the
Callgrind client headers. Use a clean
[libtorrent 2.1.3 checkout](https://github.com/arvidn/libtorrent/tree/87b77c039e98200e0e7625ddc5bdc55b44c7f2c1)
with its test fixtures. The peer and the instrumentation are optional study
dependencies. Building WebCPP Bencode requires neither.

Set absolute paths and choose an allowed logical CPU on an otherwise idle host.
Use two fresh output paths per invocation.

```sh
export X=/path/to/webcpp B=/path/to/boost_1_93_0 LT=/path/to/libtorrent
export C=/usr/bin/clang++-19 CPU=2 JOBS=4
out=$(mktemp -d)
S="$out/build" D="$out/results" bash run.sh
```

For a check without timing, use `bash run.sh --check` with the same variables
and fresh paths. This compiles GCC at `-O2` and runs the policy, trace, heap,
boundary and differential checks. A full run adds GCC `-O3`, Clang `-O2` and
Clang `-O3`. For a local Valgrind installation set `VG_INCLUDE` to the directory
containing `valgrind/callgrind.h`, `VALGRIND` to the executable and
`VALGRIND_LIB` to its runtime directory.

The full run writes per-build observations, checks, environment and paired
changes to `$D/data`. [report.py](report.py) computes the summary from the
individual runs. [measurements.py](../measurements.py) collects the raw
observations in `$D/compact` and rebuilds the same summary independently.
To verify the checked-in summary and manual using only Python, run
`python3 -B ../measurements.py check`.

## Profiles and shared work

Each strict profile accepts one full frame up to 524,288 bytes, 64 levels
and 20 decimal digits excluding the sign. It checks integer spelling,
minimal lengths, strictly increasing raw keys, duplicates and trailing bytes.
The digit ceiling belongs to this comparison. Traversal reads integer
spellings without converting them to machine integers.

| Profile | Implementation |
|---|---|
| `base` | Original WebCPP with automatic growth |
| `automatic` | Current WebCPP with automatic growth |
| `hint` | Current WebCPP with an application estimate of 8,192 records |
| `natural` | Automatic growth with the forced inlining of `begin_value` removed in a scratch copy |
| `lt_matched` | Experimental libtorrent control with the negative-zero rule integrated into a copy of the soft check |
| `lt_strict` | Public libtorrent soft check plus a scan for `i-0` and verification of actual integer tokens on a match |
| `lt_soft` | Original libtorrent soft check, excluded from strict comparisons because it accepts some negative-zero spellings |

[matched.py](matched.py) adds a method to scratch copies of the pinned
libtorrent header and implementation. It preserves the original decoder,
soft check and data members. The integrated check avoids a separate search
through opaque payloads. The [upstream license](https://github.com/arvidn/libtorrent/blob/87b77c039e98200e0e7625ddc5bdc55b44c7f2c1/LICENSE)
applies to those copies. The estimate in `hint` assumes prior knowledge of
the document shape. A large payload alone may take only one record.

[cases.hpp](cases.hpp) constructs seven synthetic inputs and reads three
torrent fixtures before measurement. [verify_api.hpp](verify_api.hpp) checks
the full preorder trace for every profile, including keys. Each visit
consumes the kind, start, exclusive end, payload offset, payload length and
immediate child count. Payload contents remain borrowed. [cross.cpp](cross.cpp)
compares bounded acceptance and traces across libraries. [verify.cpp](verify.cpp)
also checks WebCPP error codes, positions, stages and consumption under
different limits. The suites overlap.

## Reading the numbers

- **Build** creates and releases a fresh index. **Walk** starts with an
  existing index and a fresh root handle. **Total** independently measures
  construction, a complete traversal and release.
- [config.sh](config.sh) and [build-peer.sh](build-peer.sh) compile the
  WebCPP variants separately and the peer policies together, using the same
  optimization level, C++23, debug symbols, disabled assertions and section
  garbage collection.
  The binaries use no LTO. [native.sh](native.sh) runs them serially on the
  selected CPU. Each of five seeds uses three warm-up blocks followed by
  31 randomized blocks per input and phase. The median and nearest-rank p95
  are the 78th and 148th sorted batch averages. Paired changes compare
  profiles within each block. Small differences can reflect system noise.
- [counts.py](counts.py) verifies all 720 Callgrind regions per build against
  their dump and process totals. It subtracts a matching empty call for each
  batch of four, five and six operations, then takes the median per operation.
  Ir counts instrumented guest instructions. Valgrind can affect library
  dispatch and allocator behavior. The [hardware probe](../pmu.txt) records
  counter availability separately.
- A separate executable links the [heap probe](../../../source/bench/heap.cpp).
  Peak counts simultaneously live requested heap bytes during the operation.
  Retained bytes include spare index capacity before release. Walk reports
  only additional allocations for the visit. The input, stack, handle,
  allocator overhead and process RSS are excluded. Handle sizes have their
  own column.
