# Data Formats reference status

The [source tree](source/) is the integration reference for the single library. The former
component trees are migration inputs. Results obtained on them do not qualify this tree.

| Input | Revision |
| --- | --- |
| Superproject | `16a373ab9ceb012fd4167529ba007802ad18da2e` |
| Boost | 1.93.0 |
| Input before consolidation | `bb3b58c` |
| Combined Apple Clang and documentation snapshot | `88fa95b` |
| Nested input state correction | `fbe22d8` |
| CBOR Wire mapping | [wire/mapping](https://github.com/webcpporg/cbor/tree/wire/mapping) at `699f805` |
| Codecs direct input | [wire/decode-into](https://github.com/webcpporg/codecs/tree/wire/decode-into) |

## Integrated qualification on 20 December 2026

The [tested revision](https://github.com/webcpporg/proposals/commit/b47733ca09cbf419ec3107c7f2611cd212b5303e)
has Data Formats tree `51738be0fd5a429df1885ad996f0a75e57e1697c`.
The build used Wire from the same revision, Codecs `7378a830`,
Config `a0a2954`, Secure `2bb3cb1`, Document `e435ca9` and C++23.
The following counts cover Data Formats alone. The test columns include
header checks and required compiler rejections on B2 platforms. Browser
rows count portable programs only.

| Platforms | Tests on | Tests off | Examples per mode |
|---|---:|---:|---:|
| Apple Clang 21, Linux GCC 14.2, Linux Clang 18.1, MSVC 14.5 x64 Debug | 405 | 412 | 45 |
| WASIp2, WASIp3, Emscripten 6.0.11 | 401 | 408 | 45 |
| Chrome for Testing 155.0.8059.39, Firefox 148.0.2 revision 1511 | 108 | 108 | 45 |

Every listed platform passed its row. Four allocation checks require a
native host. The browser runs embedded all 31 BSON corpus files at the
path compiled into the test. Firefox warned about legacy Wasm exception
instructions in exception-enabled programs. The build flags were unchanged.

The shared qualification with Wire and selected Codecs clients covered
337 contracts. All 5,936 applicable combinations passed. The other 130
were excluded by contract and platform. These are program-level results.
The Apple sanitizer suite passed. Fourteen fuzz targets completed 140,000
seeded invocations across both modes. All four documentation checks and
the selected Apple lint checks passed. The full Linux lint verdict and
isolated performance measurements are separate.

Independent allocator probes exercised all six formats on Apple Clang,
Linux GCC and Clang, and MSVC 14.5. The Windows run recovered in each
of 680 isolated processes. With only the outer vector reserved, every
format reached row staging before the first refusal. The request used
16 bytes aligned to eight. No incomplete row was published. The tracked
resources had zero live allocations after cleanup. Deliberate allocation
refusal was confined to exception-enabled runs. These results cover
the tested nested vectors. A refusal inside another non-throwing checked
iterator constructor or move can still terminate an MSVC debug process.

## Refusal of malformed BSON scopes

At `2bacff80`, a native JavaScript-with-scope event containing a bad
terminator or an extra byte returned `unsupported_value` after advancing
a seven-byte prefix to 21 or 22 bytes. The pending key was lost. Both
the generic and BSON bridges reproduced this behavior. The adapter now
checks the entire scope with the native cursor before patching a key
or emitting an array element. Valid scopes use a second traversal for
the encoder's own checks. Regex patterns and DBPointer namespaces borrow
the stable input during that traversal.

Apple Clang 21 passed the public consumer and bridge regression with
exceptions on and off. The tests compare the complete prefix, position,
error and final output after retry. They include a malformed nested
document following a valid field. The cross-platform suite above
includes this regression. The cost of the extra traversal remains unmeasured.

## Deferred delivery and bounded output

At `a556790f`, deferred delivery from a reused input slot changed
accepted values in four event writers. The MessagePack parser could
turn timestamps 1 and 2 into two copies of 2. CBOR text and binary
fragments, UBJSON keys and values and CSV quoted fields also changed
after their callbacks. The corrected writers consume transient bytes
during each call. Direct encoders still lend stable payloads.

The MessagePack tests also reject changed fragment identities, invalid
final UTF-8, duplicate and descending keys before writing those bytes.
MessagePack and UBJSON cover insufficient space at each boundary through
an exact fit. Earlier accepted calls remain committed. A failing external
sink retains any spans it accepted.

Apple Clang 21 with Boost 1.93 passed 24 focused programs in each exception
mode, including the public reproducers and separate reference-parameter
clients. The selected formatting and rules checks passed. All 20 selected
clang-tidy commands passed. These checks cover the changed paths only.
The integrated results above cover the corrected writers.

## BSON relaxed real numbers

At `6c5dc620` the public Extended JSON adapter accepted `1e-9999` and
`-1e-9999` as signed zeros while rejecting their `$numberDouble` forms.
The correction distinguishes significand digits from exponent digits.
Apple Clang 21 reproduced the silent conversion in both modes, then
passed the regression with both exception settings. The tests check
subnormal results, signed zero, input splits, rejection before writing
and reuse of the encoder after reset.

## CBOR visitor diagnostics

At `6c5dc620` a public visitor that refused a final empty string event
received a diagnostic past the rejected byte in seven of eight cases
per mode. The Wire adapter now reports the event offset, retaining the
native item offset and path. Apple Clang 21 passed all eight client
cases and the Wire event, Codecs and native parser tests in each mode.
The native end callback still identifies the position after the string.

## CBOR complete input budget

At `10bb48a4`, an installed consumer decoded `82 01 02` into an existing
PMR vector with a two-byte read limit. The default mapping reported
`size_limit` at offset two after replacing the first element. The
deterministic profile already refused the complete span before any update.
The correction checks the known size before constructing the typed reader.
The consumer and the Wire codec regression passed on Apple Clang 21 in
both exception modes. They exercised the refusal, diagnostic priority and
exact-limit retry. The streaming parser retains its incremental accounting.

## CBOR frame lifetime and string validation

Four isolated executions reproduced the same regression at `e391f7d6` after
moving a parser or cursor during a string. The source kept its phase while
losing its open frames. The regression affected move construction and move
assignment. All four passed on `a713107f` and on the corrected machine.
The cursor regression also passed with ASan and UBSan in both modes.
The two native cursor reset forms now reject temporary owning ranges at
compile time. Views and encoders validate contiguous text spans in blocks.

Apple Clang 21 passed the corrected CBOR suite with 37 tests with exceptions,
38 without and ten example comparisons. The two changed string consumers
also passed their added tests on the previous implementation. The integrated
results above cover the current implementation. Comparative measurements
remain pending.

## CBOR direct pull candidate

The pre-extraction baseline at `a713107f` passed the integrated MSVC 14.5 x64
Debug suite with 896 test registrations and 98 example comparisons.
The machine, cursor, frame storage and text checks at `e391f7d6` passed separate
Apple Clang 21 and WASIp2 CBOR runs with 75 test registrations and ten example
comparisons per platform across both exception modes. These include the machine and cursor regression
suites. The six changed headers compiled individually with Config and Boost.
The current matrix covers the revised machine. No latency or memory
improvement is claimed.

## Shared contracts and release controls

At `e2decbc2` the six formats share a fixture registry. Each entry supplies
literal input bytes independent of the encoder. The tests cover configuration
and input limits before dispatch, errors after dispatch, retry, narrowing,
borrowed input lifetime, guarded output spans and storage reuse. The CSV
table fixture tests scalar rows separately from nested record collections.

On Apple Clang 21, Linux GCC 14.2 and Linux Clang 18.1, the private allocator
test launched 186 isolated workers with exceptions and 52 without per compiler.
A second replay recorded scope transitions and reproduced all outcomes.
Of 98 refusals per run, 60 targeted individual
destination requests, 18 closed the resource throughout a growing read
and 20 targeted CSV header storage. Every worker recovered on the same
destination and balanced the tracked resource ledgers. These checks
cannot predict allocation behavior with MSVC debug iterators.

The guide and strict reference passed all four gates. The earlier
`ba45836b` build passed 105 portable tests and 41 examples per mode in
Chrome for Testing 155.0.8059.39 and Firefox 148.0.2 revision 1511.
The four allocation targets that require a native host were excluded.
The 27 JavaScript and Emscripten control pairs passed their correctness
checks on Node and both browsers at `e2decbc2`.

The earlier UBJSON records workload used an unordered tag map and produced
different key orders on native and WASI targets. The ordered fixture
introduced in `85774c4b` requires a new baseline. The 114 input captures
for 19 workloads across Apple Clang and both Wasmtime lanes in both modes
now agree byte for byte. All 336 operations passed their correctness
checks in both the ordinary and instrumented release executables per
engine and mode. No performance result is inferred from the correctness runs.

## Observed checks

The first Apple Clang adapter run passed six focused targets in both exception modes.
A subsequent public reuse test reproduced replacement of a reserved string buffer for
each format. The first full migration build exposed stale includes, binary literals with
interior zeroes, size refusal expectations and invalid negative cases. The current suite
includes the corrected tests. Release measurements remain pending.

## Focused verification

Apple Clang and WASIp2 passed the nested storage and fragment bridge checks in both
exception modes. The BSON corpus and the additional Extended JSON test passed with
exceptions on and off on Apple Clang, WASIp2, WASIp3 and Emscripten. The corpus covers
731 valid inputs, 75 binary decode errors and 180 text parse errors, including 131
Decimal128 and 49 Extended JSON errors. These results concern the focused targets.

The optional Extended JSON adapter builds a temporary Boost.JSON tree. It does not
participate in direct record reads. Browser builds must embed the licensed BSON corpus
at the path read by the test. The full release measurements remain pending.

## Integrated development runs

At `88fa95b`, Apple Clang 21 passed 399 registrations with exceptions and
406 without. Each mode also passed all 35 example transcripts. This includes
compile-only tests and expected failures. The guide passed doc-check, strict
write-reference, conversion and rendered-check. An earlier development run
passed WASIp2 with 392 registrations on and 398 off.

The focused storage tests at `fbe22d8` passed with both exception settings on
Apple Clang 21, GCC 14 and Clang 18 on Linux, WASIp2, WASIp3 and Emscripten.
They exercise all six adapters after failed input. The binary components
exercise nested containers with a caller resource. CSV additionally checks
row and cell reuse and recovery from malformed input. Maps preserve their
allocator and recreate nodes.

Chrome for Testing 155.0.8059.39 and Firefox revision 1511 passed the two
BSON corpus programs in both exception modes in a development build. Firefox
warned about legacy Wasm exception encoding. The C++23 language probes passed
on MSVC 14.3 and 14.5. The integrated results
above use MSVC 14.5 for Windows.

## Fragment error handling

The new direct writer test initially failed four assertions in each exception
mode. CBOR and MessagePack wrote a continuation without the required total.
Both writers now reject an absent count before opening or extending the
payload. At `7de0615` the focused set passed seven tests per mode on Apple
Clang and WASIp2. Both bridge and cursor tests passed in each mode on Linux
GCC 14. The documentation passed all four stages for the same source tree.

## Compatibility

The owning and direct conversions require the selected Codecs adapter. Record fields may
be modified before a direct read fails. Native incremental consumers retain their APIs.
The CBOR namespace, installed headers, macros and B2 targets move together at the next
incompatible release. No ABI bridge or source alias is provided. The separately maintained
editable DOM remains outside this change.
