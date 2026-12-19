# UBJSON reference status

19 December 2026. Local draft. The [reference](source/) holds the headers, the B2 suite
(`test/`), six examples with transcripts (`example/`), the guide and reference (`doc/`) and a
release benchmark (`bench/`). The organization has not reviewed or published this proposal.

## Lanes

Debug builds of `libs/ubjson/test` and `libs/ubjson/example` in an isolated superproject with
Config, Wire, Codecs and Secure, every registration in both exception modes. A test count is the
number of registrations that passed (26 headers alone, 6 compile checks, 9 negative compile
checks and 14 run tests; `config_no_exceptions` builds only without exceptions and `allocation`
runs only natively). Examples are run and compared with their transcripts.

| Lane | Tests, exceptions on | Tests, exceptions off | Examples |
|---|---:|---:|---:|
| Apple Clang 21.0.0, macOS 27.0, arm64 | 54/54 | 55/55 | 6/6 per mode |
| GCC 14.2, Ubuntu arm64 | 54/54 | 55/55 | 6/6 per mode |
| Clang 18.1, Ubuntu arm64 | 49/54 | 50/55 | 4/6 per mode |
| Clang 18.1, Ubuntu arm64, Wire with the proposed one-line change | 54/54 | 55/55 | 6/6 per mode |
| WASIp2, wasi-sdk 34.0 (Clang 23.1.0), Wasmtime 47.0.3 | 53/53 | 54/54 | 6/6 per mode |
| Emscripten 6.0.11, Node | 53/53 | 54/54 | 6/6 per mode |

The Clang 18 failures are compiler crashes (exit 139 in GlobalISel's InstructionSelect at
`-O0` on arm64) while generating the default constructor of the Wire core's
`wire::detail::input_state` for a sequence or map of non-integral leaves, whose
`[[no_unique_address]] std::monostate decimal{}` member triggers the defect. The same sources
pass with a copy of Wire that drops that attribute; the change belongs to the Wire core.

`b2 libs/ubjson/doc` (MrDocs and Asciidoctor, Apple Clang) builds the guide and the reference
with no finding of the documentation checks.

## Further checks

- libFuzzer with AddressSanitizer, UndefinedBehaviorSanitizer and stack-use-after-return
  detection on `test/fuzz.cpp` (native agreement, and typed agreement on errors and offsets across
  four splits): 3,640,788 executions in 301 seconds, no failure (Homebrew LLVM clang, Apple arm64).
- AddressSanitizer and UndefinedBehaviorSanitizer (stack-use-after-return included, Apple Clang)
  on every run test except `allocation`, which replaces the global allocator: 13 programs with
  exceptions and 8 without, no finding.
- The release benchmark of [bench/README.md](source/bench/README.md), Apple Clang on an Apple M5
  Max, under concurrent load, from the committed sources.
- OpenSpec 1.10.0 `validate --all --strict` passes; the superproject's text lint rules and the
  pinned clang-format 23.1.0 report nothing.

## Pending

WASIp3, MSVC, browsers, Linux and WebAssembly benchmarks, the lint and CI of a published
repository. The Wire changes listed as O3 in the [design](../design.md) would remove the
library's workarounds and the Clang 18 defect.
