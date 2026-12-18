# Where the reader spends CPU time

Each row compares the same input and operation before and after the second
round of reader changes. **The shares describe how each loop spent its own
CPU samples.** Each loop stops at 3,000 samples, so a smaller share alone
cannot establish an absolute speedup. An unchanged step may take a larger
share when another step becomes cheaper.

| Input | Operation | Reader | Index or DOM builder | libc | Other |
|---|---|---:|---:|---:|---:|
| metadata | view | 60.4% → 60.8% | 24.0% → 25.1% | 6.4% → 9.1% | 9.2% → 5.0% |
| metadata | fixed_view | 64.9% → 69.8% | 22.8% → 21.8% | 5.0% → 6.2% | 7.4% → 2.2% |
| metadata | stream64 | 43.0% → 31.5% | 12.5% → 14.2% | 27.1% → 15.7% | 17.5% → 38.6% |
| keys256 | view | 60.9% → 61.6% | 24.7% → 21.1% | 11.6% → 14.3% | 2.8% → 3.0% |
| keys256 | fixed_view | 68.5% → 67.3% | 20.3% → 18.0% | 8.4% → 12.4% | 2.8% → 2.3% |
| keys256 | stream64 | 41.7% → 39.9% | 9.2% → 10.3% | 9.4% → 11.2% | 39.7% → 38.5% |

The arrows run from baseline to revised. Reader covers `detail/reader.hpp`.
Builder covers the `views/` headers for indexed reads and
`detail/build_value.hpp` for the streamed DOM. The libc column contains
samples in the C runtime. Other includes container operations, scalar
storage, additional library headers, the harness and unresolved locations.
Per-row totals can differ slightly from 100% due to rounding.
See [group totals](summary.csv) and [file-level attribution](files.csv).

## How to read the changes

On the streamed metadata input, libc accounted for 812 samples before
and 472 afterward. Previously, the builder accumulated fragments in a
scratch vector and copied a complete byte string into the document.
The revised code appends to one unpublished owning scalar and moves it
into the document. The reserve request can look ahead by at most 256 KiB
beyond bytes received. The observed shift is consistent with less copying.
The sampling method cannot distinguish the callers of a shared C routine.

The larger Other share for streamed metadata has a concrete source.
The `byte_string.hpp` header accounts for 688 revised samples, up from
two. It now handles fragment appends. The earlier scratch vector was
handled separately. Treat this redistribution as a reason to inspect the
append path if stream latency matters.

In all four revised view loops, the shared reader still accounts for
roughly 61% to 70% of the samples. The revised index path opens and closes
slots directly and recognizes common short length prefixes without the
general length loop. On 256 keys the index builder's share fell by 3.6
percentage points with a dynamic table and 2.3 with a caller table. Follow
up with a timing experiment before changing the record layout again.

For the streamed dictionary, Boost.Container string operations remain
prominent. The compiler attributed 548 samples before and 572 afterward
to `string.hpp`. The document contains only short keys and integer values.
A separate test varying key length would help distinguish the cost of
moving inline keys from the cost of parsing integers.

## How the profile was collected

The same [probe](profile.cpp) exercised two canonical inputs from
`bench/cases.hpp`. The metadata dictionary occupies 262,219 bytes, including
a 262,140-byte binary string. The 5,378-byte dictionary has 256 ordered
twelve-byte keys with a shared prefix and four-digit integer values.

- `view` constructs a new index over a stable span with `views::parse_view`.
- `fixed_view` passes a reusable table sized by an earlier, unsampled read.
- `stream64` constructs an owning `stream_parser`, feeds 64-byte fragments
  and the remaining tail, calls `finish()` and transfers the root via
  `release()`. Each loop includes destruction of the result.

The Linux x86-64 VM used an Intel Xeon Platinum 8573C, glibc 2.41, GCC 14.2,
Boost 1.92.0 and WebCPP Config. Both builds used C++20 with `-O2 -DNDEBUG -g`
and a non-PIE executable. The baseline ran on logical CPU 1 and the revised
code on logical CPU 0. These were separate runs on a shared machine. Both
used a single thread. The [source digests](sources.csv) identify the two
trees and the common fixture generator.

Each loop warmed up four calls. The kernel then delivered 3,000 `SIGPROF`
samples per loop. The probe requested a 997 µs interval with `ITIMER_PROF`.
Timer resolution and delays affect the actual interval. The six loops on
each revision supplied 36,000 samples in total. Hardware counters were
unavailable. The percentages count sampled instruction locations. They do
not estimate cycle counts, retired instructions, call counts or memory.

The [symbolizer](summarize.py) uses `addr2line` and inline information.
Each sample goes to the innermost Bencode source location it can identify.
Remaining samples use the innermost file, shared library name or an unknown
marker. A library sample cannot identify its caller. Optimizations and
inlining can change attribution between files even if the same work occurs.
Treat small shifts cautiously. Use the separate repeated timing and memory
measurements to evaluate speed and space per document.

## Repeat the measurement

The runner now uses C++23 and Boost 1.93.0 for both reconstructed trees.

Use Linux x86-64 with Git, Bash, GCC, glibc, binutils, util-linux and
Python 3.10 or later. Run from this directory. Set the include roots
and choose an available logical CPU. Keep it fixed across both builds.
The [same reconstruction](../../source/bench/OPTIMIZATION.md) as the
timing study supplies and checks both header sets and the shared fixtures.
Its `--source` option also works here for an exported archive.

```sh
set -e
export CPU=0
export CONFIG_INCLUDE=/path/to/webcpp/libs/config/include
export BOOST_INCLUDE=/path/to/boost_1_93_0
out=$(mktemp -d)
python3 ../previous/reconstruct.py "$out/readers"
for version in before after; do
    SRC="$out/readers/$version" bash run.sh "$out/$version"
done
python3 compare.py "$out/before" "$out/after" "$out/combined"
```

A single revision needs only one invocation of [run.sh](run.sh). Each
invocation produces a local profiling executable plus `raw.csv` for sampled
addresses, `sites.csv` for source lines and `summary.csv` for file totals.
Keep each executable with its own raw samples for later symbolization.
[compare.py](compare.py) verifies the sample counts and generates both
combined CSV tables. Percentage-point differences use unrounded shares.
