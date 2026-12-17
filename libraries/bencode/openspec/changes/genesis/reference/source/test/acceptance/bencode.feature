Feature: Bencode preserves identity and writes canonical values

  @B01
  Scenario: Four native kinds
    Given a default value
    When the writer emits it
    Then the complete encoding is i0e

  @B02
  Scenario: Exact decimals
    Given i18446744073709551616e
    When a client requests uint64_t
    Then conversion fails and the original digits remain available

  @B03
  Scenario: Opaque octets
    Given all 256 byte values
    When a byte string passes through the writer and parser
    Then the payload is byte identical

  @B04
  Scenario: Dictionary identity
    Given d1:ai1e1:ai2ee
    When either reader policy runs
    Then the duplicate is rejected before publishing a tree or index

  @B05
  Scenario: Canonical profile
    Given 03:abc
    When the caller inspects and explicitly materializes the root
    Then the original contains six bytes and the new canonical output is 3:abc

  @B06
  Scenario: Framing
    Given i0eX
    When a caller reads the prefix
    Then three bytes are consumed and X stays with the caller

  @B07
  Scenario: Incremental equivalence
    Given a length followed by a partial payload
    When the caller sends an empty fragment then finishes
    Then the empty write leaves the parser live and finish reports incomplete_string

  @B08
  Scenario: Event control
    Given a handler pausing at a payload fragment
    When processing resumes with the unconsumed suffix
    Then no accepted fragment is repeated

  @B09
  Scenario: Indexed source
    Given d4:infod4:name1:xee
    When a caller asks for the encoding of info
    Then the span aliases input bytes seven through seventeen inclusive

  @B10
  Scenario: Ownership and allocation
    Given a nested value allocated in a local arena
    When a copy is made with an independent allocator and the source expires
    Then the copy remains usable without the original buffer or arena

  @B11
  Scenario: Bounded processing
    Given the permitted depth is one
    When a second list opens inside a list
    Then the reader fails at that opening byte

  @B12
  Scenario: Container ranges
    Given a dictionary built in reverse order
    When a ranges algorithm reads its keys
    Then the sequence is strictly increasing and no key is assignable through iteration

  @B13
  Scenario: Canonical output
    Given a nested value and a single-byte output span
    When the serializer is drained to completion
    Then concatenating its chunks gives the complete canonical encoding

  @B14
  Scenario: Delivery and failure
    Given a two-byte destination
    When the caller tries to serialize integer zero
    Then insufficient_buffer is reported and both bytes remain intact

  @B15
  Scenario: Customization
    Given a type providing only a write direction
    When a consumer requests reading that type
    Then the unsupported expression is excluded by constraints

  @B16
  Scenario: Diagnostics
    Given a complete reader sees i0eX
    When the diagnostic is inspected
    Then the code is trailing_data and the absolute offset is three

  @B17
  Scenario: Facades and boundaries
    Given the same DOM and compatible limits
    When both whole-value paths succeed
    Then their canonical bytes agree

  @B18
  Scenario: Qualification
    Given only native evidence is available
    When a reviewer checks the target matrix
    Then Wasm targets remain unverified
