## ADDED Requirements

### Requirement: Format family facade

A format family library MAY group format libraries under `webcpp::<family>`. Its headers SHALL
contain only namespace aliases, one per format library, each in its own header
`<webcpp/<family>/<entry>.hpp>` that includes only the aliased library. Every symbol SHALL keep its
single owner `webcpp::<library>`. The family SHALL provide one b2 target per entry and its
convenience header SHALL include no format.

#### Scenario: One format does not import another

- **WHEN** a translation unit includes `<webcpp/data_formats/bencode.hpp>`
- **THEN** no header of cbor, message_pack, bson, ubjson or csv is included

#### Scenario: A specialization through the alias belongs to the owner

- **WHEN** an application specializes `webcpp::data_formats::bencode::adapters::field_name<&T::m>`
  in a header used by two translation units
- **THEN** `webcpp::bencode::adapters::field_name<&T::m>` names the same specialization in both

#### Scenario: An alias cannot be reopened

- **WHEN** code declares `namespace webcpp::data_formats::bencode { ... }`
- **THEN** the program fails to compile
