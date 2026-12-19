## Why

> **Migration input.** The [unified Data Formats proposal](../../../../data_formats/openspec/changes/genesis/proposal.md)
> now owns this component. This record preserves the standalone prototype, its
> original API and its qualification history. New consumers use
> `webcpp::data_formats::bson` and the optional Codecs adapter.

BSON is the document format of MongoDB and of many tools that exchange its data. WebCPP has no
BSON reader or writer. The common C++ choices either convert to their own value trees, lose
type distinctions (int32 against int64, timestamp against integer, decimal128 against text),
check lengths only after delivering the content they bound, accept trailing bytes, or cannot
read the deprecated types still found in stored data. WebCPP Wire now shares application
records, events, cursors and incremental output between formats, so BSON can offer the same
typed mapping as Bencode and CBOR while keeping every native detail.

## What Changes

- Add `webcpp::bson`, a header-only C++23 library implementing BSON 1.1 exactly: every element
  type, the deprecated ones included, field order and repeated names, raw double and decimal128
  bits, every binary subtype and the inner length of subtype 0x02.
- One resumable recognizer validates every length against its bound before reading inside it,
  and feeds an incremental push parser with named callbacks, a pull cursor with explicit
  framing, and borrowed document views with exact intervals and typed accessors. Every
  malformation has a stable error and an absolute offset.
- A validating push encoder writes canonical output into seekable sinks, backpatching lengths;
  a forward-only sink is refused at compile time.
- A Wire binding maps described records, sequences and maps: direct typed parsing driven by the
  parser, projection from views, a pull serializer whose checked sizing pass records every
  document length before the first byte, a loss-checked event writer for the Wire bridge, and an
  optional WebCPP Codecs adapter.
- Format rules and policies stay apart: MongoDB's 16 MiB document size is an opt-in limit.

## Capabilities

### New Capabilities

- `bson` specifies the BSON 1.1 readers, views, encoders, limits, errors, the Wire mapping, the
  serializer, the bridge and the Codecs adapter.

### Modified Capabilities

None.

## Impact

- **Kind:** own. BSL-1.0, Copyright (c) 2026 WebCpp.org.
- **Implementation:** [reference implementation](reference/source/). The intended repository is
  webcpporg/bson (not created; the owner creates it).
- **Status:** draft. Local reference with tests, examples, documentation and release
  benchmarks. See [status](reference/STATUS.md) and the [verification plan](reference/plan.md).
- **Dependencies:** C++23, Boost 1.93 or newer (System, Charconv integer conversions, Describe,
  Mp11, Variant2, Container), WebCPP Config and WebCPP Wire. Optional: WebCPP Codecs (target
  `//codecs`). Tests only: Boost.JSON, to read the MongoDB BSON corpus.
- **Targets:** native, Emscripten, WASIp2 and WASIp3.
- **Licences:** the library is BSL-1.0. The MongoDB BSON corpus (CC BY-NC-SA 3.0 US) is committed
  unchanged in `test/external/bson-corpus` with its licence file and a provenance record, by the
  owner's decision of 2026-12-19 (design D12); the test `corpus` reads it on every target, and no
  BSL-1.0 file is derived from it.
