## ADDED Requirements

### Requirement: Read a complete input into caller storage

Codecs SHALL expose `decode_into(format, input, destination)` returning `result<void>`
for a mutable public value whose permitted value codec implements the direct hook
with the correct byte or text view. It SHALL dispatch directly without constructing,
moving or assigning a complete temporary value. The hook SHALL preserve the destination's
allocator and replace the logical contents on success. The caller SHALL provide input
disjoint from storage modified during conversion.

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

### Requirement: Explicit input extent

A value codec MAY opt into `requires_counted_input`. For such a codec both typed reads
SHALL exclude built-in character arrays from overload resolution. Explicitly sized views
SHALL preserve interior zero bytes. Other codecs SHALL retain the existing literal rules.

#### Scenario: Embedded zeroes

- **GIVEN** a binary document with zero bytes inside a character array
- **WHEN** the selected adapter requires counted input
- **THEN** both direct and owning reads require the caller to supply an explicit extent
- **AND** an explicitly sized view includes every zero byte
