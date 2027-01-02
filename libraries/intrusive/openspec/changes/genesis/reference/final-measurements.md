# Measurements after source review

[Data files](evidence/tries-final) · [Inputs](evidence/tries-build.sha256) ·
[Benchmark hashes](evidence/tries-final/bench.sha256) · [Controls](controls/tries.py)

This experiment separates final builds from development runs. The earlier
dictionary sweeps, bit tables and proof benchmarks retain their original
results. They describe the builds identified in those reports. The
[pre-lint inventory](evidence/tries-prelint.sha256) identifies the input to
the last diagnostic pass, after the earlier algorithm experiments. Repeating
a method on another build does not create an additional acceptance case.

## Environment and interpretation

The host was Linux x86-64 with an Intel Xeon Platinum 8573C and a quota of
four CPUs. GCC was Debian 14.2.0-19. Native Clang was 24.0.0git at LLVM
revision `f718ebe873411a562ef6e5c27da36d75b7aaec98` with libstdc++.
The WebAssembly builds used Emscripten 6.0.11 with Node 24.22.3 and
WASI SDK 34 with Wasmtime 50.0.1. C++23, `-O3 -DNDEBUG` and warnings
as errors apply throughout. The WebAssembly controls and the authenticated
corpus builds disable exceptions. The native code generation probes for
authenticated paths use `-fno-lto` and the normal exception mode.

These are shared-host measurements. Compilation and other tests ran
concurrently. Scheduling affects elapsed time, including some medians.
Use the raw P95 and repeat on the deployment target. Memory counts are
structure-specific. No hardware cache events were measured. Time spent
building the program includes waiting for other jobs. Installed headers
introduce no external dictionary or hash dependency.

## Mutable and immutable dictionaries

The first native dictionary series used the [pre-release inputs](evidence/tries-before-release.sha256).
Only `radix.hpp` changed between this series and the current source roster.
The [release reproducer](evidence/radix-release.log) records the GCC diagnostic
and the change in the order of the slot checks. The [second native series](#cpu-affinity-after-the-build)
and the three wasm32 dictionary columns below use the current header.
The authenticated and succinct measurement clients do not include the
changed header. Their data remains applicable to both revisions.

Run the [paired replay](bucket-results.md#paired-replay-on-the-frozen-candidate)
to reproduce the experiment. Both compilers processed the same 16 methods,
10,000 binary labels and 11 rotated rounds. The [build record](evidence/tries-final/dictionary-native.log)
identifies the two executables. The seven mutable built-in methods also
ran on Node and both WASI runtimes, five rounds each. The native run
instruments C++ allocations. The WebAssembly runs omit that hook.
The [wasm32 record](evidence/tries-final/dictionary-wasm.log) includes
flags, executable bytes, timings and the corpus digest.

Median time in nanoseconds per successful exact query follows. Each
column indexes a separate CSV. External records remain owned by the caller.

| Method | GCC 14.2 | Clang 24 | Node | WASIp2 | WASIp3 |
| --- | ---: | ---: | ---: | ---: | ---: |
| burst128 | 215.221 | 130.923 | 143.064 | 561.381 | 291.912 |
| dense128 | 56.280 | 33.457 | 74.989 | 138.740 | 108.560 |
| hat128 | 71.137 | 46.310 | 90.312 | 159.134 | 161.716 |
| ordered128 | 166.573 | 115.830 | 133.892 | 195.646 | 264.317 |
| radix_aos | 2398.556 | 1884.595 | 1536.857 | 859.608 | 839.720 |
| radix_index | 1880.713 | 2691.511 | 2695.972 | 1289.214 | 880.761 |
| radix_soa | 1971.536 | 2006.505 | 2295.667 | 919.191 | 1379.968 |

Use [the Node procedure](bucket-results.md) for Emscripten. To run either
WASI target, set `WEB`, `BOOST` and `OUT` as in the [native guide](compact-results.md#reproduction).
The only path passed to the component as input is the temporary corpus
directory. The command uses the existing project launcher.

```sh
for target in wasip2 wasip3
do
    python3 -B controls/dictionary_wasi.py --webcpp "$WEB" --boost "$BOOST" \
        --target "$target" --output "$OUT/dictionary-$target.csv"
done
python3 -B controls/dictionary_check.py "$OUT"/dictionary-wasip*.csv
```

The 98 rows for each native compiler and 56 rows on each wasm32 runtime
include exact misses and churn. Prefix and iteration samples apply only
to methods supporting them. A duplicate is a conflict for these intrusive
indexes. Churn measures erase followed by insert, without implying an
atomic replacement operation.

## Bit tables and immutable views

Use the commands in [native validation](succinct-validation.md) and the
[WebAssembly procedure](succinct-wasm.md). The [native](evidence/tries-final/succinct-bench.csv)
and [wasm32](evidence/tries-final/succinct-wasm.csv) reports cover 28 operations
per configuration, 21 samples per row. Within each compiler and target
the audit checks the same units, columns and workspace as the initial run,
including the plain and tail-compressed forms. The reported bytes do not
include externally stored records. The tradeoff still depends on the key
distribution. Literal tails are optional.

## Authenticated paths

Use the [native commands](compact-results.md#reproduction) and the
[wasm32 procedure](compact-wasm.md). The [execution record](evidence/tries-final/compact-replay.log)
describes the complete builds. GCC and WASIp2 use forward layout order.
Clang, Node and WASIp3 reverse it. Each of five runs contains 153 rows
for 13 configurations. Three samples cover construction. Every other
measurement uses 21 samples. Construction has no P95 estimate.
The audit checks the same logical checksum and number of parent calls
independently of ABI, time or reserved storage.

For `prove_tail`, seven out of ten missing keys diverge inside edges. Each
sample repeats that group eight times. The table gives elapsed microseconds
per query and logical parent calls per group of seven. Only a partial
lift on one edge is bounded by K−1. The bound excludes traversal, editing
and checking a complete proof.

| Layout | Parents | GCC 14.2 | Clang 24 | Node | WASIp2 | WASIp3 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| aos_native | 0 | 2.264 | 0.541 | 0.931 | 1.351 | 0.662 |
| terminal16 | 1685 | 272.062 | 648.851 | 1138.838 | 653.993 | 312.547 |
| patricia16 | 1685 | 255.931 | 441.339 | 330.139 | 316.194 | 422.789 |
| aos32 | 0 | 2.225 | 0.576 | 1.290 | 0.660 | 0.655 |
| terminal_soa32 | 1685 | 590.213 | 109.629 | 1185.154 | 917.090 | 1095.860 |
| patricia_soa32 | 1685 | 268.916 | 326.633 | 1429.733 | 1035.872 | 729.275 |
| soa32 | 0 | 2.292 | 0.352 | 0.556 | 1.153 | 1.168 |
| terminal16_k16 | 53 | 10.205 | 3.745 | 4.927 | 5.531 | 9.989 |
| patricia16_k16 | 53 | 10.498 | 8.181 | 5.172 | 5.294 | 9.693 |
| patricia16_k4 | 13 | 4.234 | 2.637 | 3.342 | 2.068 | 2.075 |
| patricia16_k64 | 341 | 53.183 | 21.867 | 198.751 | 32.583 | 30.442 |
| patricia16_k8 | 29 | 6.707 | 2.280 | 6.103 | 3.727 | 5.931 |
| patricia16_k32 | 117 | 20.498 | 7.960 | 23.224 | 10.842 | 19.964 |

The non-compressed and compressed runs use the same 10,000 original
payloads from the pinned BranchV0 corpus. The hash and 64-bit sum must
match. [BranchV1](branch-v1.md) is a separate test with an independent
oracle. Its repeated output on the final headers and application adapter
matched the recorded event stream on both compilers.

## Direct replacement and lift

The [overlapping errors](trie-review.md#overlapping-failures-in-the-direct-control)
were a discrepancy in the manual comparison program. The new combined
case failed with exit 7 before correction. Both programs now check capacity
before testing the candidate commitment. Both drivers first compare errors,
roots and publication behavior, then run the timing loop.
[Control record](evidence/tries-final/control.log) ·
[GCC instructions](evidence/tries-final/compact-codegen-gcc.md) ·
[Clang instructions](evidence/tries-final/compact-codegen-clang.md)

These are direct C++ calls to the same MS-SMT application adapter with
Boost.Hash2. The [separate C17 control](tree-comparison.md) exercises
BearSSL. The times below are CPU microseconds per invocation from 21
samples of 16 repetitions. Entry sizes exclude out-of-line helpers.
Memory operands describe static instruction syntax. They cannot measure
cache traffic. `compact_codegen.py` emits the complete relocatable
assembly and stack records outside the source tree.

| Entry | GCC bytes | Clang bytes | GCC CPU µs | Clang CPU µs |
| --- | ---: | ---: | ---: | ---: |
| direct_lift | 175 | 149 | 269.875 | 243.312 |
| trait_lift | 1707 | 213 | 267.562 | 238.688 |
| direct_replace | 627 | 740 | 261.312 | 242.125 |
| generic_replace | 4948 | 110 | 277.938 | 253.688 |

Topology, configuration and trait selection generate no runtime switch
in these probes. A direct call, a helper, a validation branch or a staged
write can still remain. A small wrapper can call a much larger function.
No single speed ranking follows from these results.

## CPU affinity after the build

The [second native campaign](evidence/tries-final/affinity) used the same
flags and corpus, with GCC on logical CPU 0 and Clang on logical CPU 2.
Both ran together after the experiment's six B2 builds finished. The
[environment record](evidence/tries-final/affinity/environment.log)
lists the CPU settings and binary checksums. Each compiler reused its
original authenticated benchmark binary. The dictionary controls were
rebuilt with the same flags. To reproduce, re-run the native commands
through `taskset -c 0` and `taskset -c 2` on a Linux system that permits
these CPU indices. Keep other compilation jobs stopped. The controller
checks the dictionary allocations, slots, corpus hashes, and counts
against the simultaneous builds. CPU placement is not host isolation.
No samples are pooled.

Median nanoseconds per exact hit and microseconds per proof request follow.
The physical difference in retained hashes is independent of scheduler
effects. Compare the raw distributions before choosing an implementation.

| Method | GCC shared | GCC affinity | Clang shared | Clang affinity |
| --- | ---: | ---: | ---: | ---: |
| burst128 | 215.221 | 125.935 | 130.923 | 96.366 |
| dense128 | 56.280 | 32.557 | 33.457 | 25.708 |
| flat_map | 1777.533 | 184.444 | 244.174 | 168.082 |
| hat128 | 71.137 | 45.058 | 46.310 | 32.509 |
| louds | 28071.373 | 2938.787 | 26996.441 | 2858.873 |
| louds_tail | 1961.411 | 223.627 | 274.565 | 199.425 |
| map | 1483.111 | 211.559 | 1979.700 | 228.483 |
| marisa | 7934.651 | 992.398 | 9419.749 | 958.681 |
| ordered128 | 166.573 | 114.241 | 115.830 | 104.592 |
| pbds | 52.183 | 25.650 | 52.884 | 25.394 |
| radix_aos | 2398.556 | 288.699 | 1884.595 | 243.292 |
| radix_index | 1880.713 | 284.793 | 2691.511 | 234.451 |
| radix_soa | 1971.536 | 275.769 | 2006.505 | 226.230 |
| tessil | 40.941 | 32.042 | 46.530 | 37.129 |
| unordered | 42.717 | 24.761 | 47.560 | 22.925 |
| vector | 222.801 | 177.695 | 227.486 | 168.248 |
| patricia16 (µs) | 255.931 | 140.866 | 441.339 | 115.232 |
| patricia16_k16 (µs) | 10.498 | 5.840 | 8.181 | 3.768 |
