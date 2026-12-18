# WASI runs

Both [acceptance programs](../../source/test/acceptance) completed with exit code zero and
Boost.Core's successful test summary under WASI Preview 2 and Preview 3. These were direct
compiler and Wasmtime invocations. They cover two programs, with exceptions enabled, on a
shared Linux x86-64 KVM guest reporting an Intel Xeon Platinum 8573C. See the
[qualification record](../qualification/README.md) for separate b2 debug
runs, exception configurations and browser correctness tests. The timings
on this page used C++20 and Boost 1.92.0 for the workloads below.
The commands now target C++23 and Boost 1.93.0.

## Commands

From [the source directory](../../source), provide `WASI_SDK` for WASI SDK 34.0
(Clang 23.1.0), `BOOST_INCLUDE` for Boost 1.93.0, `CONFIG_INCLUDE` for
[WebCPP Config](https://github.com/webcpporg/config/tree/9fb4210bdd9099d0f825732daf9b34afa9f5e6e8)
and a writable `OUT`. Put Wasmtime 50.0.1 on the path. The commands below use Bash.

```sh
mkdir -p "$OUT"
export RAYON_NUM_THREADS=1
flags=(-std=c++23 -O2 -Wall -Wextra -Werror -fwasm-exceptions
       -mllvm -wasm-use-legacy-eh=false -Wl,--strip-debug
       -Iinclude -I"$CONFIG_INCLUDE" -isystem "$BOOST_INCLUDE")
for target in wasip2 wasip3; do
    runtime=()
    if [[ $target == wasip3 ]]; then
        runtime=(-S p3 -W component-model-async=y -W component-model-threading=y)
    fi
    for name in contract interop; do
        component="$OUT/$name-$target.wasm"
        "$WASI_SDK/bin/clang++" --target="wasm32-$target" "${flags[@]}" \
            "test/acceptance/$name.cpp" -lunwind -o "$component"
        for trial in 1 2 3 4 5; do
            taskset -c 2 wasmtime run "${runtime[@]}" "$component"
        done
        taskset -c 2 wasmtime run -C cache=n -C parallel-compilation=n "${runtime[@]}" "$component"
    done
done
```

[Smoke results](smoke.csv) report the component size in bytes, compiler and linker wall time,
one cache-disabled launch and the median and range of four normal launches after a first
invocation. [Raw trials](trials.csv) include that first invocation. The normal launches
use Wasmtime's cache defaults. The smoke run used logical CPU 2.
Python's `perf_counter` measured full host process wall time,
including compilation when applicable, instantiation, test work, output capture and exit.
The operating system's file cache stayed warm. The times include significant variation from
other jobs and do not isolate parser latency.

## Preview 2 performance

The [same C++ measurement harness](../../source/bench/README.md) ran under Wasmtime pinned to
logical CPU 2. The [operation timings](timings.csv) contain medians and nearest-rank p95 of
31 batch averages after four warmups for each operation and input. Throughput divides the
logical bytes per operation by the median time. Skipping a payload by length can report
very high logical throughput. The [object sizes](sizes.csv) describe wasm32. The benchmark
component occupied 560,935 bytes with debug sections stripped.

### Reading the same bytes on wasm32

Times are median microseconds per document and include result destruction.
Peak bytes measure the largest sum of live C++ heap requests during the operation.
For fixed views, the records column gives the storage reserved before timing.
These four strict inputs use 12-byte records in the dynamic index. Its live
heap can also include spare capacity and overlap when the vector grows.
Each caller-provided record occupies 20 bytes on this target. The input
and parser stack are excluded. These measurements cover WebCPP only.

| Input | Dynamic view (µs) | View peak (B) | DOM (µs) | DOM peak (B) | Fixed view (µs) | Records (B) |
|---|---:|---:|---:|---:|---:|---:|
| Ping (56 B) | 0.515 | 192 | 2.168 | 390 | 0.416 | 220 |
| Metadata (262,219 B) | 0.588 | 192 | 8.823 | 262,495 | 0.528 | 220 |
| 48 lists (99 B) | 2.078 | 1,152 | 8.860 | 5,096 | 1.879 | 980 |
| 256 keys (5,378 B) | 21.412 | 18,432 | 86.120 | 22,812 | 21.178 | 10,260 |

### Reproduce the measurements

Use an available CPU number with the compiler and flags above.

```sh
"$WASI_SDK/bin/clang++" --target=wasm32-wasip2 -DNDEBUG "${flags[@]}" \
    bench/webcpp.cpp -lunwind -o "$OUT/bench-wasip2.wasm"
taskset -c 2 wasmtime run "$OUT/bench-wasip2.wasm" --sizes
taskset -c 2 wasmtime run "$OUT/bench-wasip2.wasm"
taskset -c 2 wasmtime run "$OUT/bench-wasip2.wasm" --cold
taskset -c 2 wasmtime run -C cache=n -C parallel-compilation=n "$OUT/bench-wasip2.wasm" --cold
```

[Fresh-process trials](process.csv) used the last two commands' Wasmtime arguments after
the size and throughput runs. A Python process pinned to the same CPU measured each
`subprocess.run` with `perf_counter_ns`. The timed interval starts when launching Wasmtime
and ends after parsing one 56-byte ping and exiting. Normal cache settings were used
for 31 launches, then caching and parallel compilation were disabled for five more.
The respective medians were 10.93 ms and 759.68 ms. These figures combine engine
startup and application work. The shared host introduces scheduling noise. We did
not time instantiation separately.

[Allocation counts](heap.csv) come from a separate instrumented build. After a warmup,
the harness counted global C++ allocation calls and peak live requested bytes for one
operation. These figures exclude preallocated storage, stack space, direct C allocations,
allocator metadata and engine memory. For the 56-byte ping, DOM parsing made 8 calls and
peaked at 390 requested bytes. Building a dynamic index made 1 call and
peaked at 192 bytes. The fixed index and event handler made no calls on any of the four inputs.

```sh
"$WASI_SDK/bin/clang++" --target=wasm32-wasip2 -DNDEBUG -DCOUNT_HEAP "${flags[@]}" \
    bench/webcpp.cpp bench/heap.cpp -lunwind -o "$OUT/heap-wasip2.wasm"
taskset -c 2 wasmtime run "$OUT/heap-wasip2.wasm"
```

## Fragment sizes and one-field lookup

The additional [workload results](workloads.csv) used the same input
generator and loop as the [native study](../../source/bench/README.md).
This WASIp2 component ran a single warmed round on CPU 2. The separate
allocation component repeated each operation with the heap counter.
Lookup includes full validation and selection of one top-level field.
The stream cases feed all 262,219 bytes in the indicated block size and
finish, release and destroy the DOM. The 64-byte case can differ from
the main executable because it uses a separate build and timing run.

| Input | Operation | Time (µs) | p95 (µs) | Peak (B) | Calls |
| --- | --- | ---: | ---: | ---: | ---: |
| Ping | Index + lookup | 0.544 | 1.240 | 192 | 1 |
| Ping | Find field | 0.279 | 0.547 | 0 | 0 |
| Metadata | Stream 16 B | 709.621 | 1050.430 | 262,498 | 9 |
| Metadata | Stream 64 B | 166.419 | 231.014 | 262,495 | 9 |
| Metadata | Stream 256 B | 47.951 | 64.538 | 262,495 | 9 |
| Metadata | Stream 1,024 B | 19.999 | 24.685 | 262,495 | 9 |
| Metadata | Stream 4,096 B | 11.663 | 16.170 | 262,495 | 9 |
| Metadata | Stream 16,384 B | 9.870 | 15.131 | 262,495 | 9 |
| Metadata | Stream 65,536 B | 9.275 | 9.482 | 262,495 | 9 |
| Metadata | Index + lookup | 0.639 | 0.774 | 192 | 1 |
| Metadata | Find field | 0.361 | 0.400 | 0 | 0 |
| 256 keys | Index + lookup | 25.268 | 49.977 | 18,432 | 7 |
| 256 keys | Find field | 15.949 | 32.854 | 0 | 0 |

```sh
"$WASI_SDK/bin/clang++" --target=wasm32-wasip2 -DNDEBUG "${flags[@]}" \
    bench/workloads.cpp -lunwind -o "$OUT/workloads.wasm"
"$WASI_SDK/bin/clang++" --target=wasm32-wasip2 -DNDEBUG -DCOUNT_HEAP "${flags[@]}" \
    bench/workloads.cpp bench/heap.cpp -lunwind -o "$OUT/workloads-heap.wasm"
taskset -c 2 wasmtime run "$OUT/workloads.wasm"
taskset -c 2 wasmtime run "$OUT/workloads-heap.wasm"
```
