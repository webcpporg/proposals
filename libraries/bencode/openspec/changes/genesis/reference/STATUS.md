# Review snapshot

Updated 17 December 2026. The draft and its reference are local and uncommitted.
The design was approved for drafting. No public review, maintainer decision,
library repository, release or upstream CI result is claimed. The task list
remains unchecked under the project's commit rule.

## State by implementation task

| Task | Local evidence | Remaining decision or work |
|---|---|---|
| 1. Contract | 18 OpenSpec requirements and matching Given/When/Then cases. `trace.py` verifies wording and target bindings. | Maintainer review of semantics and D9. |
| 2. Foundations | Result types, strict reader, resources, backpressure and validation exercised. | Extended corpus and budgets on deployment targets. |
| 3. Consumers | Owning DOM, index, fixed tables, allocator tests and controlled same-ABI remap. | More allocator families and workload-based depth review. |
| 4. Output | Direct encoder, traversal, conversions and actual Codecs bridge with byte parity. | Formal decision on the extra DOM entry points. |
| 5. Evidence | Native b2 matrix, selected WebAssembly checks, independent fixtures, peer runs and measurements below. | Remaining target configurations, browser tests, sustained fuzzing and controlled performance work. |
| 6. Integration | Unpublished source compiled in an isolated superproject layout. | Owner, repository, submodule, generated public documentation, project lint and CI. |

Behavioral tests preceded the respective reference algorithms. The initial
foundation, writer and DOM parser builds exposed missing headers. Those
failures established the initial build boundary only. Subsequent regression
checks identified embedded NUL truncation in array-to-view and key overloads.
The corrected overloads exclude only a final terminator. The executed
programs check bytes and values through public interfaces.

A broader debug run also exposed a failure after the assertions in `unit_dom`.
At 256 levels the recursive destruction path exhausted the wasm32 stack.
The current tree uses iterative teardown, copy and equality. The extended
regression exercises lists, mixed containers, replacement, structural equality
and destruction at that depth without changing the WASI stack size. A PMR
construction regression during the change was corrected by passing an
allocator-aware value to the backing vector instead of a second allocator.

## Results

| Check | Outcome and scope |
|---|---|
| OpenSpec 1.10.0 | Strict validation in 21 roots, 47 active changes or specifications, zero failures. Generated proposal index, 52 entries with zero problems. All 18 proposal-tool tests passed. |
| Native GCC 14.2, Linux x86-64 | b2 debug, C++20, Boost 1.92.0, exceptions on and off. WebCPP report passed. 83 entries per configuration comprising 36 standalone headers, 5 compile contracts, 10 expected compilation failures, 16 runtime programs and 16 examples with expected output. |
| WASIp2 b2 debug | All 82 applicable entries passed the WebCPP XML report with exceptions enabled. This includes 16 examples and the 256-level copy and teardown regression on the default stack. Only the global allocation counter is declared native-only. |
| WASI Preview 2 and Preview 3 | Direct builds of `contract.cpp` and `interop.cpp` with WASI SDK 34.0. Each program passed five normal launches and one cache-disabled launch per target in Wasmtime 50.0.1. [Commands and measurements](measurements/wasi/README.md). |
| Emscripten 6.0.11 | Both acceptance programs built with exceptions and ran in Node 24.22.3. The unoptimized Wasm modules were 655,904 and 622,315 bytes respectively, excluding JavaScript loaders. No browser execution. |
| Properties and sanitizers | 512 deterministic generated trees. 7 seeds and 2,800 mutations through the fuzzer entry. GCC ASan and UBSan with leak detection passed all 12 unit programs, property, the 4 GiB offset probe, smoke and [200,000 seeded comparisons](source/test/external/README.md) of the event reader with both index modes. No extended coverage-guided run. |
| Peer comparison | Common ASCII encodings round-tripped identically for all four implementations in 60 cases. [Nine boundary observations](measurements/differential.json) are separate. Local KRPC, torrent, metadata, BEP 44 and Pkarr fixtures do not establish live peer interoperability. |
| Reader compatibility | The [cross-version comparison](measurements/stream-parity.txt) produced byte-identical traces from the two readers across 415,048 scenarios with both policies, limits, pauses, callback errors and resets. |
| Allocation | Native counter and failure injection on a selected fixture, both exception builds for the counter. With exceptions, each simulated PMR allocation failure was recoverable on that fixture. No blanket allocator guarantee. |
| Documentation | The WebCPP Doc Comment checker and clang-format returned zero on all 36 headers. This is distinct from generating MrDocs or completing full project lint. |

The native matrix is one XML lane with two exception settings. Native b2 ran
with `-a` and the superproject XML report evaluated each build. The optional
adapter test used actual Codecs and Secure headers. Portable checks neither
exercise every toolchain nor establish arbitrary protocol conformance.

## Measurements

Read the [view and DOM comparison](source/bench/README.md),
[changes to both readers](source/bench/OPTIMIZATION.md),
[WebTorrent measurement](source/bench/WEBTORRENT.md) and
[WASI Preview 2 results](measurements/wasi/README.md). The native
comparison rotates library order over nine rounds. The peer binaries
retain their recorded hashes. The WebCPP binaries were rebuilt from
the revised source. A separate ten-round experiment alternates the
previous and current WebCPP binaries on the same CPU. Each study checks
allocation counts and peaks across all runs.

The strict dynamic view used 12 bytes per token on these inputs, with
spare capacity and transient overlap during growth. The ping requested
192 heap bytes. The 256-key case peaked at 18,432 bytes. Each peak fell
by 40% relative to the previous version. Fixed records use 40 bytes
on x86-64 and 20 on wasm32. The fixed index, single-field selection
and event counter made no observed allocation requests in their tests.
The single-field reader checks the entire document before returning
the borrowed encoding. The [Linux offset probe](source/test/external/README.md)
checked a nonminimal length above 4 GiB in both index modes. Tests also
cover the size and child-count limits of the packed representation.

For the 262,219-byte input in 64-byte fragments, the native incremental
DOM went from 28 allocation calls to 8 and from 601,132 peak requested
bytes to 262,814. In wasm32 the revised read used 9 calls and 262,495
bytes. A [fragment-size sweep and one-field lookup study](measurements/workloads/native.csv)
add 13 native workloads and [117 individual results](measurements/workloads/rounds.csv).
The [same extra workloads](measurements/wasi/workloads.csv) ran on WASIp2.
The separate [software CPU profile](measurements/cpu/README.md) records
where both revisions spent samples. Hardware counters were unavailable.

Batching, warmups, instrumentation and exclusions are documented with
the data. JavaScript results use retained memory after collection.
The introduction program compiled and produced the documented output
on native GCC.

## How to resume

1. Follow [the native instructions](source/README.md) in a fresh output
   directory. Keep [the superproject revision](https://github.com/webcpporg/webcpp/tree/fe6c56028143a4901e2781f652287047a20e6b9e)
   and [proposal baseline](https://github.com/webcpporg/proposals/tree/9c981c476576d7836634c1f07045cd80649f94dc)
   recorded until an intentional update.
2. Repeat [the peer comparison](source/test/external/README.md). Run
   [the benchmark](source/bench/README.md) on the requested target and
   preserve the command, measurements and failures.
3. For Emscripten, from `source` with the pinned SDK active and the Config
   and Boost include variables set, use the following Node command loop.

```sh
for name in contract interop; do
    em++ -std=c++20 -Wall -Wextra -Wpedantic -Werror -fexceptions \
        -sSTACK_SIZE=2097152 -sALLOW_MEMORY_GROWTH=1 -sENVIRONMENT=node \
        -Iinclude -I"$CONFIG_INCLUDE" -I"$BOOST_INCLUDE" \
        "test/acceptance/$name.cpp" -o "$name.js" && node "$name.js"
done
```

4. For the WASIp2 debug suite, use the build root created by `verify.py`.
   Put Wasmtime on the path and use the same SDK as in the [direct runs](measurements/wasi/README.md).
   With `WASI_SDK` set to that SDK and `BOOST_ROOT` set to the extracted Boost tree,
   run these commands in that build root.

```sh
export RAYON_NUM_THREADS=1
cat user-config.jam - > wasi-config.jam <<EOF
local wasi-sdk = "$WASI_SDK" ;
modules.poke : WASI_SDK : \$(wasi-sdk) ;
using clang : wasip2 : \$(wasi-sdk)/bin/clang++
  : <cflags>--target=wasm32-wasip2 <cxxflags>--target=wasm32-wasip2
    <linkflags>--target=wasm32-wasip2
    <archiver>\$(wasi-sdk)/bin/llvm-ar <ranlib>\$(wasi-sdk)/bin/llvm-ranlib ;
EOF
"$BOOST_ROOT/b2" --user-config=./wasi-config.jam -sBOOST_SOURCE="$BOOST_ROOT" \
    -a -j4 --dump-tests --build-dir=bin/p2 --out-xml=wasip2.xml \
    toolset=clang-wasip2 testing.launcher=wasmtime libs/bencode/test libs/bencode/example
python3 tools/report/report.py --lane native=native.xml --lane wasip2=wasip2.xml --out matrix
```

5. Review the uncommitted changes and [the plan](plan.md) before accepting
   or importing anything. Keep the repository and release decisions separate
   from these test outcomes.
