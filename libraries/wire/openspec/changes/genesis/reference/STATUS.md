# Wire reference status

20 December 2026. Draft on `wire/work`. The [reference](source/) holds the core headers, the core tests
(schema, events, storage, output, projection, forwarding and each header alone), seven compiled examples, the
documentation page and the cross-format conformance suite (`test/conformance`).

## Integrated qualification on 20 December 2026

Wire tree `bb34ab5e485fdf833f49746166bfde171c052666` and
[Data Formats](../../../../../data_formats/openspec/changes/genesis/reference/STATUS.md)
were tested together at
[`b47733ca`](https://github.com/webcpporg/proposals/commit/b47733ca09cbf419ec3107c7f2611cd212b5303e)
with WebCPP `16a373ab`, Codecs `7378a830`, Boost 1.93.0 and C++23.
The core and conformance projects ran with exceptions on and off.

| Platform group | Core test registrations | Conformance | Examples |
|---|---:|---:|---:|
| Apple Clang 21, Linux GCC 14.2, Linux Clang 18.1, MSVC 14.5 x64 Debug | 24 | 16 | 7 |
| WASIp2, WASIp3, Emscripten 6.0.11 | 24 | 16 | 7 |

Each cell counts passing registrations per platform and mode. The core
column includes compile checks. Chrome for Testing 155.0.8059.39 and
Firefox 148.0.2 revision 1511 each passed 22 portable test programs
including conformance and seven examples per mode. All 22 registered
Wire contracts passed across nine platforms and both modes, giving
396 executable verdicts. Several contracts share a program.

The Apple sanitizer replay passed. The four documentation gates passed.
The selected Apple lint checks passed. Full Linux lint and isolated
release measurements require separate verdicts. The current matrix uses
MSVC 14.5. The earlier 14.3 language probes are separate.

## Bounded output

The core exposes the remaining span capacity and a nonmutating group
check for span and counting sinks. The direct output tests exercise
exact fit, refusal, preservation of bytes and position, count overflow,
explicit reference template arguments and an unrestricted append sink.
Apple Clang 21 passed the focused test in both exception modes. The
earlier integrated runs below qualify their recorded revisions only.

## Interrupted planning and input recovery

On the reference at `3d9f2209`, a client interrupted the first planning
operation after it changed the encoder. The next read planned again,
returned three bytes and reported completion. With the shared guard,
the client observed one planning call, no writes and no bytes before
reset. The original exception propagated. Subsequent reads reported
the binding's invalid state. A fresh source succeeded after reset.

The [output tests](source/test/output_contracts.cpp) cover interruption
and recovery. The [input tests](source/test/input_contracts.cpp) verify
the next root survives a completed reader's refusal. With exceptions
enabled they also check interrupted root and mapped value construction.
Both test programs and their focused lint checks passed on Apple Clang
21 and the pinned lint toolchain respectively in both modes. The integrated
builds above include both tests. Release measurements remain pending.

## Contract qualification

At `e2decbc2`, complete names are matched in the input buffer during the
callback. The fragmented path still retains a bounded prefix and validates
the entire key when requested. A rejected key prevents early publication.
The comparison against `fa1d95b5` covered 7,900 readers and 115,742 events
per revision and exception mode using Apple Clang 21 with ASan and UBSan.
The two builds produced the same results for every checked input.
The timing comparison requires an idle host.

An initial refusal no longer marks output traversal complete. Both sequence
input specializations now reject publication without an active element.
Direct tests use a permissive fragment writer, a binding with canonical
keys and a rejecting key validator. The Apple Clang mutation selection
for Wire and the six components detected all 16 changes per mode, including
the three key and fragment regressions. Coverage was selective.

At `ba45836b`, all 20 portable Wire tests and seven examples passed in both
modes on Chrome for Testing 155.0.8059.39 and Firefox 148.0.2 revision
1511. That run predates the two additional direct test programs.
The four documentation checks passed at `e2decbc2` and again at `07fa34c5`,
which changed only a changelog entry.

## Unified component work

The conformance targets now select components of the single Data Formats library.
Focused Apple Clang and WASIp2 runs passed in both exception modes for fragmented
MessagePack and CBOR forwarding, field headers, sticky cursor errors, 64-bit positions,
key diagnostics, nested storage reuse, optimized UBJSON containers and source constraints.
Non-preferred CBOR heads are refused. The event layout and affected template signatures
changed. Rebuild consumers. The full matrix below predates the integrated tree.

## Unified qualification snapshots

The Apple Clang 21 run at `88fa95b` passed 36 registrations and seven example
transcripts per exception setting. That total includes 16 cross-format
conformance registrations. The four documentation gates passed at the same revision. This run
used WebCPP `16a373ab9ceb012fd4167529ba007802ad18da2e`, Boost 1.93.0,
Codecs `ccb2035`, Config `a0a2954`, Secure `2bb3cb1` and Document `e435ca9`.

A new test exposed an assignment requirement on nested input states. The fix
at `fbe22d8` constructs fresh state in place and stages compatible elements
with the container allocator. Focused `events` and Data Formats `reuse` passed
on Apple Clang 21, GCC 14 and Clang 18 on Linux, WASIp2, WASIp3 and Emscripten
with and without exceptions. These runs do not establish final matrix coverage.

Both MSVC 14.3 and 14.5 compiled the C++23 lambda and preprocessor probes in
both modes. The current integrated run used MSVC 14.5.

## Cross-format follow-up

The integration sources at `7de0615` passed all four documentation stages
and the 11 Wire translation units in the macOS lint run. The widened tests
use a CSV event at 2^32 + 17 and a MessagePack window whose consumer supplies
an absolute position. The tests exercise crossing the boundary on wasm32
without constructing a multi-gigabyte input. They also forward optimized
UBJSON containers to a count-only MessagePack writer and reject definite
fragments without a count in both CBOR and MessagePack. The focused set
passed seven registrations per mode on Apple Clang and WASIp2. The two
conformance programs passed in both modes on Linux GCC 14.

The C++23 language probes are independent of the full Windows suite.

## Historical qualification before consolidation

### Core tests and examples

`b2 -a exception-handling=on,off libs/wire/test libs/wire/example`, each lane in a new overlay.
Tests are the 20 registrations of `test/Jamfile` (three programs and 17 headers alone);
examples are the seven programs of `example/Jamfile`, each run and compared with its
`.expected`.

| Lane | Tests on | Tests off | Examples on | Examples off |
|---|---:|---:|---:|---:|
| Apple Clang 21.0.0, macOS SDK, arm64 | 20/20 | 20/20 | 7/7 | 7/7 |
| GCC 14.2, Linux arm64 (container) | 20/20 | 20/20 | 7/7 | 7/7 |
| Clang 18.1, Linux arm64 (container) | 20/20 | 20/20 | 7/7 | 7/7 |
| WASIp2, wasi-sdk 34.0 (Clang 23.1.0), Wasmtime 47.0.3 | 20/20 | 20/20 | 7/7 | 7/7 |
| WASIp3, wasi-sdk 34.0 (Clang 23.1.0), Wasmtime 47.0.3 | 20/20 | 20/20 | 7/7 | 7/7 |
| Emscripten 6.0.11, Node | 20/20 | 20/20 | 7/7 | 7/7 |

### Conformance suite

`b2 -a exception-handling=on,off libs/wire/test/conformance` with Bencode, MessagePack, BSON,
UBJSON and CSV from this proposal repository and CBOR from its Wire integration branch: 16/16
registrations with exceptions on and 16/16 off on Apple Clang. The other lanes of the suite
were qualified when it was merged and are not repeated here.

### Documentation

`b2 libs/wire/doc` passes on a checkout of the library that is its own git repository:
doc-check, the strict reference (MrDocs 2026.9.29, every warning an error, then
`doc_comments.py`), the conversion and the check of the rendered page.

### Lint

clang-format and clang-tidy of wasi-sdk 34 (Clang 23.1.0), over the compilation database of
`tools/lint/compile_commands.py` (the tests, the examples and the aggregate of every header,
each with and without exceptions), with the configuration CI finds for each file: no finding
in Wire. The superproject's `libs/config/include/webcpp/config.hpp` reports three
`readability-use-concise-preprocessor-directives` findings in every translation unit; that
file belongs to the config library, whose pending change fixes them. The pattern rules of
`tools/lint/rules.py` and `tools/lint/lint.sh` pass on every file of the library.

## Remaining checks

Finish the full Linux lint audit and the performance comparisons on an idle
host. Repeat the checks if any exported source or dependency changes.
The earlier MSVC 14.3 language probes are separate from this release matrix.
Counts above are executions of registrations, including compile-only checks.
