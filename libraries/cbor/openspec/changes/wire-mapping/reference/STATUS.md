# CBOR Wire mapping status

The [standalone mapping](https://github.com/webcpporg/cbor/tree/wire/mapping)
at 699f805 is the starting implementation. The
[editable replay](https://github.com/webcpporg/cbor/tree/wire/mapping-on-editable)
at 3a11116 belongs to the separate editable value review. These revisions predate
the unified namespace and direct Codecs decoding. The reported incomplete-type
failure in dom_wire_test remains with the editable DOM stream.

This proposal is based on proposals main 6500d67b084a591eca2993d9b8b578023f7c5e02.
The unified library belongs to [data_formats](https://github.com/webcpporg/data_formats).
Changes to the tested sources require fresh qualification before release.

## Integrated results on 20 December 2026

The unified component at `b47733ca` passed all 1,215 applicable
combinations of 68 CBOR contracts, nine platforms and two exception
modes. Nine combinations were inapplicable. A contract inherits its
program result. The platforms were Apple Clang 21, GCC 14.2 and Clang
18.1 on Linux aarch64, MSVC 14.5 x64 Debug, WASIp2, WASIp3, Emscripten
6.0.11, Chrome 155.0.8059.39 and Firefox 148.0.2 revision 1511.

The [Codecs tests](https://github.com/webcpporg/proposals/blob/b47733ca09cbf419ec3107c7f2611cd212b5303e/libraries/data_formats/openspec/changes/genesis/reference/source/test/cbor/wire_codecs_test.cpp)
cover located errors, input limits, context and retry. The
[differential checks](https://github.com/webcpporg/proposals/blob/b47733ca09cbf419ec3107c7f2611cd212b5303e/libraries/data_formats/openspec/changes/genesis/reference/source/test/cbor/wire_fuzz_support.hpp)
compare the push and pull event streams, forwarding, typed reads,
projection and Codecs. The native fuzz smoke runs passed in both modes.
The organization checker found no redundant complete conversion verbs.

The standalone mapping and editable replay retain separate results.
The mapping passed 167 MSVC test registrations and eight examples.
The editable replay passed 194 of 196 MSVC test registrations and
all 16 examples. Both modes failed to compile `dom_wire_test` because
`basic_value` was incomplete. In each browser the mapping passed
56 of 56 programs. The editable replay ran 68 of 70 successfully.
The two missing programs require that same DOM compilation. These
standalone checks used the same Wire source tree as the unified build.
The editable implementation is outside the unified component.

## Unified implementation

Review the [CBOR component](https://github.com/webcpporg/proposals/tree/b47733ca09cbf419ec3107c7f2611cd212b5303e/libraries/data_formats/openspec/changes/genesis/reference/source/include/webcpp/data_formats/cbor)
with [Codecs direct input](https://github.com/webcpporg/codecs/tree/7378a830d95afa8ecee0d93b62fa3fd95bc6e1ff).
The [Wire guide](https://github.com/webcpporg/proposals/blob/b47733ca09cbf419ec3107c7f2611cd212b5303e/libraries/data_formats/openspec/changes/genesis/reference/source/doc/cbor/wire.adoc)
and [example](https://github.com/webcpporg/proposals/blob/b47733ca09cbf419ec3107c7f2611cd212b5303e/libraries/data_formats/openspec/changes/genesis/reference/source/example/cbor/wire.cpp)
use `/webcpp/data_formats//cbor_wire` and `/webcpp/data_formats//cbor_codecs` together.

The [event location](https://github.com/webcpporg/proposals/blob/b47733ca09cbf419ec3107c7f2611cd212b5303e/libraries/data_formats/openspec/changes/genesis/reference/source/include/webcpp/data_formats/cbor/events.hpp)
now includes `non_preferred`. Replace two-name structured bindings with named
field access when migrating a consumer that records the physical offsets.
The cursor header now includes the shared machine directly. Include
`<webcpp/data_formats/cbor/parser.hpp>` or the CBOR umbrella explicitly
for `basic_parser` and `event_handler_for`. Rebuild wrappers that store a
parser or cursor by value because their private storage changed.

The [executable reference](forward.cpp) uses only the CBOR Wire target.
It inspects a valid but overlong unsigned integer through the native cursor,
then verifies that forwarding refuses the representation before writing
any bytes. The program passed with exceptions enabled and disabled on
Apple Clang 21, C++23 and Boost 1.93.0. Its include paths contained the
unified library, Wire and Config. It needed no Codecs headers.

The [input budget example](budget.cpp) reads a complete array into a PMR
vector. On `10bb48a4` the first element changed before the size error and
the example exited with code 2 in both exception modes. On `ded2a7b5`
it preserved the original elements and storage, reported the refusal at
offset zero and reused the storage on an exact-limit retry. The example
and the forwarding program both passed in both modes with Apple Clang 21,
C++23 and Boost 1.93.0. The budget example needs the optional Codecs
adapter and its dependencies.

Neither standalone revision exposes the direct hook. Both rejected a
minimal consumer at compile time with exceptions enabled and disabled.
In isolated copies with the two unified Wire adapter headers from
`10bb48a4` adapted to the former namespace, both the direct consumer
and the diagnostic and storage checks passed on each line in both modes.
These copies do not qualify the original commits or an integrated
editable implementation. Task 4.2 remains open.

The integrated builds at `b47733ca` repeated the `c74940f2` stack check.
All six debug runs of `cbor_wire_stack` passed with exceptions on and off
on WASIp2, WASIp3 and Emscripten. The WASI link commands set
`-Wl,-z,stack-size=65536`. Emscripten used `-sSTACK_SIZE=65536` and
`-sSTACK_OVERFLOW_CHECK=2`. Chrome and Firefox also passed this test in
both modes. The six link commands establish a budget for this test shape.
They do not measure the minimum stack or the stack used in a browser.

## Earlier development evidence

The [unified component](https://github.com/webcpporg/proposals/tree/87575d9aa04d7e0c952e5f991c358df5ef8ee431/libraries/data_formats/openspec/changes/genesis/reference/source/include/webcpp/data_formats/cbor)
used the native grammar, optional binding, reader and event writer with the
[Codecs direct input branch](https://github.com/webcpporg/codecs/tree/wire/decode-into)
at `ccb2035`. The complete conversion path shares the typed handler and
preserves the destination allocator. The cursor and push translator both
mark non-preferred heads. The bridge rejects them before the affected event
reaches the encoder. A priming error is visible even for an exhausted cursor.

The integrated development run passed WASIp2 with both exception settings.
Focused allocator and recovery tests passed on Apple Clang, GCC 14 and Clang
18 on Linux, WASIp2, WASIp3 and Emscripten. The four documentation checks
passed at the combined proposal revision `88fa95b`. These results do not
qualify the standalone mapping or the editable replay at their final revisions.

Rebuild every translation unit that exchanges CBOR types at the incompatible
release. The new namespace, include paths, macros and build targets have no
compatibility aliases. The owning and direct conversions use optional Codecs.
