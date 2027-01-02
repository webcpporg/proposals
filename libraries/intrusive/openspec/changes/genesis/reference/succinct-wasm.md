# Bit tables and immutable dictionaries on wasm32

For the subsequent run on the reviewed sources, see
[final measurements](final-measurements.md). The figures below describe
the earlier builds identified in this report. Their timing samples stay
separate from the final campaign.

[Executable control](controls/succinct_wasm.py) ·
[Measured results](evidence/succinct-wasm.csv) ·
[Benchmark source](source/bench/succinct.cpp) ·
[Native controls](succinct-validation.md)

## Reproduce the experiment

Run from this reference directory with the WebCPP checkout's installed
WASI SDK and emsdk under `.local`. Put the project versions of `node` and
`wasmtime` on `PATH`. Set `BOOST_INCLUDE` to the directory containing
`boost/version.hpp`. The script uses a fresh temporary directory under
`TMPDIR` and writes the requested CSV only after every selected run passes.

```sh
python3 controls/succinct_wasm.py --webcpp "$WEBCPP" --boost "$BOOST_INCLUDE" \
    --output "$TMPDIR/succinct-wasm.csv"
```

Use `--targets wasip2`, `--targets wasip3` or `--targets emscripten` to
repeat one measurement. These are standalone release measurements.
The ordinary B2 benchmark smoke target is native. The script compiles the
same source with C++23, `-O3 -DNDEBUG -fno-exceptions -Wall -Wextra -Werror`
and links WebCPP's `tools/throw_exception.cpp` for Boost, matching the
exception-free project rule. WASI links with `-Wl,--strip-debug` and the
matching `--target=wasm32-wasip2` or `--target=wasm32-wasip3`. Emscripten
uses `-sENVIRONMENT=node -sEXIT_RUNTIME=1`. Each program runs twice.

1. Run the default checks for exact lookup with and without literal tails.
2. Pass `--measure` for the full validation and timed workload. Use the
   appropriate `tools/boost/asio-wasip2/run.sh` or
   `tools/boost/asio-wasip3/run.sh` launcher, or `.local/emscripten/node`.

The benchmark checks set-bit positions and ranks against a direct scan,
then compares all representations at 1,024 query points. Each dictionary
must return the original record address for each key and reject the key
without its last byte. A failed precondition aborts. The driver rejects
missing or repeated layout and operation pairs, unexpected dimensions or
sample counts, nonpositive medians, invalid P95 values and inconsistent
throughput. Its checks apply to the 28 summaries per target. The program
does not emit individual observations.

## What the numbers count

The source performs one warmup batch and 21 measured batches, rotating
the layout order. A volatile sink consumes each batch result. The CSV
gives the median and the twentieth ordered observation for P95, both in
nanoseconds per operation. Each rank or select batch contains 1,024
queries. Index construction is one full directory build. Dictionary
construction, traversal, exact hits, misses and reverse lookup report
time per key for 1,000 records. The measured build includes the ordinal
sort and the sizing pass inside `build`. Input generation, initial sizing
and vector allocation are outside those timed sections.

The 65,535-bit input comes from the fixed 0x412 seed and contains 32,732
set positions. Its 1,024 words use 8,192 bytes. Rank adds 4,096 bytes
for 32-bit counts. Sampling every 256th one adds 512 bytes. A scan does
not need either directory.

The short dictionary uses four-digit numbers permuted by a step of 37.
The long dictionary appends the same 26-byte suffix to each number.
Both include rank directories. The exact column sizes include terminal
IDs but exclude external records, input bytes, object alignment, stack,
allocator bookkeeping and runtime memory. Each external record array
takes another 4,000 bytes. Building one image uses 16,000 bytes of
caller-provided workspace. Reverse lookup uses a 64-byte output buffer.
Each pair of layouts coexists in the benchmark process. A per-layout
column count is therefore different from peak process memory.

| Layout | Physical nodes | Column bytes |
| --- | ---: | ---: |
| Short | 1,112 | 5,747 |
| Short with tails | 1,112 | 9,751 |
| Long | 27,112 | 46,375 |
| Long with tails | 1,112 | 35,751 |

The extra 1,001 offsets cost 4,004 bytes on wasm32. They save no nodes
on short keys. The long case saves 10,624 column bytes after retaining
all suffix bytes. Tail storage remains optional. Real dictionaries can
have very different branching patterns.

## Results on the shared build host

Each of the three target configurations passed its smoke check and all
28 measurement checks. This is 84 summaries and 1,764 measured batches.
These counts describe the benchmark workload. They do not add acceptance
scenarios. WASI SDK 34.0 supplied Clang 23.1.0 for Wasmtime 50.0.1.
Emscripten 6.0.11 supplied the module and JavaScript for Node 24.22.3.
The host reported an Intel Xeon Platinum 8573C.

| Target | WASM bytes | JS bytes | Compile and link s | Smoke s | Measured launch s |
| --- | ---: | ---: | ---: | ---: | ---: |
| WASIp2 | 104348 | 0 | 33.208 | 0.100 | 2.913 |
| WASIp3 | 114062 | 0 | 31.032 | 0.078 | 2.705 |
| Emscripten Node | 60539 | 9829 | 24.454 | 0.144 | 1.547 |

A WASI artifact is a component. The Emscripten artifact is a module with
a separate JavaScript launcher. Sizes include linked runtime code. These
are file sizes. This run did not sample linear memory reservation, growth,
RSS, cache counters or peak stack. Host elapsed times include process
startup, and the measured launch also runs the preflight checks.

The following entries give median / P95 in nanoseconds per operation.
The [CSV](evidence/succinct-wasm.csv) also reports throughput. The build
host was running other jobs, so some batches incurred scheduling delays.
Wasmtime and Node can also spend different amounts of time compiling and
warming up code. These timings compare the workload within each run and
do not establish a general ranking of runtimes.

| Layout | Operation | WASIp2 | WASIp3 | Emscripten Node |
| --- | --- | ---: | ---: | ---: |
| scan | rank1 | 418.106 / 9502.653 | 421.971 / 8258.797 | 288.967 / 4280.816 |
| scan | select1 | 1491.828 / 9379.169 | 1490.189 / 25566.029 | 1397.827 / 5429.368 |
| rank | rank1 | 5.436 / 6.194 | 5.307 / 8.321 | 4.311 / 8.477 |
| rank | select1 | 70.438 / 77.012 | 71.152 / 112.534 | 76.319 / 99.472 |
| rank | index | 5917.000 / 6770.000 | 5386.000 / 6321.000 | 2733.000 / 4173.000 |
| sample | rank1 | 5.467 / 6.357 | 5.299 / 7.864 | 4.201 / 6.231 |
| sample | select1 | 47.997 / 68.080 | 48.898 / 174.244 | 47.737 / 53.330 |
| sample | index | 12942.000 / 13609.000 | 12000.000 / 13898.000 | 7686.000 / 12098.000 |
| plain_short | build | 293.649 / 431.858 | 307.707 / 335.000 | 152.844 / 4230.745 |
| plain_short | hit | 349.495 / 454.915 | 359.404 / 4435.923 | 220.368 / 303.700 |
| plain_short | miss | 213.072 / 410.929 | 214.892 / 267.679 | 126.320 / 4186.404 |
| plain_short | reverse | 9356.629 / 9524.550 | 5529.042 / 33262.698 | 1029.735 / 5132.382 |
| plain_short | walk | 234.001 / 325.659 | 263.840 / 8296.218 | 156.081 / 195.308 |
| tail_short | build | 305.271 / 339.699 | 320.408 / 615.309 | 150.982 / 195.357 |
| tail_short | hit | 385.180 / 8493.538 | 385.620 / 8455.172 | 223.029 / 4265.852 |
| tail_short | miss | 217.897 / 8276.438 | 247.332 / 312.489 | 127.668 / 153.368 |
| tail_short | reverse | 1499.533 / 9414.378 | 1535.949 / 9932.355 | 1121.710 / 21037.391 |
| tail_short | walk | 263.345 / 8474.461 | 238.582 / 8311.069 | 154.947 / 1951.336 |
| plain_long | build | 1117.571 / 29049.902 | 1063.529 / 9266.289 | 407.903 / 8439.573 |
| plain_long | hit | 12597.901 / 41267.311 | 12230.707 / 38210.280 | 6776.601 / 27527.965 |
| plain_long | miss | 12201.443 / 31945.266 | 8861.667 / 20863.087 | 6617.143 / 26615.203 |
| plain_long | reverse | 13345.411 / 29821.721 | 13078.367 / 33656.908 | 7130.703 / 31303.443 |
| plain_long | walk | 22149.173 / 42573.529 | 18061.758 / 46883.903 | 7852.778 / 19900.158 |
| tail_long | build | 359.841 / 489.693 | 381.430 / 8492.889 | 174.529 / 286.867 |
| tail_long | hit | 442.410 / 8492.790 | 433.328 / 632.775 | 248.817 / 8388.377 |
| tail_long | miss | 371.247 / 8481.376 | 381.671 / 3218.116 | 221.949 / 4283.297 |
| tail_long | reverse | 1558.530 / 9563.599 | 1727.700 / 9633.435 | 501.869 / 4554.748 |
| tail_long | walk | 238.127 / 8333.144 | 240.208 / 8318.728 | 155.820 / 4225.199 |

## Source identity and scope

All three measurements were repeated after the compile-time reference
was named `source_keys`. The benchmark exercises the runtime builder and
does not instantiate `static_trie`. The table and CSV use only that final
run. SHA-256 checks before compilation and after the last measurement
confirmed these source inputs remained unchanged.

- `succinct.hpp` had SHA-256 `b2fb2983ae7ef6850f0a237b49ca5b7e1dbbc0760389d6673cd928a736b174d3`.
- `bit_vector.hpp` had SHA-256 `0408f2a11baa24cb72cc00d67d61eeb1e390fdd659e84f31640bdc47614c559a`.
- `succinct.cpp` had SHA-256 `49f7ed0f63b434bcede43b895108ebf7d1b382aeac09176fc5e89a8d533f473e`.
