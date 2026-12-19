## Why

Applications use several wire encodings for the same C++ types. Separate release units would
repeat test infrastructure and documentation, and a namespace facade would give each symbol
two spellings. One library can keep a native grammar for each encoding while sharing a schema,
conversion contracts, release and qualification process.

## What Changes

- Add one header-only library in `webcpporg/data_formats` with six independently selectable
  components named `bencode`, `cbor`, `message_pack`, `bson`, `ubjson` and `csv`.
- Keep Wire in its own repository. A native CBOR consumer can opt into Wire separately.
- Keep each format's native parser, cursor, view, projection, encoder and pull serializer.
  Offer complete typed conversions through the optional Codecs extension.
- Migrate published CBOR names and headers at the next incompatible release. Remove the
  previous facade and expose no compatibility aliases.

## Capabilities

### New Capabilities

- `data_formats` defines component boundaries, complete conversion behavior and the six
  grammar contracts.

### Modified Capabilities

None in this root. The organization decision, Codecs extension and CBOR migration have
separate change records.

## Impact

- **Kind:** own. BSL-1.0, Copyright (c) 2026 WebCpp.org. The MongoDB test corpus retains
  its separate license and provenance.
- **Implementation:** [family reference](reference/source/) with a shared build, per-format
  targets and independent entry headers.
- **Status:** draft. [Qualification and migration](reference/STATUS.md) distinguish the
  original component evidence from runs of the integrated tree.
- **Dependencies:** C++23, Boost 1.93, Config and selected components of Wire, Charconv,
  Codecs, Boost.JSON and Document.
- **Targets:** native, Emscripten, WASIp2 and WASIp3.
