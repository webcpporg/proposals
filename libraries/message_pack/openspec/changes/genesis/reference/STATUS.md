# message_pack reference status

19 December 2026. Local draft. The [reference](source/) holds the recognizer, the push parser,
the cursor, the views, the encoder, the timestamp helpers, the Wire binding with `parse_into`,
`parser_for`, projection, the pull serializer and `serialize`, the bridge, the optional Codecs
format, five compiled examples, the documentation and a release benchmark. The organization has
not accepted or published this proposal.

## Lanes

Each lane built and ran `libs/message_pack/test` and `libs/message_pack/example` in a fresh
isolated overlay of the pinned superproject with Boost 1.93.0, debug variant, both exception
modes. Counts are passed over applicable test registrations per mode; the allocation test is
native only. The five examples run and compare their transcripts in both modes.

| Lane | Exceptions on | Exceptions off | Examples |
|---|---:|---:|---:|
| Apple Clang 21.0.0, Xcode SDK 27.3, arm64 | 58/58 | 59/59 | 10/10 |
| GCC 14.2, Linux arm64 (Docker) | 58/58 | 59/59 | 10/10 |
| WASIp2, wasi-sdk 34.0 (Clang 23.1.0), Wasmtime 47.0.3 | 57/57 | 58/58 | 10/10 |
| Emscripten 6.0.11, Node 26.13.0 | 57/57 | 58/58 | 10/10 |
| Clang 18.1, Linux arm64 (Docker) | 52/58 | 53/59 | 6/10 |
| Clang 18.1, Linux arm64, Wire with the one-line change of design O8 | 58/58 | 59/59 | 10/10 |

On Clang 18 with the unchanged Wire reference, the compiler crashes in code generation for
`wire::detail::input_state` (its `[[no_unique_address]] std::monostate` member) in every target
that reads typed values: the tests `mapping`, `serializer`, `property`, `codecs`, `fuzz_mapping`
and `fuzz_mapping_smoke`, and the examples `manifest` and `codecs`. Removing that one attribute in
Wire, in a copy outside this tree, makes the whole suite pass. The library does not specialize
Wire's internals to avoid the crash.

The documentation (Asciidoctor pages, compiled example includes and the strict MrDocs reference)
builds with Apple Clang and passes its rendered check.

## Other checks

- AddressSanitizer and UndefinedBehaviorSanitizer scratch builds (Apple Clang) of `mapping`,
  `serializer`, `bridge`, `property`, `codecs`, `normative`, `views` and the mapping fuzz replay:
  no finding. The core stage ran the same for its tests.
- libFuzzer (Homebrew LLVM 23.1.2, AddressSanitizer and UndefinedBehaviorSanitizer, seed 1) on
  `test/fuzz_mapping.cpp` for 121 s: 7,722,663 executions, no failure. The core stage ran the
  decoder and encoder targets the same way.
- Every C++ file is formatted with the pinned wasi-sdk clang-format 23.1.0; the em dash, the
  banned word, absolute paths, licence notices, bare `throw` in headers, Jam comment widths and
  the include boundaries were checked with local scripts, not with the superproject's lint.
- `openspec validate --all --strict --no-interactive` with the pinned OpenSpec 1.10.0 passes.

## Benchmark

`source/bench/README.md` holds the release measurements (`-O3 -DNDEBUG`, Apple Clang 21, this
Mac, 2026-12-19). Linux and WebAssembly timings were not measured.

## Not run

WASIp3, MSVC, browsers, the superproject's lint (it needs the library checked out in a
superproject work tree), hosted CI. The Wire changes proposed in design O1 to O3 and O8 wait for
the Wire owner.
