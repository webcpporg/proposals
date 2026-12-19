# CBOR Wire mapping status

The [standalone mapping](https://github.com/webcpporg/cbor/tree/wire/mapping)
at 699f805 is the starting implementation. The
[editable replay](https://github.com/webcpporg/cbor/tree/wire/mapping-on-editable)
at 3a11116 belongs to the separate editable value review. These revisions predate
the unified namespace and direct Codecs decoding. The reported incomplete-type
failure in dom_wire_test remains with the editable DOM stream.

This proposal is based on proposals main 6500d67b084a591eca2993d9b8b578023f7c5e02.
The unified library belongs to [data_formats](https://github.com/webcpporg/data_formats).
The migration must be qualified at the new revisions before release.

## Unified implementation

Review the [CBOR component](https://github.com/webcpporg/proposals/tree/c74940f21e0574e8dbfba1b1ac53f155cc7b8f91/libraries/data_formats/openspec/changes/genesis/reference/source/include/webcpp/data_formats/cbor)
with [Codecs direct input](https://github.com/webcpporg/codecs/tree/35871d37a46521287f9c72400947221c6a96ec56).
The [Wire guide](https://github.com/webcpporg/proposals/blob/c74940f21e0574e8dbfba1b1ac53f155cc7b8f91/libraries/data_formats/openspec/changes/genesis/reference/source/doc/cbor/wire.adoc)
and [example](https://github.com/webcpporg/proposals/blob/c74940f21e0574e8dbfba1b1ac53f155cc7b8f91/libraries/data_formats/openspec/changes/genesis/reference/source/example/cbor/wire.cpp)
use `/webcpp/data_formats//cbor_wire` and `/webcpp/data_formats//cbor_codecs` together.

The [event location](https://github.com/webcpporg/proposals/blob/c74940f21e0574e8dbfba1b1ac53f155cc7b8f91/libraries/data_formats/openspec/changes/genesis/reference/source/include/webcpp/data_formats/cbor/events.hpp)
now includes `non_preferred`. Replace two-name structured bindings with named
field access when migrating a consumer that records the physical offsets.

The [executable reference](forward.cpp) uses only the CBOR Wire target.
It inspects a valid but overlong unsigned integer through the native cursor,
then verifies that forwarding refuses the representation before writing
any bytes. The program passed with exceptions enabled and disabled on
Apple Clang 21, C++23 and Boost 1.93.0. Its include paths contained the
unified library, Wire and Config. It needed no Codecs headers.

The integrated builds at `c74940f2` ran `cbor_wire_stack` in debug mode with
exceptions on and off on WASIp2, WASIp3 and Emscripten. All six passed.
The recorded link commands set the stack to 65,536 bytes in each case.
Emscripten also set `-sSTACK_OVERFLOW_CHECK=2`. This checks the stack
budget for one specific shape. It does not measure the minimum stack.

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
