# Wire reference status

19 December 2026. Draft on `wire/work`. The [reference](source/) holds the core headers, the core tests
(`schema`, `events`, `hardening`, every header alone), seven compiled examples, the
documentation page and the cross-format conformance suite (`test/conformance`).

## Unified component work

The conformance targets now select components of the single Data Formats library.
Focused Apple Clang and WASIp2 runs passed in both exception modes for fragmented
MessagePack and CBOR forwarding, field headers, sticky cursor errors, 64-bit positions,
key diagnostics, nested storage reuse, optimized UBJSON containers and source constraints.
Non-preferred CBOR heads are refused. The event layout and affected template signatures
changed. Rebuild consumers. The full matrix below predates the integrated tree.

## Unified qualification snapshots

The Apple Clang 21 run at `88fa95b` passed 36 registrations and seven example
transcripts per exception setting. The registrations include the 16 cross-format
programs. The four documentation gates passed at the same revision. This run
used WebCPP `16a373ab9ceb012fd4167529ba007802ad18da2e`, Boost 1.93.0,
Codecs `ccb2035`, Config `a0a2954`, Secure `2bb3cb1` and Document `e435ca9`.

A new test exposed an assignment requirement on nested input states. The fix
at `fbe22d8` constructs fresh state in place and stages compatible elements
with the container allocator. Focused `events` and Data Formats `reuse` passed
on Apple Clang 21, GCC 14 and Clang 18 on Linux, WASIp2, WASIp3 and Emscripten
with and without exceptions. These runs do not establish final matrix coverage.

Both MSVC 14.3 and 14.5 compiled the C++23 lambda and preprocessor probes in
both modes. The separate full Windows build still needs a final verdict.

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

The C++23 language probes are independent of the full Windows suite. Final
qualification remains open while the platform-specific builds run.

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

Repeat qualification at the release revisions, including both MSVC toolsets, Chrome,
Firefox, sanitizers, the full lint and performance comparisons on an idle host.
Counts above are executions of registrations, including compile-only checks.
