# Views and incremental parsing

This comparison starts with the previous WebCPP build, which already
copied complete byte strings directly from a stable input and used a
20-byte dynamic index. The revised build changes the index, the shared
reader and the way the DOM consumes fragments. Both versions use the
same fixtures, compiler options and target CPU.

## Before and after

Times are median microseconds per document. A view builds a dynamic
index. A fixed view uses a reusable caller table. The DOM reads one
contiguous buffer. Stream 64 B feeds a new parser fragments of at most
64 bytes, finishes the document and transfers the owning result. Each
measurement includes destruction. Peak bytes count simultaneously live
C++ allocation requests, excluding the source, stack, earlier reservations
and allocator overhead.

<!-- begin changes -->
| Input | Reader | Before (µs) | After (µs) | Peak before (B) | Peak after (B) | Calls before | Calls after |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Ping | DOM | 1.051 | 0.940 | 736 | 736 | 7 | 7 |
| Metadata | DOM | 7.713 | 7.479 | 262,814 | 262,814 | 8 | 8 |
| 48 arrays | DOM | 5.441 | 6.201 | 10,192 | 10,192 | 58 | 58 |
| 256 keys | DOM | 40.594 | 35.366 | 37,872 | 37,872 | 15 | 15 |
| Ping | View | 0.363 | 0.237 | 320 | 192 | 1 | 1 |
| Metadata | View | 0.400 | 0.272 | 320 | 192 | 1 | 1 |
| 48 arrays | View | 1.251 | 0.996 | 1,920 | 1,152 | 3 | 3 |
| 256 keys | View | 14.300 | 9.219 | 30,720 | 18,432 | 7 | 7 |
| Ping | Fixed view | 0.315 | 0.182 | 0 | 0 | 0 | 0 |
| Metadata | Fixed view | 0.359 | 0.218 | 0 | 0 | 0 | 0 |
| 48 arrays | Fixed view | 1.063 | 0.844 | 0 | 0 | 0 | 0 |
| 256 keys | Fixed view | 13.914 | 7.890 | 0 | 0 | 0 | 0 |
| Ping | Stream 64 B | 1.165 | 1.021 | 756 | 736 | 8 | 7 |
| Metadata | Stream 64 B | 331.867 | 81.575 | 601,132 | 262,814 | 28 | 8 |
| 48 arrays | Stream 64 B | 5.323 | 5.313 | 10,192 | 10,192 | 59 | 58 |
| 256 keys | Stream 64 B | 60.655 | 46.889 | 37,876 | 37,872 | 16 | 15 |
<!-- end changes -->

## Interpretation

The metadata DOM built in 64-byte fragments went from 331.867 µs to
81.575 µs per document. That is 4.07 times as many documents per second.
The parser made 8 allocation calls, down from 28. Peak requests dropped
from 601,132 to 262,814 bytes. In the separate fragment-size sweep,
4 KiB writes took 9.136 µs per document.

For the dynamic view the time per document fell by
34.7% for the ping, 31.9% for metadata,
20.4% for the nested arrays and 35.5% for 256 keys.
In the peer run the WebCPP dynamic index took 0.276 µs on
metadata against 0.234 µs for libtorrent. For 256 keys the same
comparison was 9.046 µs against 6.295 µs.
The two implementations have different validation policies. Treat small
differences on a shared host as inconclusive.

The native timing executable went from 166,304 to 172,392 bytes and
the stripped WASIp2 component from 553,003 to 560,935 bytes. Both numbers
cover the benchmark harness and the operations it instantiates. Application
size depends on the entry points used.

The new dynamic format uses 12 bytes per record for all four strict inputs.
Its heap peaks fell by 40%. A fixed table still uses 40 bytes per slot
on x86-64 and 20 on wasm32. The fixed table and event receiver issued
no observed allocation requests on the four inputs.

The contiguous DOM took 14.0% longer on 48 nested arrays in the ten paired
rounds (5.441 to 6.201 µs). The revised executable took 5.118 µs in the
separate peer study. A [30-round repeat](../../measurements/repeat.csv)
used the same binaries, fixtures and CPU, again balancing the run order.
Its medians were 5.417 and 5.136 µs, a 5.2% reduction. The direction changed,
so a speedup for that case is inconclusive. In the repeat the dynamic views
still took 21.1% to 35.4% less time and the incremental metadata DOM took
75.2% less time. The table above retains the original ten rounds.

## What changed

- The view reader uses the same grammar as the application event reader.
  It opens and closes records directly, skips fragment callbacks and
  recognizes short canonical length prefixes without per-digit overflow
  arithmetic. Longer, incomplete or potentially invalid prefixes use the
  full checks. Error construction stays outside the common success path.
- A packed strict record uses three 32-bit words. Inspection retains
  subtree warnings in a larger layout. Higher limits select larger records
  before parsing. The fixed table always supports native offsets. The
  [offset probe](../test/external/README.md) checks a marker beyond 4 GiB.
- The reader initializes each frame as its container opens. After handling
  the optional sign and first digit of an integer, it scans an ordinary
  digit run up to the configured limit. It copies the validated spelling
  into the DOM without parsing it a second time. Public decimal construction
  still checks its input. No machine integer conversion is required.
- The incremental builder now appends a binary field to an unpublished
  byte string and moves that string to the DOM. A fragment strictly inside
  a payload can skip token dispatch. The input budget, consumed count,
  callback and pause behavior still apply. The builder avoids requesting
  an entire large allocation on the strength of the length prefix alone.
  When making an explicit reservation it looks ahead by at most 256 KiB.
  Allocator growth and retained arena blocks can add further space.
- For the default allocator, appending an owned array item or an ordered
  object pair avoids an intermediate value. Other allocators retain
  the allocator-aware path. Unsigned byte comparisons use a bulk comparison
  at runtime and keep a constant-evaluation implementation.
- `views::find_view` borrows the encoding of one top-level field after full
  validation. It needs no token table. A query over many fields can instead
  reuse one index. [Lookup and fragment-size results](README.md) use a
  separate executable.

## Limits and controls

Both native versions use 40-byte owning values and 16-byte value views.
The incremental parser grew from 8,200 to 8,208 bytes on x86-64 and from
6,156 to 6,160 bytes on wasm32. The default-allocator short string capacity
depends on the ABI. The twelve-byte keys in the 256-key fixture fit inline
on x86-64 but need heap storage on wasm32. The prior
[storage trials](../../measurements/previous/storage.csv) document the
alternatives explored in the first round. Rebuild all translation units
together after replacing the headers.

[CPU profiles](../../measurements/cpu/README.md) use 36,000 samples across
two revisions, two inputs and three operations. Hardware counters were
unavailable. Interpret the shares only within a loop. The
[cross-version event test](../test/external/README.md) compared both
versions over 415,048 scenarios and found byte-identical traces. That
comparison complements the separate tests against other implementations.

## Method

The [per-run data](../../measurements/optimization.csv) cover all eight
operations, including the event and write controls. The two versions
alternated which ran first across ten rounds. Each run used four warmup
calls and 31 timed batches. The table uses the median of ten per-run
medians. The instrumented executables had to repeat the same allocation
counts and peaks every time. The [hashes](../../measurements/versions.txt)
identify both pairs of executables. The [three-library comparison](README.md)
used a separate nine-round rotation. Its medians may differ even for the
same executable. The [previous results](../../measurements/previous/native.csv)
are provided for context and excluded from the paired experiment.

## Rebuild both readers

The initial proposal commit `34c7d63317c6de93e1f90373719d874d18e9c6a9`
contains the revised reader. The earlier reader was measured before
that commit. The [reconstruction script](../../measurements/previous/reconstruct.py)
copies the inputs needed by these two benchmarks to a fresh directory.
It reads the pinned commit from local Git history and applies the
[12-header patch](../../measurements/previous/before.patch) only to
the `before` copy. It verifies the [36 headers and shared fixture generator](../../measurements/cpu/sources.csv)
against both sets of SHA-256 digests and checks the four common drivers.
The output is a pair of benchmark source trees independent of subsequent
edits. The additional workload study uses the current tree.

For a shallow clone or source package without this commit in local history,
add `--source /absolute/path/to/exported/source` to the reconstruction command.
Use the `reference/source` directory from that commit, containing `include/`
and `bench/`. The script applies the same digest checks in both modes.

Use [the native prerequisites](README.md) plus Git, with absolute
`CONFIG_INCLUDE` and `BOOST_INCLUDE` paths. Run the following from
`reference/source`. Set `CPU` to an available logical CPU on an idle host.
The archived build driver selects C++20. Copy the current driver alongside
it in both reconstructed trees to test both readers under C++23 without
changing the verified files.

```sh
set -e
unset REFS WORKLOADS
CPU=4
pair="$(mktemp -d)/readers"
python3 ../measurements/previous/reconstruct.py "$pair"
for version in before after; do
    cp bench/build.sh "$pair/$version/bench/build-current.sh"
    bash "$pair/$version/bench/build-current.sh" "$pair/$version/bin"
done
taskset -c "$CPU" python3 "$pair/after/bench/compare_versions.py" \
    "$pair/before/bin" "$pair/after/bin" "$pair/results"
```

The new per-round data and executable hashes are in `$pair/results`.
Our verification build reproduced all four [executable hashes](../../measurements/versions.txt)
with the original toolchain. To verify the original hashes, use the archived
`build.sh` instead of `build-current.sh` with the original C++20 toolchain,
Config checkout and Boost 1.92.0. Then run

```sh
awk '{print $4 "  " $1 "/bin/" $2}' ../measurements/versions.txt | (cd "$pair" && sha256sum -c -)
```

Different compiler, dependency or linker versions can change the binary
digests even when the source checks pass.

For the independent repeat, select a fresh output directory and append
`--rounds 30` to the comparison command. The resulting `optimization.csv`
is stored as `repeat.csv` here.
