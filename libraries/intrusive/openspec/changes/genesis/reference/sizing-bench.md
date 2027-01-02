# LOUDS sizing comparison

## Protocol fixed before measurement

Compare the public `succinct_requirements` call with and without literal
tails. Use 1,024 distinct two-byte big-endian IDs, the same IDs followed
by 256 key-specific bytes, and 256 shared bytes followed by the IDs.
For each corpus run ascending and permuted input. The permutation reads
ID `733i mod 1024`. The two long cases have equal total input length.

Before timing, build a separate uncompressed trie with explicit byte
links. Every non-root node is one plain label. In compact mode retain
an edge if more than one key visited its parent. Every omitted edge
contributes one byte to exactly one tail. For E retained edges, round
2E+1 topology bits and E+1 terminal bits up to whole 64-bit words.
Check all six reported column lengths, scratch guards, deliberately
short scratch, numeric workspace overflow and bit-word boundaries.

The timed batch excludes corpus construction, the independent trie and
full result comparison. Each call goes through a volatile function
pointer and saves its result for validation. Report elapsed nanoseconds
per complete plan. Use matched GCC and Clang release flags, pinned
execution and alternating before/after order. Preserve all samples and
report the median and nearest-rank 95th percentile. These observations
measure sizing alone and make no claim about emission or query speed.

## Reproduction on Linux x86-64

Set `WEBROOT` to the superproject, `BOOST_INCLUDE` to Boost 1.93 headers
and `BEFORE` to the frozen source directory containing `include/`.
Place GCC 14.2 and Clang 24 with GNU ld on PATH. From this directory run
the [runner](controls/sizing_bench.py) with an available logical CPU.

```sh
python3 -B controls/sizing_bench.py "$BEFORE" --cpu 4
```

The [client](controls/sizing_bench.cpp) performs an untimed check first.
Six paired runs alternate which binary starts first. Each run measures
seven batches per case after a warm call. The batch contains two plans
for uncompressed unique suffixes and 32 elsewhere. The [CSV](evidence/review12/sizing.csv)
retains batch totals in nanoseconds in acquisition order, the batch
size, both header digests and the compiler flags. Each median and p95
uses all 42 batch averages. The ratio divides the candidate median by
the baseline median.

## Results with the REV-007 preflight

All 24 paired cases agreed with the prefix counts. For the long suffix
case, plain sizing counted 263,172 labels. Compact sizing kept 1,028
labels and counted 262,144 tail bytes. The shared-prefix case retained
1,284 labels and no tail bytes in either mode.

The table shows microseconds per plain plan for the long unique suffixes.
Both versions include any sorting needed for that input order.

| Compiler | Order | Median before | Median after | p95 before | p95 after |
| --- | --- | ---: | ---: | ---: | ---: |
| GCC 14.2 | Sorted | 710.98 | 11.63 | 4,743.08 | 14.72 |
| GCC 14.2 | Permuted | 859.94 | 121.30 | 3,728.91 | 2,139.96 |
| Clang 24 | Sorted | 787.66 | 23.01 | 3,649.52 | 23.49 |
| Clang 24 | Permuted | 878.19 | 132.62 | 10,896.36 | 2,164.44 |

The second run used the same workloads after a style review. Counting
unique suffixes removes most of the plain planning work on long unshared
inputs. Sorted two-byte keys show a cost across both modes, from 7.3% to
10.9%. In this run Clang's median for plain sorted shared prefixes rose
37.2%. In the [first run](evidence/review12/sizing-initial.csv) changes
on shared prefixes were between −0.4% and +2.5%. Both sets remain available.
The host was shared with builds. CPU affinity does not isolate other jobs.
The measurements cover the numeric preflight as well as the suffix change.

## Replay after the builds finished

The [third run](evidence/review12/sizing-standalone.csv) used the same
two source digests, client, runner, compilers, flags and CPU affinity
as the second. All 24 comparisons agreed on the plans. The table gives
microseconds per plain plan for 1,024 sorted keys. Each cell uses 42
batch averages. No other build from this review ran during measurement.
Other activity on the host was outside the experiment's control.

| Compiler | Input | Median before | Median after | p95 before | p95 after |
| --- | --- | ---: | ---: | ---: | ---: |
| GCC 14.2 | Unique suffix | 697.85 | 11.47 | 762.80 | 11.78 |
| GCC 14.2 | Shared prefix | 257.26 | 256.18 | 310.20 | 321.74 |
| GCC 14.2 | Two bytes | 11.31 | 12.14 | 15.13 | 15.13 |
| Clang 24 | Unique suffix | 722.73 | 22.67 | 869.72 | 35.46 |
| Clang 24 | Shared prefix | 249.57 | 255.96 | 299.20 | 323.49 |
| Clang 24 | Two bytes | 11.69 | 12.44 | 17.58 | 16.55 |

The 37.2% change for shared prefixes on Clang did not repeat. The median
rose 2.56% in this run. The benefit for long unique suffixes and the cost
on short keys appeared again. This experiment measures sizing only. It
does not time building a dictionary, querying it or computing a digest.
