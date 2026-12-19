# csv reference status

19 December 2026. Local draft. The [reference](source/) holds the headers, the tests, the
examples with their transcripts, the guide and the benchmark.

| Lane | Tests, exceptions on | Tests, exceptions off | Examples, each mode |
|---|---:|---:|---:|
| Apple Clang 21.0.0, Xcode SDK 27.3, arm64, debug | 64/64 | 65/65 | 6/6 |
| GCC 14.2, Linux arm64 (Docker), debug | 64/64 | 65/65 | 6/6 |
| Clang 18.1.3, Linux arm64 (Docker), debug | 64/64 | 65/65 | 6/6 |
| WASIp2, wasi-sdk 34.0 (Clang 23.1.0), Wasmtime 47.0.3, debug | 64/64 | 65/65 | 6/6 |
| Emscripten 6.0.11, Node, debug | 64/64 | 65/65 | 6/6 |
| WASIp3, wasi-sdk 34.0 (Clang 23.1.0), Wasmtime 47.0.3, debug | 64/64 | 65/65 | 6/6 |
| Apple Clang 21.0.0 with AddressSanitizer and UndefinedBehaviorSanitizer, debug | 64/64 | 65/65 | 6/6 |

Every lane ran `b2 exception-handling=on,off variant=debug libs/csv/test libs/csv/example`
with Config, Wire, Codecs and Secure, after the fixes of the independent review (see below);
the sanitizer lane added `-fsanitize=address,undefined -fno-sanitize-recover=all`. Counts are B2 registrations (runs, compile checks,
compile-fail checks and the headers-alone checks), not scenarios; the extra registration
without exceptions is the `config_no_exceptions` check. Every lane reported zero compiler
warnings.

The library headers, the tests and the examples are clean under the superproject's clang-tidy
configuration with wasi-sdk 34's clang-tidy 23.1.0 for the host target, formatted with its
clang-format, and pass the lint rules licence, raw-rules, doc-comments, doc-code-spans,
bare-throw, octal-escapes, include-boundaries, jam-comments, fluent chains, returns `*this` and
em dash. The guide renders with Asciidoctor at failure level INFO and passes the superproject's
documentation check; the MrDocs reference was not generated locally.

Release measurements (Apple M5 Max, Apple Clang 21, `-O3`) are in
[the benchmark](source/bench/README.md), measured again after the review fixes.

The fuzz entry ran under libFuzzer with AddressSanitizer and UndefinedBehaviorSanitizer
(Homebrew LLVM 23) for 180 seconds: 534,620 inputs, no failure.

## Review fixes

An independent review of the integration stage found one blocker, two major and several minor
defects. Each is fixed; the tests of the first five items below fail on the old code (checked by
reverting each fix):

- A quote that number texts use (`-`, `.`, `+`) made the index refuse numbers that the parser
  accepted. The quote now excludes them (design D2, requirement C01); the differential test
  draws any valid delimiter and quote.
- Header names reserved one slot at a time, so a wide header cost quadratic allocation. They
  now grow geometrically; a 4,096-name header costs 29 allocations instead of 8,208.
- Move assignment of `document_view` and `cursor` across memory resources is now tested.
- A field that does not convert is located at its raw slice, not one field further.
- A parser whose options disagree with the mapping about the header is `invalid_argument`.
- A long header name in pieces no longer forms an iterator past its buffer (exercised at every
  split; no sanitizer reports the old arithmetic). The callbacks' sizes are `std::uint64_t`,
  and generic event offsets saturate instead of wrapping on 32-bit targets (a new Wire gap).
- The interoperability text now says which U+FEFF the encoder quotes: the first field's.

Pending: MSVC (14.5 x64 and arm64), Chrome and Firefox lanes; the MrDocs reference;
Linux and WebAssembly timings; the owner decisions O1 to O8 of the design.
