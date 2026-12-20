## ADDED Requirements

### Requirement: Wire mapping target
The library SHALL provide the optional target `/webcpp/data_formats//cbor_wire` and the header `webcpp/data_formats/cbor/adapters/wire.hpp`, and CBOR headers outside that adapter subtree SHALL exclude Wire. Whole-value conversion of Wire types SHALL be offered only through `codecs::encode`, `codecs::decode<T>` and `codecs::decode_into`, in `webcpp/data_formats/cbor/adapters/wire/codecs.hpp`, which also needs `/webcpp/data_formats//cbor_codecs`; a type with a `value_traits` codec in either direction SHALL keep that codec.

#### Scenario: One description, every path
- **WHEN** a described record whose member `size` is renamed `length` through `wire::field_name` is encoded with `codecs::encode` under the core deterministic profile
- **THEN** the bytes are `a2 64 6e 61 6d 65 64 64 65 6d 6f 66 6c 65 6e 67 74 68 18 2a`, and `codecs::decode<T>`, `codecs::decode_into`, push parsing through `adapters::typed_reader`, `adapters::project` over a view and the pull serializer at every buffer size all agree with them

### Requirement: Exact and closed mapping
Integers SHALL convert exactly with `number_out_of_range` beyond the target, floats SHALL keep their width and refuse an inexact narrowing with `unsupported_representation`, text and byte strings SHALL never fill each other, a tagged item SHALL be `type_mismatch` on every input path, and records SHALL refuse unknown, missing and repeated keys with `unknown_field`, `missing_field` and `duplicate_key` unless unknown keys are ignored. A destination that refuses an entry SHALL report `sink_rejected`.

#### Scenario: Tags and malformed keys
- **WHEN** a record is decoded from a map whose value carries tag 0, or whose text key holds invalid UTF-8
- **THEN** Codecs decoding reports `type_mismatch` at the tag's offset or `invalid_utf8` at the offending byte, and projection reports the same code under both unknown-key policies

### Requirement: Generic events and cursor
`adapters::wire_handler` SHALL deliver at most one generic event per native event, so that `wire::flow::stop` stops after exactly that event and resuming never repeats or loses one. `adapters::wire_cursor` SHALL satisfy `wire::event_cursor`, and every constructor and `reset` SHALL report a priming failure through an error code.

#### Scenario: A priming failure is not an end
- **WHEN** a cursor is constructed over empty input in single-root mode
- **THEN** its error code is `unexpected_eof`, and no constructor without an error code exists

### Requirement: Projection stack on WebAssembly
A projection SHALL recurse only per nesting level of the destination type, and a destination seven container levels deep SHALL project, decode and encode with a 64 KiB stack in a debug build on every WebAssembly target.

#### Scenario: The stack canary
- **WHEN** the test `cbor_wire_stack` runs on wasip2, wasip3 and Emscripten with the stack pinned to 64 KiB
- **THEN** it passes in both exception modes

### Requirement: Representation on forwarding

The binding SHALL preserve a non-preferred head on forwarding or report an error
before emitting a replacement head. It SHALL retain any sticky priming error until reset.

#### Scenario: A wide encoding of a small integer

- **WHEN** an input integer uses a wider head than necessary
- **THEN** the bridge preserves the original width or refuses the event without normalizing it

## MODIFIED Requirements

### Requirement: Library foundation and owned diagnostics

The library SHALL implement the library foundation and owned diagnostics contract in reference/spec.md, without replacing its detailed guarantees with weaker behavior. Publish explicit error numbers and a Boost.System category, bounded diagnostic formatting into caller storage and ADL throwing-accessor integration. Configuration includes webcpp/config.hpp first; core dependencies exclude DOM/codecs.

#### Scenario: Observable contract 1

- **WHEN** the corresponding acceptance cases are exercised against the reference implementation
- **THEN** the following behavior SHALL hold: A diagnostic copied out of a destroyed source retains code and offsets. Invalid runtime capacities fail before reading even empty input. A path of 18 components retains the first 16 and sets path_truncated. Header-only and exception-disabled consumers compile.

At the next incompatible release the library SHALL expose CBOR as a real namespace
`webcpp::data_formats::cbor` in `webcpporg/data_formats`. The core header SHALL be
`<webcpp/data_formats/cbor.hpp>` and the core target SHALL be
`/webcpp/data_formats//cbor`. The migration SHALL preserve the grammar, error
numbers and error category identity. It SHALL provide no alias for the old namespace.

#### Scenario: Core without optional adapters

- **WHEN** a consumer selects only the CBOR core and uses a native cursor
- **THEN** the translation unit needs no other format, Wire, Codecs or DOM adapter

### Requirement: Codecs value bridge, contexts and diagnostic entry hook

The library SHALL implement the codecs value bridge, contexts and diagnostic entry hook contract in reference/spec.md, without replacing its detailed guarantees with weaker behavior. Patch the codecs public operation boundary in an isolated dependency checkout, with a reference patch and exact base pin. Implement counting/writing passes through the existing value_codec contract. Keep output allocation separate from DOM context; wrappers forward entry exactly once.

#### Scenario: Observable contract 10

- **WHEN** the corresponding acceptance cases are exercised against the reference implementation
- **THEN** the following behavior SHALL hold: Custom value traits encode/decode through codecs only. Standalone encoded_size preserves collector; every public conversion clears it once before even short output/token rejection. Native failures preserve custom-traits path capacity. Nested adapters work in either order. Unsupported directions are constrained at compile time.

For a supported Wire destination the bridge SHALL decode directly into caller storage,
preserve its allocator and reuse available capacity. Configuration and input budget
failures SHALL leave the destination unchanged. Later failures MAY leave partial
updates in a reusable destination. A type with explicit value traits SHALL retain
their precedence without a decode-and-assign fallback.

#### Scenario: Refuse an oversized complete array

- **GIVEN** a destination containing `[9, 8]` and a two-byte read budget
- **WHEN** the caller decodes `82 01 02` into it
- **THEN** the collector reports `size_limit` at offset zero without a path, the destination retains both elements and a three-byte retry reuses the allocation

#### Scenario: Reuse after a rejected record

- **WHEN** a caller supplies a destination with reserved storage, decodes a malformed record and then a valid one
- **THEN** each operation clears the collector once, the first reports the located error and the second replaces the logical contents using the same allocator
