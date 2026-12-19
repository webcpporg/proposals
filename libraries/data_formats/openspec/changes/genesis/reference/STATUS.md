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

## Observed checks

The first Apple Clang adapter run passed six focused targets in both exception modes.
A subsequent public reuse test reproduced replacement of a reserved string buffer for
each format. The first full migration build exposed stale includes, binary literals with
interior zeroes, size refusal expectations and invalid negative cases. The new integration
suite and release measurements remain under qualification.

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
on MSVC 14.3 and 14.5. Full browser, Windows, sanitizer and lint verdicts on
the final revisions remain pending.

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
