## Why

> **Migration input.** The [unified Data Formats proposal](../../../../data_formats/openspec/changes/genesis/proposal.md)
> now owns this component. This record preserves the standalone prototype, its
> original API and its qualification history. New consumers use
> `webcpp::data_formats::ubjson` and the optional Codecs adapter.

Universal Binary JSON (UBJSON) is a binary encoding of the JSON data model with typed numbers,
length-prefixed strings and optional counted and typed containers. WebCPP has no UBJSON
library. The Wire mission asks for one next to Bencode, CBOR, MessagePack, BSON and CSV, sharing
one description of application types through WebCPP Wire while keeping its own grammar, events,
views and errors. The only complete C++ implementation studied, jsoncons 1.10.0, accepts
inputs Draft 12 forbids (`$N`, high-precision text that is not a JSON number), ignores trailing
bytes, counts a no-op as an element, and drops unsigned values above the int64 range on output.

## What Changes

- Add `webcpp::ubjson`, a header-only C++23 library for UBJSON Draft 12 (the text of the
  specification repository). One resumable token recognizer serves a Boost.JSON-style push parser,
  a pull cursor that satisfies `wire::event_cursor`, and an index of borrowed views; outcomes
  never depend on how the input is split.
- Enforce every rule of the Draft 12 checklist: all markers, big-endian widths, the JSON number
  grammar of `H`, `C` from 0 to 127, lengths with integer markers only, keys without `S`, `$`
  followed by `#`, `$N` refused, counted containers that never consume a parent's close, a no-op
  placement matrix, and budgets that count logical values, so an optimized array of nulls cannot
  claim more elements than allowed.
- Add a validating push encoder (smallest integer markers, optional counted and optimized
  containers, `H` for unsigned values above the int64 range, a policy for infinity and NaN) that
  refuses misuse without writing anything and keeps its first error.
- Bind UBJSON to Wire: described records are counted objects in declaration order, `std::string`
  is `S`, `std::vector<std::byte>` is the optimized uint8 array `[$U#n` (UBJSON has no binary
  type), integers and high-precision numbers convert exactly, floats keep their width. Provide
  `parse_into`, `parser_for`, `adapters::project`, `serialize`, the pull `serializer` on
  `wire::basic_serializer`, the generic event mapping and an event writer for `wire::forward`,
  and an optional `webcpp::codecs::value_codec` adapter.

## Capabilities

### New Capabilities

- `ubjson` specifies the grammar, the readers, the encoder, the serializer, the Wire mapping, the
  bridge and the Codecs adapter.

### Modified Capabilities

None.

## Impact

- **Kind:** own. BSL-1.0, Copyright (c) 2026 WebCpp.org.
- **Implementation:** [reference implementation](reference/source/). The intended repository is
  webcpporg/ubjson (not created; the owner creates it).
- **Status:** draft. Local reference with tests and examples passing on Apple Clang, GCC 14 on
  Linux, WASIp2 and Emscripten in both exception modes; Clang 18 on Linux arm64 passes with a
  one-line Wire change and otherwise crashes on six source files. See
  [status](reference/STATUS.md) and [verification plan](reference/plan.md).
- **Dependencies:** C++23, Boost 1.93 or newer (System, Container, Describe, Mp11, Variant2,
  Compat, Charconv headers through Wire), WebCPP Config and Wire. The optional `//codecs` target
  adds WebCPP Codecs and Secure.
- **Targets:** native, Emscripten, WASIp2 and WASIp3.
