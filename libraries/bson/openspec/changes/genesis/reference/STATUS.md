# BSON reference status

19 December 2026. Local draft. The [reference](source/) holds the headers, the tests, five
compiled examples with transcripts, the guide and reference pages, and a native benchmark. It
builds against the Wire reference of the same date.

## Lanes

Counts are passed registrations of `libs/bson/test` per exception mode (each header compiled alone
counts once); examples are the transcripts B2 compared, both modes together.

| Lane | Exceptions on | Exceptions off | Examples |
|---|---:|---:|---:|
| Apple Clang 21.0.0, Xcode SDK 27.3, arm64 | 61/61 | 62/62 | 10/10 |
| GCC 14.2, Linux arm64 | 61/61 | 62/62 | 10/10 |
| Clang 18.1, Linux arm64 | 56/61 | 57/62 | 8/10 |
| Clang 18.1, Linux arm64, Wire with the one-line patch below | 61/61 | 62/62 | 10/10 |
| WASIp2, wasi-sdk 34.0 (Clang 23.1.0), Wasmtime 47.0.3 | 59/59 | 60/60 | 10/10 |
| WASIp3, wasi-sdk 34.0, Wasmtime 47.0.3 | 59/59 | 60/60 | 10/10 |
| Emscripten 6.0.11, Node | 59/59 | 60/60 | 10/10 |

The allocation and corpus tests run natively only. Built separately with Apple Clang at `-O1`
under AddressSanitizer and UndefinedBehaviorSanitizer, the 14 test programs other than
`allocation` (which replaces `operator new`) pass in both exception modes with no report. The Clang 18.1 failures are one compiler crash
(GlobalISel instruction selection, exit 139, at -O0 on arm64) in the default constructor of Wire's
`detail::input_state` for any map, where two leaf states each hold a `[[no_unique_address]]`
`std::monostate`; it hits the tests `mapping`, `property`, `codecs`, `fuzz` and `fuzz_smoke` and
the example `mapping`. Removing `[[no_unique_address]]` from that member of
`webcpp/wire/input.hpp` makes every target pass; the change belongs to Wire.

## Oracle

With `WEBCPP_BSON_CORPUS` pointing at the MongoDB BSON corpus (commit `49d9ac2`), the Apple Clang
run of the test `corpus` accepted all 731 valid cases and their 11 converted forms with identical
traces from the parser, the cursor and the views, re-encoded every canonical form bit for bit,
and rejected all 75 decode errors with the same error and offset from all three. Of the 4
degenerate forms, the 3 arrays with non-canonical keys are refused by the strict default and read
with the lenient array-key policy; the regex with unsorted options is read by the default
policy, which preserves options, and refused by `regex_option_policy::sorted`. The library has no
path that reorders regex options: the canonical re-encoding of that case comes from the test's
re-encoder, which sorts them. The other lanes ran without the corpus and report it skipped.

## Documentation and measurements

The documentation target (`libs/bson/doc`, MrDocs, the doc comment check and the rendered page
check) builds on Apple Clang. The benchmark ran in release mode on an Apple M5 Max shared with
other builds; [the results](source/bench/README.md) give the numbers and their limits.

## Pending

MSVC, Chrome and Firefox lanes; the clang-tidy lint; the cross-format conformance suite (owned by
the Wire lead); the owner's rulings on the open questions of the [design](../design.md).
