# Historical owning reference

Updated 17 December 2026. This Genesis is proposed for review. The initial
reference and measurements are in `34c7d63`. Commit `0a7479b` adds the
benchmark replay and executable B18 reporting tests. Commit `5b10cbb`
records the public metadata corpus and initial API documentation corrections.
The Emscripten view test gets its own memory growth setting in `bbbf0d3`.
The latest production headers and allocator test are in `1bd22d9`.
Commit `2ea8c75` ties the guide to the compiled examples and API.
Commit `7dc9184` records the eight b2 configurations, the browser runs,
static analysis and targeted checks.
The branch carries the reference. Maintainer acceptance, ownership of a
separate library repository, upstream CI and a release are still open.

### State by implementation task

| Task | Committed work and evidence | Remaining decision or work |
|---|---|---|
| 1. Contract | B01-B17 bind Gherkin steps to C++ programs. B18 executes Python tests for incomplete and mixed platform reports. | Review semantics and the D9 naming exception with maintainers. |
| 2. Foundations | Strict grammar, resource controls, EOF, pause and resume, diagnostics and negative compilation. | Extend the corpus when new workloads appear. |
| 3. Consumers | Ordered DOM, allocation failures, stable input, exact slices, indexing and materialization. [Measured budgets](measurements/qualification/corpus/README.md) inform D14. | Review workloads with thousands of files before widening the limits. |
| 4. Output | Counting, fixed and incremental output, sinks, STL conversions and parity on the actual Codecs bridge. | D9 leaves the acceptance of the two DOM names to maintainers. |
| 5. Qualification | [Results by configuration](measurements/qualification/README.md), metadata, compiler diagnostics and peer measurements. | Repeat timings on a dedicated idle host with matching validation profiles. |
| 6. Integration | The reference was compiled in a separate superproject layout and the API pages were generated locally. | Confirm ownership. Import the library, register its targets and submodule, publish the documentation and verify both main branches. |

Behavioral tests preceded the respective reference algorithms. The initial
foundation, writer and DOM parser builds exposed missing headers. Those
failures established the initial build boundary only. Subsequent regression
checks identified embedded NUL truncation in array-to-view and key overloads.
The corrected overloads exclude only a final terminator. The executed
programs check bytes and values through public interfaces.

A broader debug run also exposed a failure after the assertions in `unit_dom`.
At 256 levels the recursive destruction path exhausted the wasm32 stack.
The current tree uses iterative teardown, copy and equality. The extended
regression exercises arrays, mixed containers, replacement, structural equality
and destruction at that depth without changing the WASI stack size. A PMR
construction regression during the change was corrected by passing an
allocator-aware value to the backing vector instead of a second allocator.

Native Clang also exposed a default argument that attempted to create a
Boost.Interprocess allocator without its required segment manager. A
portable test with an allocator that deletes its default constructor
reproduced the issue in type traits. The five owning types now make their
zero-argument constructors conditional on `std::default_initializable<A>`.
Explicitly supplied storage works in either case. GCC 14 and native
Clang 24 passed the revised allocator test with exceptions on and off.
The Interprocess remap runs only with exceptions, and the portable
compile-time contract runs in both modes. The [regression](source/test/unit/dom_allocator.cpp)
is part of the platform suite.

### C++23 and Boost 1.93.0

The current [native verification](source/README.md) uses the C++23 WebCPP
superproject with Boost 1.93.0. OpenSpec strict validation and the
[B01-B18 checks](trace.py) passed locally. With GCC 14.2 on Linux x86-64
the C++23 [comparison probes](research/probes/README.md) for libtorrent
2.1.3 and fbdtemme 1.0.1 matched their recorded outputs byte for byte.
The WebTorrent 4.0.1 probe matched on Node.js 24.22.3.

Boost.Container 1.93 exposed an incomplete type in the PMR object.
After the [D6 storage change](../design.md), a clean GCC 14.2 debug build
passed the complete native suite. The WebCPP report accepted all 83 targets
in both exception modes. The 166 executions cover 41 positive compilation
checks, 10 expected compilation failures, 16 executable tests and 16 examples
per mode, including the acceptance contract and the allocator regression.
Clang 19.1.7 also passed the allocator regression with exceptions enabled.
The [guide driver](measurements/qualification/guide.cpp), including the
Codecs round trip, produced identical output with exceptions enabled and
disabled under Clang 19.1.7. The [bounded-memory example](source/example/12_memory.cpp)
matched its expected output under Clang without exceptions.

The four [benchmark drivers](source/bench/build.sh) each ran in timing
and heap-counting modes. The [map comparison](research/map-study/README.md)
also completed all 600 samples. These are targeted migration checks.
The full platform matrix and the performance measurements below remain
the original results.

### Original qualification results

The following results and recorded timings use the toolchains of the original
review. The current build and replay commands target C++23 and Boost 1.93.0.

| Check | Outcome and scope |
|---|---|
| OpenSpec 1.10.0 | Strict validation in 21 roots, 47 active changes or specifications, zero failures. Generated proposal index, 52 entries with zero problems. All 18 proposal-tool tests passed. |
| Native GCC 14.2, Linux x86-64 | b2 debug, C++20, Boost 1.92.0, exceptions on and off. WebCPP report passed. 83 entries per configuration comprising 36 standalone headers, 5 compile contracts, 10 expected compilation failures, 16 runtime programs and 16 examples with expected output. |
| WASIp2 and WASIp3 | Each target passed all 82 applicable b2 entries in each exception configuration. The [WASI record](measurements/qualification/wasi.md) includes the first compiler failure and the clean repeat. |
| WASI startup and timing | The [direct compiler runs](measurements/wasi/README.md) use Wasmtime 50.0.1 with WASI SDK 34.0. Timings and coverage of the b2 suite are separate. |
| Emscripten 6.0.11 | [Node.js and Chromium](measurements/qualification/ems/README.md) passed in both exception modes. Node ran the 82 b2 checks per mode. Chromium ran the 31 executable cases per mode. Only the view boundary program needed heap growth in Node. |
| Properties and sanitizers | The property suite covers 512 trees. Seven seeds and 2,800 mutations run through the smoke test. ASan and UBSan with leak detection passed the existing twelve unit programs, property, offset probe, smoke and [200,000 reader comparisons](source/test/external/README.md). The [extended grammar campaign](measurements/qualification/README.md#sustained-grammar-based-fuzzing) added 2,000,000 generated documents and 8,716,560 writes. |
| Real metadata | The [pinned corpus](measurements/qualification/corpus/README.md) covers 40 published torrents and ten upstream test files. All 40 and nine fixtures round-tripped. A deliberate depth test met the configured limit at offset 307. |
| Peer comparison | Common ASCII encodings round-tripped identically for all four implementations in 60 cases. [Nine boundary observations](measurements/differential.json) are separate. Local KRPC, torrent, metadata, BEP 44 and Pkarr fixtures do not establish live peer interoperability. |
| Reader compatibility | The [cross-version comparison](measurements/stream-parity.txt) produced byte-identical traces from the two readers across 415,048 scenarios with both policies, limits, pauses, callback errors and resets. |
| Allocation | Native counter and failure injection on a selected fixture, both exception builds for the counter. With exceptions, each simulated PMR allocation failure was recoverable on that fixture. No blanket allocator guarantee. |
| Documentation | [MrDocs and the project checks](measurements/qualification/mrdocs.md) passed on all 36 headers. The local API page has 447 sections and 2,352 verified internal links. The guide and README passed the complete documentation check. The seven additional snippets ran with and without exceptions. |
| Lint | [WebCPP lint results](measurements/qualification/lint.md). Clang-tidy reported 896 distinct findings across headers (431), tests (408) and examples (57). The [additional probe](measurements/qualification/triage.md) passed. Resolve the findings before merging the implementation. |

The native matrix is one XML lane with two exception settings. Native b2 ran
with `-a` and the superproject XML report evaluated each build. The optional
adapter test used actual Codecs and Secure headers. Portable checks neither
exercise every toolchain nor establish arbitrary protocol conformance.

### Measurements

Read the [view and DOM comparison](source/bench/README.md),
[changes to both readers](source/bench/OPTIMIZATION.md),
[WebTorrent measurement](source/bench/WEBTORRENT.md) and
[WASI Preview 2 results](measurements/wasi/README.md). The native
comparison rotates library order over nine rounds. The peer binaries
retain their recorded hashes. Both WebCPP versions can be [rebuilt and verified](source/bench/OPTIMIZATION.md#method)
from the inputs at `34c7d63`. The same toolchain reproduced all four
executable hashes. Rebuilding both native drivers against the revised
headers in `1bd22d9` also reproduced the recorded post-optimization
digests. A separate ten-round experiment alternates the two measured
WebCPP versions on the same CPU. Each study checks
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

### How to resume

1. Follow [the native instructions](source/README.md) in a fresh output
   directory using the [superproject revision](https://github.com/webcpporg/webcpp/tree/fe6c56028143a4901e2781f652287047a20e6b9e).
   The proposal changes start at [the review base](https://github.com/webcpporg/proposals/tree/9c981c476576d7836634c1f07045cd80649f94dc).
2. Repeat [qualification](measurements/qualification/README.md) and the
   [peer comparison](source/test/external/README.md). Retain XML, failing
   diagnostics and the commands for each target. Recheck timing on a
   dedicated host before drawing conclusions about small differences.
3. Resolve [the review questions](../design.md#open-questions) and the
   remaining items in [the plan](plan.md). Integrate only after the
   project decision. Track the implementation and release separately.
