## ADDED Requirements

### Requirement: Data Formats ownership

The organization SHALL package Bencode, CBOR, MessagePack, BSON, Universal Binary JSON and
CSV in the single repository `webcpporg/data_formats`, registered as `libs/data_formats`.
The components SHALL own declarations in real namespaces named `bencode`, `cbor`,
`message_pack`, `bson`, `ubjson` and `csv` under `webcpp::data_formats`. Each component SHALL
own its header directory, entry header and B2 target. The package SHALL expose no namespace
aliases for components or former owners.

#### Scenario: Single release unit

- **WHEN** the superproject registers the Data Formats implementation
- **THEN** one submodule, one metadata entry and one B2 project cover all six components

#### Scenario: Real customization namespace

- **WHEN** a translation unit includes the Bencode entry header and opens `namespace webcpp::data_formats::bencode`
- **THEN** it opens the namespace that owns the Bencode declarations

### Requirement: Independent native selections

The root header SHALL load configuration only. Native component headers and B2 targets
SHALL leave siblings and Codecs out of their dependency graphs. The CBOR core SHALL also
exclude Wire, Document and Boost.JSON. Wire SHALL remain a separate library whose production
headers and target depend on no component or Codecs.

#### Scenario: CSV input in a small build

- **WHEN** a consumer selects `/webcpp/data_formats//csv` and includes `<webcpp/data_formats/csv.hpp>`
- **THEN** the native reader works without Codecs or headers from another component

#### Scenario: Optional CBOR integration

- **WHEN** the application selects only `/webcpp/data_formats//cbor`
- **THEN** native CBOR compiles without Wire, Codecs, Document or Boost.JSON

#### Scenario: Unrelated Wire consumer

- **WHEN** an application uses the Wire schema without the Data Formats include directory
- **THEN** no production Wire header requires a format implementation

### Requirement: One complete conversion contract

A component SHALL offer complete typed conversions through its optional Codecs adapter using
`webcpp::codecs::encode`, `webcpp::codecs::decode<T>` and `webcpp::codecs::decode_into` for
eligible values. Components SHALL NOT expose equivalent public local operations, including
`serialize` and `parse_into`. Specialized native views, projections, incremental parsers,
cursors, encoders and pull serializers SHALL retain their own interfaces.

#### Scenario: Reuse an existing destination

- **GIVEN** a destination whose container has spare capacity and a caller-selected allocator
- **WHEN** an eligible direct read succeeds within the available capacity
- **THEN** the decoded contents replace the previous logical value and the container retains its allocator and reusable storage

#### Scenario: Failure before and after dispatch

- **WHEN** configuration or input bounds prevent dispatch of a direct read
- **THEN** the destination is unchanged
- **WHEN** a dispatched read fails after publishing a prefix
- **THEN** the error is preserved and the destination remains valid for reuse or destruction even if the prefix remains

#### Scenario: Owning decode

- **WHEN** a decoder detects trailing input after a complete single-root value
- **THEN** `codecs::decode<T>` reports failure and publishes no value

### Requirement: CBOR release boundary

The published CBOR namespace, headers, configuration macros and targets SHALL move together
at the next incompatible release. The family SHALL provide no old namespace alias, forwarding
header, compatibility target or ABI bridge. Migration instructions SHALL require rebuilding
all translation units.

#### Scenario: Migrated CBOR client

- **WHEN** a client migrates from `<webcpp/cbor.hpp>` and `webcpp::cbor`
- **THEN** the client includes `<webcpp/data_formats/cbor.hpp>`, uses `webcpp::data_formats::cbor` and links `/webcpp/data_formats//cbor`

#### Scenario: Former API unavailable

- **WHEN** a consumer of the new family alone names `webcpp::cbor`
- **THEN** no compatibility declaration resolves the old name
