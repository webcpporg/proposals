# csv reference status

> **Migration input.** The [unified Data Formats proposal](../../../../../data_formats/openspec/changes/genesis/proposal.md)
> now owns this component. This record preserves the standalone prototype, its
> original API and its qualification history. New consumers use
> `webcpp::data_formats::csv` and the optional Codecs adapter.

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

## MSVC

The first MSVC lane (MSVC 14.3, cl 19.44, and 14.5, cl 19.52; x64 debug, `/W4 /WX`,
`/std:c++23preview`, `/MDd`, `_ITERATOR_DEBUG_LEVEL=2`, no `/utf-8`; Boost 1.93; both exception
modes) failed csv. What it found, and the fix of each:

- C4127 (14.3): the typed reader's one-record check tested the record shape, a constant, with
  a plain `if` (`adapters/parse_into.hpp`). It is now an `if constexpr`.
- C4702 (14.5; 14.3 stopped at the C4127 first): a `return` after an `if constexpr` branch
  that returns, in the typed reader's `begin_table` and in the parser's optional
  `on_field_end` callback (`basic_parser.hpp`). Each now returns from an `else`.
- A library defect: in a debug build the MSVC STL allocates a proxy through a standard
  container's allocator whenever it constructs or moves the container, in noexcept constructors
  where a refusal ends the program. `parse_view` into caller storage still constructed the two
  growable slot vectors, and every recognizer and encoder constructed the two header name
  vectors without a header, so caller storage over `std::pmr::null_memory_resource()` ended
  the program (`test/views` exited with status 3), although no slot or name is ever
  allocated there. The growable slots are now constructed with the first slot, the header
  names with the first name, and the Wire cursor's scratch (eager too) with the first value
  with doubled quotes. New tests pin that caller storage, the parser, the cursor and the
  encoder without a header, and the Wire cursor before such a value, allocate nothing at all,
  container bookkeeping included, and run over the null resource; the resources section of the
  guide and the reference of `parse_view` say so.
- `test/cursor`'s move assignment counted the two proxies of the moved header vectors (10
  allocations for 8, 106 live bytes for 74); `test/views`' move assignment, which the abort
  kept from running, counts the same way. The counter records every block and measures an empty vector's
  proxy once. Each move must account for exactly two such blocks in checked builds and zero
  elsewhere. Data matching the proxy size and alignment remains visible.
- `test/views` spelled U+00E9 as raw UTF-8 in a `u8` literal, which MSVC reads as two code
  page 1252 characters without `/utf-8`. It is `u8"\u00e9,z"`; every source is ASCII.

Round two reproduced the first refusal on the MSVC 14.3 encoder and allocator drift in an
Apple Clang consumer assigning encoders with unequal resources. Header storage now uses the
default resource on copy construction, propagates the source resource on move construction
and retains the target resource on assignment. The Wire cursor rebinds its unescaped text
when moved, including short strings. Checked builds probe before guarded PMR construction
and publication. A resource that fails after accepting a probe or in a noexcept move can
still terminate the program. There is no failure sweep to exclude.

The next MSVC 14.3 run exposed a checked-iterator failure in both modes. A table byte
interval subtracted iterators from two distinct row views. The implementation now computes
both offsets within the original input. The existing generic node test covers this interval.

A search of the library for further instances found no other plain `if` on a constant, no
other `return` after a returning `if constexpr` branch, no signed and unsigned comparison or
oversized shift, no shadowing, no GNU attribute, no `getenv`, no `std::aligned_alloc`, no
replaced `operator new` and no other non-ASCII byte. The eager containers over a caller's
resource were the three above.

After the fixes, every lane of the table above passed again, with the same counts (64/64 and
65/65 test registrations, 6/6 examples per mode): Apple Clang, GCC 14.2 and Clang 18.1.3 on
Linux arm64, WASIp2, Emscripten, WASIp3 and the sanitizer lane. So did two approximations of
MSVC's checked iterators: Apple Clang with libc++'s debug hardening mode and GCC 14 with
libstdc++'s debug mode. Each intermediate commit passed Apple Clang. The lint stays clean as it
was measured (wasi-sdk 34 clang-tidy for the macOS and the Linux host, both exception modes;
clang-format; the rules); the documentation check passes and the guide renders with
Asciidoctor at failure level INFO (with a stub in place of the reference). The MrDocs
reference step reports the 49 findings it reported before the change and no other. The MSVC
rerun is pending: the lead reruns 14.3 and 14.5 after merging.

Pending: the MSVC rerun (above) and the 14.5 arm64, Chrome and Firefox lanes; the MrDocs
reference; Linux and WebAssembly timings; the owner decisions O1 to O8 of the design.
