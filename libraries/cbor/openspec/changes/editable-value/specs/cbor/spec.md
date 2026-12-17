## ADDED Requirements

### Requirement: Editable CBOR value

The optional DOM SHALL support independently owned arrays, maps with arbitrary keys, binary and UTF-8 strings, the full integer range, IEEE payloads, booleans, null, undefined, simple values and tags. It SHALL use allocator-aware storage. Arrays, maps and tags SHALL be structured.

#### Scenario: Typed editing

- **WHEN** a caller edits a nested byte string in a copy of a Jade request
- **THEN** the original SHALL retain its bytes and the copy SHALL encode a binary field.

#### Scenario: Distinct map keys

- **WHEN** integer 1, text "1" and a one-byte string containing 0x31 are used as keys
- **THEN** all three SHALL be independently addressable and a duplicate SHALL fail.

### Requirement: Checked access and exact conversion

Accessors SHALL distinguish exact stored data from checked numeric conversion. Primary result operations SHALL work in builds without exceptions.

#### Scenario: Numeric boundaries

- **WHEN** the caller extracts -2^64 as int64 or converts 2^53 + 1 to double
- **THEN** the conversions SHALL fail and the original integers SHALL remain intact.

#### Scenario: Temporary ownership

- **WHEN** a client tries to borrow a mapped value or array element using `try_at` on a temporary owner
- **THEN** the expression SHALL be ill-formed.

#### Scenario: Editing UTF-8 text

- **WHEN** the appended suffix ends in an incomplete code point
- **THEN** the operation SHALL fail without changing the original text.

### Requirement: Native input and output

The DOM SHALL reuse the CBOR reader and writer, accept fragmented input, reject trailing bytes in strict mode, and expose owned diagnostics independent of input lifetime.

#### Scenario: WebAuthn credential

- **WHEN** an application decodes the EC2 credential public key and selects map key -2
- **THEN** the 32-byte x coordinate SHALL be returned as bytes, including on Emscripten, WASIp2 and WASIp3.

#### Scenario: Frame boundaries

- **WHEN** the last input chunk contains a second root
- **THEN** `write` SHALL reject trailing data, while `write_some` SHALL stop at the first root and return the number of consumed octets.

#### Scenario: Truncation

- **WHEN** a valid prefix is followed by a call to `finish` before the last item completes
- **THEN** the owning parser SHALL report unexpected EOF, keep the first failure until reset and withhold any partial tree.

#### Scenario: Deterministic output

- **WHEN** a map is serialized with either deterministic profile
- **THEN** encoded keys SHALL follow the requested profile and the original iteration order of the editable tree SHALL remain unchanged.

### Requirement: Reproducible documentation and browser evidence

The guide SHALL describe the RFCs, include examples and Boost.JSON references, and distinguish shared code from analogous APIs. Measurements SHALL identify versions, input, timing and memory metrics. The Emscripten test tree SHALL include Chrome and Firefox checks with pure JavaScript comparisons.

#### Scenario: Browser comparison

- **WHEN** a developer runs each browser comparison
- **THEN** it SHALL check equivalent data before reporting timings and identify the browser and measured implementations.
