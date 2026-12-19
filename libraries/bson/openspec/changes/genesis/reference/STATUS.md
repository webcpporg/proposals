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
| Clang 18.1, Linux arm64 | 61/61 | 62/62 | 10/10 |
| WASIp2, wasi-sdk 34.0 (Clang 23.1.0), Wasmtime 47.0.3 | 60/60 | 61/61 | 10/10 |
| WASIp3, wasi-sdk 34.0, Wasmtime 47.0.3 | 60/60 | 61/61 | 10/10 |
| Emscripten 6.0.11, Node | 60/60 | 61/61 | 10/10 |

Every lane ran from scratch (`b2 -a`) against the Wire reference of the same date, and the report
of each passed. The allocation test runs natively only: it replaces `operator new`. The test
`corpus` runs on every lane. Built separately with Apple Clang at `-O1` under AddressSanitizer and
UndefinedBehaviorSanitizer, the 14 test programs other than `allocation` pass in both exception
modes with no report, `corpus` reading the committed corpus. Clang 18.1 passes since Wire commit
5d8dcf8 removed the `[[no_unique_address]]` member on which it crashed.

## Lint

clang-format and clang-tidy of wasi-sdk 34 (Clang 23.1.0), with `tools/lint/lint.sh`'s arguments,
over the compilation database `tools/lint/compile_commands.py` writes from B2's dry runs on the
four targets (each translation unit with and without exceptions, the aggregate of the public
headers and each public header alone), and the lint's pattern rules and Pyright: no finding in
this library's files. clang-tidy still reports five findings in headers of Config (three
`#elifdef` forms) and Wire (a redundant parenthesis, a lambda that can be `const`), which their
owners fix.

## Oracle

The MongoDB BSON corpus (commit `49d9ac2`, CC BY-NC-SA 3.0 US) is committed unchanged in
[test/external/bson-corpus](source/test/external/bson-corpus/README.md) by the owner's decision
of 19 December 2026. On every lane above, in both exception modes, the test `corpus` read its 31
files, accepted all 731 valid cases and their 11 converted forms with identical traces from the
parser, the cursor and the views, re-encoded every canonical form bit for bit, and rejected all
75 decode errors with the same error and offset from all three: 731 of 731 valid cases and 75 of
75 decode errors passed. Of the 4 degenerate forms, the 3 arrays with non-canonical keys are
refused by the strict default and read with the lenient array-key policy; the regex with unsorted
options is read by the default policy, which preserves options, and refused by
`regex_option_policy::sorted`. The library has no path that reorders regex options: the canonical
re-encoding of that case comes from the test's re-encoder, which sorts them. The 180 parse errors
test Extended JSON and decimal128 text, which the library does not parse; the test counts them and
runs none.

## Documentation and measurements

The documentation target (`libs/bson/doc`, MrDocs, the doc comment check and the rendered page
check) builds on Apple Clang. The benchmark ran in release mode on an Apple M5 Max shared with
other builds; [the results](source/bench/README.md) give the numbers and their limits.

## Pending

MSVC, Chrome and Firefox lanes; the cross-format conformance suite (owned by the Wire lead); the
owner's rulings on the open questions O2 to O6 of the [design](../design.md).
