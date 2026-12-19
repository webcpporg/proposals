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
| Apple Clang 21.0.0, Xcode SDK 27.3, arm64 | 63/63 | 64/64 | 10/10 |
| GCC 14.2, Linux arm64 (Docker) | 63/63 | 64/64 | 10/10 |
| WASIp2, wasi-sdk 34.0 (Clang 23.1.0), Wasmtime 47.0.3 | 62/62 | 63/63 | 10/10 |
| Emscripten 6.0.11, Node 26.13.0 | 62/62 | 63/63 | 10/10 |
| Clang 18.1, Linux arm64 (Docker) | 57/63 | 58/64 | 6/10 |
| Clang 18.1, Linux arm64, Wire with the one-line change of design O8 | 63/63 | 64/64 | 10/10 |

Every negative compile test fails for the reason its first comment states, on Apple Clang and
GCC 14 alike (checked in the build logs).

On Clang 18 with the unchanged Wire reference, the compiler crashes in code generation for
`wire::detail::input_state` (its `[[no_unique_address]] std::monostate` member) in every target
that reads typed values: the tests `mapping`, `serializer`, `property`, `codecs`, `fuzz_mapping`
and `fuzz_mapping_smoke`, and the examples `manifest` and `codecs`. Removing that one attribute in
Wire, in a copy outside this tree, makes the whole suite pass. The library does not specialize
Wire's internals to avoid the crash.

The documentation (Asciidoctor pages, compiled example includes and the strict MrDocs reference)
builds with Apple Clang and passes its rendered check.

## Other checks

- AddressSanitizer and UndefinedBehaviorSanitizer scratch builds (Apple Clang, `-O1`,
  `-fno-sanitize-recover=all`) of `mapping`, `serializer`, `bridge`, `property`, `codecs`, `views`
  and the mapping fuzz replay with exceptions on and off, and of `streaming`, `cursor` and
  `normative` with exceptions on: no finding. The core stage ran the same for its tests.
- libFuzzer (Homebrew LLVM 23.1.2, AddressSanitizer and UndefinedBehaviorSanitizer, seed 7,
  inputs up to 512 bytes) on `test/fuzz_mapping.cpp`, which checks both timestamp policies, for
  121 s: 9,280,111 executions, no failure. The core stage ran the decoder and encoder targets the
  same way.
- The independent review of the integration stage reported a projection reservation sized from a
  declared count, unsized sources refused only at run time, a typed timestamp refused when cut by
  fragmented input under the opaque policy, `parse_view(input)->root()` compiling and dangling,
  record names unchecked as UTF-8, an error-domain statement broader than the code, and text
  fragments from another producer truncated silently. Each is fixed and tested; design D5, D11,
  D12, D15 and the Risks section record the decisions.
- Every C++ file is formatted with the pinned wasi-sdk clang-format 23.1.0; the em dash, the
  banned word, absolute paths, licence notices, bare `throw` in headers, Jam comment widths and
  the include boundaries were checked with local scripts, not with the superproject's lint.
- `openspec validate --all --strict --no-interactive` with the pinned OpenSpec 1.10.0 passes.
- The repository README lists this proposal as `tools/proposals.py readme` writes it.
  `tools/proposals.py check` still reports two problems that belong to the Wire proposal of the
  same branch: its `.openspec.yaml` has no `webcpp` metadata and the README has no row for it.

## Benchmark

`source/bench/README.md` holds the release measurements (`-O3 -DNDEBUG`, Apple Clang 21, this
Mac, 2026-12-19). A second release run after the review fixes, on a loaded machine (load average
about 9), agreed with them within 4 % for every operation the fixes touch (projection, the
serializer, typed parsing) and within 8 % elsewhere, so the published figures stand. Linux and
WebAssembly timings were not measured.

## Not run

WASIp3, MSVC, browsers, the superproject's lint (it needs the library checked out in a
superproject work tree), hosted CI. The Wire changes proposed in design O1 to O3 and O8 wait for
the Wire owner.
