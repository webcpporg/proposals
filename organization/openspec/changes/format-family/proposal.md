## Why

A user working with several encodings needs one place to find the formats, one way to
convert complete values and a way to select a single grammar. The original alias prototype
left the declarations, specializations and releases in separate libraries. The owner chose
one library with real component namespaces and a separate, format-independent Wire library.

## What Changes

- Package Bencode, CBOR, MessagePack, BSON, Universal Binary JSON and CSV together in
  `webcpporg/data_formats`, registered once at `libs/data_formats`. Give each component a
  directory, a real namespace under `webcpp::data_formats` and an independent B2 target.
- Let the root header load configuration only. Keep native CBOR independent of Wire and
  make Codecs optional for every component.
- Apply the owner's option D for Codecs decision 31. Complete typed conversions use
  `webcpp::codecs::encode`, `webcpp::codecs::decode<T>` and `webcpp::codecs::decode_into`.
  Retain native views, projections, streaming parsers, cursors, encoders and serializers.
- **BREAKING** Move the published CBOR API to `webcpp::data_formats::cbor` at the next
  incompatible release. Change the headers, targets and configuration switches together.
  Provide no forwarding headers, old namespace aliases or duplicate conversion verbs.

## Capabilities

### New Capabilities

None in this root. The [Data Formats genesis](../../../../libraries/data_formats/openspec/changes/genesis/proposal.md)
specifies the components and their native contracts.

### Modified Capabilities

- `organization` gains packaging, dependency and migration requirements for Data Formats.

## Impact

- **Kind:** organization. The C++23 headers and verification tools use BSL-1.0. The BSON
  corpus retains its separate license.
- **Implementation:** the [single reference tree](../../../../libraries/data_formats/openspec/changes/genesis/reference/source/)
  and the [organization checks](reference/tools/check_family.py) share one source of declarations.
- **Status:** draft. [Reference status](reference/STATUS.md) records checks and remaining work.
- **Dependencies:** the [Wire genesis](../../../../libraries/wire/openspec/changes/genesis/proposal.md)
  and the [Codecs direct read extension](../../../../libraries/codecs/openspec/changes/decode-into/proposal.md).
- **Compatibility:** published CBOR consumers must migrate and rebuild. Superproject
  registration, publication and the release date remain separate integration steps.
