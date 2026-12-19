## Why

A single described type should convert consistently across CBOR and the other five data
formats. CBOR has a published API and a separate editable value change. The owner approved
a breaking migration into the unified library at the next incompatible release on 2026-12-19.

## What Changes

- Move CBOR into the real namespace `webcpp::data_formats::cbor` and the corresponding
  header subtree. Preserve the native parser, cursor, views, projections and streaming output.
- Offer Wire through `/webcpp/data_formats//cbor_wire`. The core has no Wire dependency.
  Share schema resolution, closed records, key order, typed input and resumable traversal.
- Offer complete conversions through `codecs::encode`, `codecs::decode<T>` and
  `codecs::decode_into`. Keep existing value traits ahead of Wire mappings.
- Keep tag semantics, exact numbers and the distinction between text and bytes. Refuse
  unsupported mappings. Preserve located errors and the diagnostic collector contract.
- Add encoder completion and borrowing sinks. Adapt generic events, stopping and resuming
  at event boundaries, and provide a pull serializer.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `cbor` gains the Wire binding, direct decoding, and the source migration.

## Impact

- **Kind:** own, header-only C++23, BSL-1.0, Copyright (c) 2026 WebCpp.org.
- **Implementation:** [unified CBOR mapping](https://github.com/webcpporg/proposals/tree/c74940f21e0574e8dbfba1b1ac53f155cc7b8f91/libraries/data_formats/openspec/changes/genesis/reference/source/include/webcpp/data_formats/cbor)
  and [migration record](reference/STATUS.md).
- **Status:** draft, dependent on Wire, the Codecs extension and the data_formats genesis.
- **Breaking change:** replace `webcpp::cbor`, the `webcpp/cbor` include root and
  `/webcpp/cbor` targets. Rebuild all consumers and update template specializations
  together. The old namespace has no alias. Published releases and the editable value
  team's branch remain unchanged.
