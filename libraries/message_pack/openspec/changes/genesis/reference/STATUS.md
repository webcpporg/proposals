# message_pack reference status

> **Migration input.** The [unified Data Formats proposal](../../../../../data_formats/openspec/changes/genesis/proposal.md)
> now owns this component. This record preserves the standalone prototype, its
> original API and its qualification history. New consumers use
> `webcpp::data_formats::message_pack` and the optional Codecs adapter.

19 December 2026. Local draft. The [reference](source/) holds the recognizer, the push parser,
the cursor, the views, the encoder, the timestamp helpers, the Wire binding with `parse_into`,
`parser_for`, projection, the pull serializer and `serialize`, the bridge, the optional Codecs
format, five compiled examples, the documentation and a release benchmark. The organization has
not accepted or published this proposal.

## Lanes

Each lane built and ran `libs/message_pack/test` and `libs/message_pack/example` in a fresh
isolated overlay of the pinned superproject with Boost 1.93.0, the Wire core of `9fd6ce9` and the
Config and Secure headers of their `#elifdef` lint patches, debug variant, both exception modes,
on the sources of `c6bbee0`. Counts are passed over applicable test registrations per mode; the
allocation test is native only. The five examples run and compare their transcripts in both
modes.

| Lane | Exceptions on | Exceptions off | Examples |
|---|---:|---:|---:|
| Apple Clang 21.0.0, Xcode SDK 27.3, arm64 | 63/63 | 64/64 | 10/10 |
| GCC 14.2, Linux arm64 (Docker) | 63/63 | 64/64 | 10/10 |
| Clang 18.1, Linux arm64 (Docker) | 63/63 | 64/64 | 10/10 |
| WASIp2, wasi-sdk 34.0 (Clang 23.1.0), Wasmtime 47.0.3 | 62/62 | 63/63 | 10/10 |
| Emscripten 6.0.11, Node 26.13.0 | 62/62 | 63/63 | 10/10 |

Every negative compile test fails for the reason its first comment states, on Apple Clang and
GCC 14 alike (checked in the build logs).

Clang 18 passes now that the Wire core carries the one-line change of design O8: it no longer
declares `wire::detail::input_state`'s member with `[[no_unique_address]]`, whose code generation
crashed in every target that reads typed values.

The documentation (Asciidoctor pages, compiled example includes and the strict MrDocs reference)
builds with Apple Clang at `c6bbee0` and passes its documentation and rendered checks.

## MSVC

The organization's MSVC lane (MSVC 14.3 and 14.5, x64 debug, `/W4 /WX`, `/std:c++23preview`,
`/MDd` with the default `_ITERATOR_DEBUG_LEVEL=2`, source code page 1252, Boost 1.93.0, both
exception modes) ran this reference at `15916e6`, before the lint qualification. It reported four
findings, fixed here:

- `test/allocation.cpp` did not compile: MSVC has no `std::aligned_alloc`. The replaced aligned
  operators take memory from `_aligned_malloc` and return it with `_aligned_free` on Windows, as
  Bencode's test does.
- A library defect: a document over caller records and an encoder over an `encoder_workspace`
  constructed `std::pmr` vectors over `null_memory_resource()`. A debug MSVC STL allocates
  bookkeeping through the allocator of every standard container it constructs or moves, so the refusal
  inside each `noexcept` constructor called `std::terminate`. The `views` and `encoder` tests ended with
  status 3 and `quick_start` exited 3 at its caller-storage `parse_view`. A document now keeps
  owned records in a variant that holds no container for caller storage; the index builder
  creates its vector with the first record and the encoder its key vector with the first key byte
  it retains. The `views` and `encoder` tests install a counter of every block as the default
  resource and find none for caller records, a workspace or the general profile, moves included.
- `test/views.cpp` (a moved document raised the requests from 5 to 6) and `test/mapping.cpp` (the
  largest request of a direct parse was 16 instead of 0) counted that bookkeeping.
  [`test/support/bookkeeping.hpp`](source/test/support/bookkeeping.hpp) measures it as the tests
  of Codecs, Document and Trystero do, and both resources leave it out; other standard libraries
  allocate no such block, so their counts are unchanged.
- `example/extensions.cpp` failed on C4456: the time point of the last timestamp was named like
  the extension payload. It is now `instant`.

Further instances of the same patterns, found by searching the library:

- The eager vectors had two more effects: a view build refused before its first record (a hostile
  claim) and an encoder that retains no key each constructed a container over their resource.
  Neither does now, and `views` checks that a refused claim takes no block from its resource.
- `test/allocation.cpp` saw the default resource only through the replaced operator new, which a
  `/MDd` program does not reach (the resource lives in the runtime DLL), so the encoder's and
  `parse_view`'s default resource went uncounted. Each measured operation now also runs with a
  counter of every block installed as the default resource. Its hostile claim was traced through
  `by_cursor`, whose standard containers the replaced operator new does count under MSVC (3
  blocks with cl 19.44); the test steps the cursor itself.
- With MSVC 14.3 in x64 debug mode and exceptions enabled, enabling the refusing-resource
  cases on the first revision made both `views` and `encoder` exit with status 3. The growable
  index and the deterministic encoder now probe the resource before constructing a checked
  vector. Publishing an owning view also probes before each move. The tests exercise a
  resource that refuses every request on every platform with exceptions enabled. A refusal
  inside a `noexcept` move or after a successful probe can still terminate the program with
  MSVC debug iterators.
- No other instance of the warnings (C4127, C4702, C4018, C4333, C4456 to C4459, C5030, C4996),
  of `std::aligned_alloc` or of a non-ASCII byte: every source is ASCII and has no `u8` literal.
  At `c6bbee0`, in both exception modes, GCC 14's `-Wshadow` reports only the two shadowings it
  reported at `15916e6` without an MSVC warning, and Clang's `-Wshadow-all -Wconversion
  -Wunreachable-code-aggressive` reports nothing; at `15916e6` both reported the C4456 above.
  Every local named like a declaration of a test's global or anonymous namespace had such a name
  at `15916e6` too, apart from the parameter `payload` of the encoder's new `write_token`, named
  like the parameters of `emit` and `put_sized` beside it.

Microsoft's own compilers, cl 19.44.35230 (toolset 14.44.35207) and 19.52.37029 (toolset
14.52.37025), ran locally under Wine 10.0 in a Docker image with the lane's compile options. At
`c6bbee0` they compiled every test, example, header-alone unit and configuration unit warning-free
in both modes, `#elifdef` included, except `test/mapping.cpp`, whose compilation the x86 emulator
aborts before cl writes an object; every negative test failed for its stated reason. Linked
with each toolset, every test but `mapping` passed under Wine in both modes and the five examples
printed their transcripts. At `15916e6` the same harness reproduced the lane's C4456 and its
`views`, `encoder` and `quick_start` failures, with the lane's messages and exit statuses. Wine is
not Windows: the rerun of the organization's MSVC lane is pending, after the merge.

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
- The lint as the lint qualification ran it, at `c6bbee0`: clang-tidy of wasi-sdk 34 with the
  arguments of `tools/lint/lint.sh` and the nearest `.clang-tidy`, over every test and example
  and the aggregate of the public headers, with and without exceptions, reports nothing in this
  library (one finding remains in the Wire core, `serializer.hpp:244`, a `misc-const-correctness`
  on `chunk`, which `test/serializer.cpp` instantiates); the pinned clang-format 23.1.0, the
  pattern rules of `lint.sh` and every rule of `tools/lint/rules.py` pass.
- `openspec validate --all --strict --no-interactive` with the pinned OpenSpec 1.10.0 passes.
- The repository README lists this proposal as `tools/proposals.py readme` writes it, and
  `tools/proposals.py check` reports no problem in the 59 proposals of the branch.

## Benchmark

`source/bench/README.md` holds the release measurements (`-O3 -DNDEBUG`, Apple Clang 21, this
Mac, 2026-12-19). A second release run after the review fixes, on a loaded machine (load average
about 9), agreed with them within 4 % for every operation the fixes touch (projection, the
serializer, typed parsing) and within 8 % elsewhere, so the published figures stand. Linux and
WebAssembly timings were not measured. The benchmark was not rerun after the MSVC fixes.

## Not run

WASIp3, the organization's MSVC lane on this revision, browsers, the sanitizers and libFuzzer on
this revision, hosted CI. The Wire changes proposed in design O1 to O3 wait for the Wire owner.
