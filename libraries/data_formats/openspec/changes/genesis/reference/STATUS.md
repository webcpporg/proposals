# Data Formats reference status

The [source tree](source/) is the integration reference for the single library. The former
component trees are migration inputs. Results obtained on them do not qualify this tree.

| Input | Revision |
| --- | --- |
| Superproject | `16a373ab9ceb012fd4167529ba007802ad18da2e` |
| Boost | 1.93.0 |
| Combined format and Wire proposals | `bb3b58c` |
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

## Compatibility

The owning and direct conversions require the selected Codecs adapter. Record fields may
be modified before a direct read fails. Native incremental consumers retain their APIs.
The CBOR namespace, installed headers, macros and B2 targets move together at the next
incompatible release. No ABI bridge or source alias is provided. The separately maintained
editable DOM remains outside this change.
