# Dictionary storage experiment

At 4,096 entries, building from sorted keys with a correct end hint took **17.0 ns per key** with Boost.Container `flat_map` and **41.7 ns** with its tree-based `map`. With shuffled keys the same containers took **482.3 ns** and **214.3 ns**, respectively. At eight keys, the shuffled measurements overlap. A sorted input stream and a mutable dictionary with arbitrary insertions deserve separate evaluation.

## Measurements

Each cell shows **flat_map / map** in median nanoseconds per inserted key, query or visited entry. Construction includes teardown. A lower number indicates less elapsed time.

| Entries | Sorted, end hint | Sorted, no hint | Shuffled, no hint | Find, 50% hits | Ordered scan |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 8 | 22.02 / 25.05 | 24.42 / 33.34 | 26.74 / 28.60 | 16.65 / 15.78 | 0.55 / 1.96 |
| 64 | 17.15 / 36.48 | 25.19 / 59.85 | 32.56 / 47.39 | 29.70 / 31.05 | 0.38 / 3.76 |
| 512 | 16.66 / 34.74 | 33.93 / 81.97 | 108.12 / 93.78 | 92.73 / 79.28 | 0.40 / 4.70 |
| 4,096 | 17.04 / 41.68 | 46.27 / 115.65 | 482.34 / 214.27 | 165.25 / 158.32 | 0.52 / 5.06 |

The interquartile range for shuffled insertion at eight entries was 26.05–28.76 ns for flat storage and 27.32–29.90 ns for the tree. At 4,096 entries it was 463.56–526.52 ns and 208.42–228.01 ns. Lookup had no consistent winner. The flat scan benefits from dense storage and potential compiler vectorization. A real serializer must also emit bytes.

## Method and limits

* The comparison uses [Boost.Container 1.92.0](https://github.com/boostorg/container/tree/f74270de43714edccf17b33eca454348d47402b7), GCC 14.2.0, libstdc++, `-std=c++20 -O3 -DNDEBUG` and the default allocators. One thread ran on logical CPU 3 of a Linux x86-64 KVM guest reporting an Intel Xeon Platinum 8573C.
* Each size uses one reproducible set of unique 16-byte binary keys ordered with `memcmp` and 64-bit unsigned values. Construction starts empty, inserts one entry at a time with `emplace` or `emplace_hint(end(), ...)`, and destroys the container. Neither container receives a capacity hint or a bulk load. Lookups and scans reuse maps populated in sorted order. Queries include each key and an equal number of absent keys, shuffled together. The scan sums each first key byte and mapped value.
* Each case warms up by doubling its repeat count until one batch lasts at least 2 ms. Fifteen rounds then run all ten cases per size in pseudorandom order. Each observation is elapsed steady-clock time divided by operations in the batch. The [600 samples](map-study/samples.csv) and [per-case quartiles](map-study/summary.csv) describe variability on this machine. Repeated queries favor warm caches and branch prediction. Virtualization can add noise.
* These numbers characterize the two vendor containers for one key and value layout. Variable-length keys, common prefixes, recursive values, allocator propagation, stable references, I/O, full codecs and WASM need separate evidence. There is no measured universal crossover or WebCPP performance claim.

To rerun the comparison with C++23 and Boost 1.93.0, use the [standalone source](map-study/bench.cpp), [runner](map-study/run.sh) and [summary script](map-study/summarize.py). From the `map-study` directory run `BOOST_ROOT=/path/to/boost_1_93_0 CPU=3 bash run.sh` with an available CPU, or omit `CPU` to allow migration. The runner writes a separate sibling directory and preserves the recorded results.
