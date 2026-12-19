# Wire reference status

19 December 2026. Local draft. The [reference](source/) holds the core headers, the core tests
(`schema`, `events`, `hardening`, every header alone), seven compiled examples, the
documentation page and the cross-format conformance suite (`test/conformance`).

## Unified component work

The conformance targets now select components of the single Data Formats library.
Focused Apple Clang and WASIp2 runs passed in both exception modes for fragmented
MessagePack and CBOR forwarding, field headers, sticky cursor errors, 64-bit positions,
key diagnostics, nested storage reuse, optimized UBJSON containers and source constraints.
Non-preferred CBOR heads are refused. The event layout and affected template signatures
changed. Rebuild consumers. The full matrix below predates the integrated tree.

## Core tests and examples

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

## Conformance suite

`b2 -a exception-handling=on,off libs/wire/test/conformance` with Bencode, MessagePack, BSON,
UBJSON and CSV from this proposal repository and CBOR from its Wire integration branch: 16/16
registrations with exceptions on and 16/16 off on Apple Clang. The other lanes of the suite
were qualified when it was merged and are not repeated here.

## Documentation

`b2 libs/wire/doc` passes on a checkout of the library that is its own git repository:
doc-check, the strict reference (MrDocs 2026.9.29, every warning an error, then
`doc_comments.py`), the conversion and the check of the rendered page.

## Lint

clang-format and clang-tidy of wasi-sdk 34 (Clang 23.1.0), over the compilation database of
`tools/lint/compile_commands.py` (the tests, the examples and the aggregate of every header,
each with and without exceptions), with the configuration CI finds for each file: no finding
in Wire. The superproject's `libs/config/include/webcpp/config.hpp` reports three
`readability-use-concise-preprocessor-directives` findings in every translation unit; that
file belongs to the config library, whose pending change fixes them. The pattern rules of
`tools/lint/rules.py` and `tools/lint/lint.sh` pass on every file of the library.

## Pending

MSVC, Chrome and Firefox, and benchmarks. Counts are executions of registrations, not
scenarios.
