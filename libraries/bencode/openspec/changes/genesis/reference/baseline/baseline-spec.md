> Historical owning reference. For current decisions see [the candidate design](../../design.md).

## ADDED Requirements

### Requirement: B01 Four native kinds

A value SHALL represent exactly an integer, a byte string, an array or an object. Default construction MUST yield integer zero.

#### Scenario: B01 Four native kinds

- **GIVEN** a default value
- **WHEN** the writer emits it
- **THEN** the complete encoding is i0e

### Requirement: B02 Exact decimals

Integers MUST retain all decimal digits up to the configured budget and reject a plus sign, negative zero, missing digits and redundant zeroes. Narrowing MUST be checked.

#### Scenario: B02 Exact decimals

- **GIVEN** i18446744073709551616e
- **WHEN** a client requests uint64_t
- **THEN** conversion fails and the original digits remain available

### Requirement: B03 Opaque octets

Byte lengths SHALL count octets. The library MUST preserve NUL and high bytes without transcoding.

#### Scenario: B03 Opaque octets

- **GIVEN** all 256 byte values
- **WHEN** a byte string passes through the writer and parser
- **THEN** the payload is byte identical

### Requirement: B04 Object identity

The reader MUST require distinct, strictly increasing keys compared as unsigned byte sequences in every mode. Iteration SHALL protect keys.

#### Scenario: B04 Object identity

- **GIVEN** d1:ai1e1:ai2ee
- **WHEN** either reader policy runs
- **THEN** the duplicate is rejected before publishing a tree or index

### Requirement: B05 Canonical profile

The default reader MUST reject nonminimal lengths. Explicit inspection SHALL preserve source and report nonminimal lengths while still validating the entire root.

#### Scenario: B05 Canonical profile

- **GIVEN** 03:abc
- **WHEN** the caller inspects and explicitly materializes the root
- **THEN** the original contains six bytes and the new canonical output is 3:abc

### Requirement: B06 Framing

Complete reads MUST reject trailing data. Prefix reads SHALL consume exactly one root, including its terminator.

#### Scenario: B06 Framing

- **GIVEN** i0eX
- **WHEN** a caller reads the prefix
- **THEN** three bytes are consumed and X stays with the caller

### Requirement: B07 Incremental equivalence

Arbitrary partitions and empty writes MUST preserve the accepted tree or first terminal error. Only explicit end of input SHALL diagnose truncation.

#### Scenario: B07 Incremental equivalence

- **GIVEN** a length followed by a partial payload
- **WHEN** the caller sends an empty fragment then finishes
- **THEN** the empty write leaves the parser live and finish reports incomplete_string

### Requirement: B08 Event control

Parsing SHALL support typed handlers with bounded fragment lifetimes. A pause MUST accept exactly one callback and preserve pending work. Errors SHALL persist until reset.

#### Scenario: B08 Event control

- **GIVEN** a handler pausing at a payload fragment
- **WHEN** processing resumes with the unconsumed suffix
- **THEN** no accepted fragment is repeated

### Requirement: B09 Indexed source

Views MUST validate the requested root before publication, retain exact half-open byte ranges and borrow immutable input. Borrowing functions SHALL reject temporary owning ranges.

#### Scenario: B09 Indexed source

- **GIVEN** d4:infod4:name1:xee
- **WHEN** a caller asks for the encoding of info
- **THEN** the span aliases input bytes seven through seventeen inclusive

### Requirement: B10 Ownership and allocation

An owning value SHALL have independent copy semantics, valid moved-from state, and allocator-aware children. External resources MUST remain live.

#### Scenario: B10 Ownership and allocation

- **GIVEN** a nested value allocated in a local arena
- **WHEN** a copy is made with an independent allocator and the source expires
- **THEN** the copy remains usable without the original buffer or arena

### Requirement: B11 Bounded processing

Readers and writers SHALL check arithmetic, depth, byte and count budgets before exceeding them. Supplied workspace exhaustion MUST be distinguishable from malformed input.

#### Scenario: B11 Bounded processing

- **GIVEN** the permitted depth is one
- **WHEN** a second array opens inside an array
- **THEN** the reader fails at that opening byte

### Requirement: B12 Container ranges

Arrays MUST support sized random access and objects sorted read-only iteration with keyed mutation. Indexed child iterators SHALL support independent forward traversal.

#### Scenario: B12 Container ranges

- **GIVEN** an object built in reverse order
- **WHEN** a ranges algorithm reads its keys
- **THEN** the sequence is strictly increasing and no key is assignable through iteration

### Requirement: B13 Canonical output

A canonical writer MUST emit one minimal representation for equal supported values. Buffer, iterator, sink and incremental destinations SHALL agree on success.

#### Scenario: B13 Canonical output

- **GIVEN** a nested value and a single-byte output span
- **WHEN** the serializer is drained to completion
- **THEN** concatenating its chunks gives the complete canonical encoding

### Requirement: B14 Delivery and failure

A fixed buffer too small for a repeatable DOM MUST stay unchanged. A failing sink SHALL preserve the count of bytes already accepted.

#### Scenario: B14 Delivery and failure

- **GIVEN** a two-byte destination
- **WHEN** the caller tries to serialize integer zero
- **THEN** insufficient_buffer is reported and both bytes remain intact

### Requirement: B15 Customization

Conversion SHALL support independent read and write directions, reject ambiguous implicit mappings and preserve byte lengths and integer ranges.

#### Scenario: B15 Customization

- **GIVEN** a type providing only a write direction
- **WHEN** a consumer requests reading that type
- **THEN** the unsupported expression is excluded by constraints

### Requirement: B16 Diagnostics

Recoverable failures MUST identify stage, stable code and applicable offset and progress without echoing payload data.

#### Scenario: B16 Diagnostics

- **GIVEN** a complete reader sees i0eX
- **WHEN** the diagnostic is inspected
- **THEN** the code is trailing_data and the absolute offset is three

### Requirement: B17 Facades and boundaries

DOM facades and the optional Codecs bridge MUST agree in their common domain. Core headers SHALL be independent of Codecs, I/O, cryptography and protocols.

#### Scenario: B17 Facades and boundaries

- **GIVEN** the same DOM and compatible limits
- **WHEN** both whole-value paths succeed
- **THEN** their canonical bytes agree

### Requirement: B18 Qualification

The project MUST record separate results for each tested platform and configuration. Unknown outcomes SHALL stay open.

#### Scenario: B18 Qualification

- **GIVEN** only native evidence is available
- **WHEN** a reviewer checks the target matrix
- **THEN** Wasm targets remain unverified
