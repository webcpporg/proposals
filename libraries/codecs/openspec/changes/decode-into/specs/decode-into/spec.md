## ADDED Requirements

### Requirement: Read a complete input into caller storage

Codecs SHALL expose `decode_into(format, input, destination)` returning `result<void>`
for a mutable public value whose permitted value codec implements the direct hook
with the correct byte or text view. It SHALL dispatch directly without constructing,
moving or assigning a complete temporary value. The hook SHALL preserve the destination's
allocator and replace the logical contents on success. The caller SHALL provide input
disjoint from storage modified during conversion.

The format SHALL satisfy `codecs::format`. A refused direct pair SHALL
be excluded before instantiating its value codec or deducing the return
type of an owning hook for an excluded inner link.

For a declared destination, Codecs SHALL apply the existing `value_formats`
rules in the decode direction, including the `has_format` override, composition
and any `has_reason` refusal. Direct decoding SHALL require no owning decode.
Eligibility as byte storage SHALL NOT override a value declaration.

#### Scenario: A listed type lacks a format name

- **WHEN** the value lists a type without a format name and the pair provides a direct hook
- **THEN** direct decoding does not participate in overload resolution

#### Scenario: A composition has an excluded inner pair

- **WHEN** a composition relies on an inner format that the value excludes
- **THEN** checking direct availability yields false without instantiating the excluded inner decoder

#### Scenario: Only the direct operation exists

- **WHEN** a non-movable public destination lists the format and supplies only a matching direct hook
- **THEN** the caller can decode into that destination without enabling an owning decode

#### Scenario: A separate byte decoder is available

- **WHEN** a fixed byte destination has a matching direct hook but its declaration excludes the format
- **THEN** direct decoding is absent from overload resolution even if owning byte decoding is available

#### Scenario: Directional restriction

- **WHEN** a declaration admits the format through `has_format` and refuses only encoding
- **THEN** a matching direct hook remains available for decoding
- **AND** a refusal in the decode direction instead excludes the direct hook

#### Scenario: A retained buffer

- **WHEN** a caller reads two values into a non-movable destination with a reserved vector and enough capacity
- **THEN** the second successful read replaces the first contents and retains the resource and buffer

#### Scenario: Missing or incompatible hook

- **WHEN** a value codec provides only an owning decode, the destination is const or secret, or the input kind does not match
- **THEN** the operation does not participate in overload resolution

### Requirement: Failure ordering and diagnostics

A public call SHALL enter the operation once, check configuration before the decode
input bound and enforce both before calling the hook. Either refusal SHALL leave
the destination unchanged. After dispatch the destination SHALL remain valid for
destruction and reuse on failure, with partial updates permitted. The hook's error
SHALL reach the caller unchanged. The owning decode SHALL publish no partial value.

#### Scenario: Configuration wins

- **WHEN** both configuration and input length are invalid
- **THEN** the caller receives the configuration error, the entry counter increases by one and the destination is unchanged

#### Scenario: Length bound

- **WHEN** a valid configuration receives an input one element past the stated bound
- **THEN** the result is `input_too_long` and the hook does not run

#### Scenario: Failure and recovery

- **WHEN** the hook writes a prefix and rejects the next element
- **THEN** the prefix may remain, the original error is reported and the same object accepts the next valid input

#### Scenario: Typed text

- **WHEN** a value codec of text accepts a complete character sequence
- **THEN** the hook receives a string view with the same text and a reference to the original destination

### Requirement: Value output size refusal

For a value codec, after configuration and encode checks pass, Codecs SHALL
interpret `SIZE_MAX` from the encoded size as `input_too_long` before inspecting
span capacity. A representable size exceeding the span SHALL yield
`output_too_small`. Neither refusal SHALL invoke the writer or modify caller
storage. The rule SHALL apply to byte and text output.

#### Scenario: Refused size with a supplied buffer

- **WHEN** the value codec reports `SIZE_MAX` and the caller provides a two-element span
- **THEN** the result is `input_too_long`, the writer call count is zero and the span is unchanged

#### Scenario: Valid size and a short buffer

- **WHEN** a value codec reports three elements and the caller provides two
- **THEN** the result is `output_too_small`, the writer call count is zero and the span is unchanged

### Requirement: Explicit input extent

A value codec MAY opt into `requires_counted_input`. For such a codec both typed reads
SHALL exclude built-in character arrays from overload resolution. Explicitly sized views
SHALL preserve interior zero bytes. Other codecs SHALL retain the existing literal rules.

#### Scenario: Embedded zeroes

- **GIVEN** a binary document with zero bytes inside a character array
- **WHEN** the selected adapter requires counted input
- **THEN** both direct and owning reads require the caller to supply an explicit extent
- **AND** an explicitly sized view includes every zero byte
