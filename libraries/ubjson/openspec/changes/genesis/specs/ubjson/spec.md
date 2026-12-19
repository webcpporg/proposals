## ADDED Requirements

### Requirement: U01 Draft 12 markers only

The grammar SHALL accept exactly the Draft 12 markers `Z N T F i U I l L d D H C S [ ] { } $ #`
in their positions and SHALL refuse every other byte where a marker is expected, including the
BJData markers `u m M h B` and the Draft 8 markers `E s a o A`, with `invalid_marker` at the
offset of the byte.

#### Scenario: U01 A BJData marker

- **GIVEN** the input `75 01 00`
- **WHEN** any reader reads it
- **THEN** it fails with `invalid_marker` at offset 0

### Requirement: U02 Numbers

Integers and floats SHALL be read big-endian with their exact widths; every bit pattern SHALL be
accepted, including non-minimal integer markers, negative zero, infinities and NaN with its
payload.

#### Scenario: U02 A non-minimal integer

- **WHEN** the input `4c 00 00 00 00 00 00 00 05` is read
- **THEN** the value is the integer 5 with the marker `L`

### Requirement: U03 High-precision numbers

The text of `H` SHALL follow the JSON number grammar (no sign `+`, no leading zero, no bare dot,
no empty text, ASCII digits only) and SHALL be refused with `invalid_number` otherwise. Views
SHALL keep the spelling. Conversion to an integer type SHALL be exact by value: an integral
value converts, any other value is `unsupported_value`, a value outside the type is
`integer_overflow`.

#### Scenario: U03 An integral value spelled with an exponent

- **GIVEN** the input `48 55 05 31 2e 30 65 31` (the text `1.0e1`)
- **WHEN** it is converted to `int`
- **THEN** the result is 10 and the view's spelling is still `1.0e1`

#### Scenario: U03 The specification's own erratum

- **WHEN** the input `48 55 0a 2d 31 2e 39 33 2b 45 31 39 30` (`-1.93+E190`) is read
- **THEN** it fails with `invalid_number`

### Requirement: U04 Characters

A `C` value SHALL be a byte from 0 to 127 and SHALL be refused with `invalid_char` above 127,
also as an element of an optimized `C` array.

#### Scenario: U04 A char above 127

- **WHEN** the input `43 80` is read
- **THEN** it fails with `invalid_char` at offset 1

### Requirement: U05 Strings and keys

Strings and object keys SHALL be well-formed UTF-8 (no overlong form, surrogate, value above
U+10FFFF, stray continuation or truncated sequence) and MAY contain zero bytes. Object keys SHALL
be a length and text without the `S` marker.

#### Scenario: U05 A key with an S marker

- **WHEN** the input `7b 53 55 01 61 54 7d` is read
- **THEN** it fails with `key_expected` at offset 1

### Requirement: U06 Lengths and counts

Lengths and counts SHALL use one of `i U I l L`; a negative value SHALL be `negative_length`, any
other marker `invalid_length`, and a value above the configured budget or the addressable size
`size_limit_exceeded` or `element_limit_exceeded`, before any allocation.

#### Scenario: U06 A huge string length

- **WHEN** the input `53 4c 7f ff ff ff ff ff ff ff` is read
- **THEN** it fails with `size_limit_exceeded` at offset 1 and nothing is allocated for it

### Requirement: U07 Optimized containers

A type after `$` SHALL be a value or container marker other than `N`, checked when the header is
read even for a zero count, and SHALL be followed by `#` and a count; elements of an optimized
container SHALL have no marker; optimized arrays of `Z`, `T` and `F` SHALL have no payload.

#### Scenario: U07 No-op as a type

- **WHEN** the input `5b 24 4e 23 55 00` is read
- **THEN** it fails with `invalid_container_type` at offset 2

#### Scenario: U07 A type without a count

- **WHEN** the input `5b 24 55 55 01 5d` is read
- **THEN** it fails with `missing_count` at offset 3

### Requirement: U08 Counted containers

A counted container SHALL end right after its last element and SHALL NOT consume a closing
marker, which then belongs to the parent.

#### Scenario: U08 A close after a counted array

- **WHEN** the input `7b 55 01 61 5b 23 55 00 5d 7d` is read
- **THEN** it fails with `unexpected_close` at offset 8

### Requirement: U09 No-op placement

A no-op byte SHALL be skipped before and after the root, at element and key positions and
between a key and its value of an unoptimized container, and SHALL never count as an element; a
document of only no-op bytes SHALL be `incomplete`.

#### Scenario: U09 A no-op in a counted array

- **WHEN** the input `5b 23 55 02 4e 55 01 55 02` is read
- **THEN** the value is the array `[1, 2]`

### Requirement: U10 Framing

A single-root reader SHALL accept exactly one root followed only by no-op bytes and SHALL report
`trailing_data` at the first other byte; the cursor SHALL also read a sequence of roots on
request; the push parser SHALL consume one root and leave the suffix to its caller.

#### Scenario: U10 Two roots

- **WHEN** a single-root reader reads `5a 5a`
- **THEN** it fails with `trailing_data` at offset 1

### Requirement: U11 Logical budgets

Element and value budgets SHALL count logical elements and SHALL charge a declared count when the
header is read, so a container without payload bytes cannot exceed them.

#### Scenario: U11 Many nulls from few bytes

- **WHEN** the input `5b 24 5a 23 4c 7f ff ff ff ff ff ff ff` is read with default limits
- **THEN** it fails with `element_limit_exceeded` at offset 4

### Requirement: U12 One grammar, any fragmentation

The push parser, the cursor, the index builder and typed parsing SHALL step one token machine and
SHALL accept the same documents with the same errors at the same offsets; the push parser SHALL
give the same complete events (fragments concatenated), error, offset and consumed count for every
split of its input.

#### Scenario: U12 Every split

- **GIVEN** any vector of the checklist
- **WHEN** it is written to the push parser in two pieces at every position
- **THEN** the complete events, the error, its offset and the consumed count equal those of one
  write

### Requirement: U13 Push parser

`basic_parser<Handler>` SHALL deliver named callbacks returning `bool` with an error code, SHALL
deliver string, key and number fragments when input ends inside them, SHALL keep its first error
until reset, and SHALL deliver native events to a handler that declares `on_event` and suspend
after an event when the handler reports `paused()`.

#### Scenario: U13 A refused callback

- **WHEN** a handler returns false from a callback without setting an error
- **THEN** the write fails with `handler_error` at the event's offset and later writes report it

### Requirement: U14 Cursor

The cursor SHALL be primed by its constructor, SHALL report a truncated input as `incomplete`
distinct from the normal end, SHALL keep its failure, SHALL skip a subtree with `skip`, and SHALL
satisfy `wire::event_cursor` through a conversion of its native event.

#### Scenario: U14 The Wire pump

- **WHEN** `wire::drive` runs a key-printing visitor over a cursor
- **THEN** every key is printed once with its depth

### Requirement: U15 Views

`parse_view` SHALL publish an index only for a completely valid input, SHALL give each value its
exact encoded interval, SHALL address the elements of optimized fixed-size arrays without index
slots, and SHALL refuse temporary inputs and rvalue documents at compile time.

#### Scenario: U15 The mission fixture as binary

- **WHEN** `5b 24 55 23 55 02 01 02` is indexed
- **THEN** `as_binary()` borrows the two bytes `01 02` and `at(1)` converts to 2

### Requirement: U16 Encoder

The encoder SHALL write one complete token per call or refuse the call without writing, SHALL
keep its first error until reset, SHALL use the smallest integer markers, SHALL write an
unsigned value above the int64 range as `H`, and SHALL check UTF-8, number text, counts, key
positions and closing calls.

#### Scenario: U16 Too many elements

- **GIVEN** an array opened with a count of 1 that already holds one element
- **WHEN** another element is written
- **THEN** the call fails with `count_mismatch` and nothing is written

### Requirement: U17 Non-finite values

The encoder SHALL refuse infinity and NaN with `unsupported_value` by default, SHALL write their
bits with `non_finite::preserve`, and SHALL write `Z` with `non_finite::null`.

#### Scenario: U17 The default

- **WHEN** a NaN double is written with default options
- **THEN** the call fails with `unsupported_value`

### Requirement: U18 Pull serializer

`serializer` SHALL write the same bytes as `serialize` for every buffer size, SHALL report a
zero-capacity read as `insufficient_buffer` without progress, SHALL keep a failure until reset,
and SHALL be reusable for another value after reset.

#### Scenario: U18 One-byte reads

- **WHEN** a nested record with binary data is read through buffers of 1, 2, 3, 7 and 4096 bytes
- **THEN** every concatenation equals the complete output

### Requirement: U19 Mapping of records

Described records SHALL be written as counted objects in declaration order with keys resolved by
the format override, then `wire::field_name`, then the identifier, written as lengths and text
without `S`; reading SHALL accept any order and any container form.

#### Scenario: U19 The shared file entry

- **GIVEN** `file_entry{"demo", 42}` whose `size` member is renamed `length` by `wire::field_name`
- **WHEN** it is serialized
- **THEN** the bytes are `7b 23 55 02 55 04 6e 61 6d 65 53 55 04 64 65 6d 6f 55 06 6c 65 6e 67
  74 68 55 2a`

### Requirement: U20 Exact conversions

Typed reading SHALL convert integers with a range check (`integer_overflow`), high-precision
numbers by value, floats by their bits (`float` takes `D` only when nothing is lost), and SHALL
never convert between integers and floats (`type_mismatch`).

#### Scenario: U20 A float that does not fit

- **WHEN** `D` 0.1 is read into a `float`
- **THEN** reading fails with `unsupported_value`

### Requirement: U21 Text and binary

`std::string` SHALL be read from `S` or `C` and written as `S`; `std::vector<std::byte>` SHALL be
written as `[$U#n` and read from an array of integers from 0 to 255; each SHALL refuse the other
with `type_mismatch`.

#### Scenario: U21 The mission fixture

- **WHEN** `std::vector<std::byte>{1, 2}` is serialized
- **THEN** the bytes are `5b 24 55 23 55 02 01 02`

### Requirement: U22 Closed records

A record SHALL refuse a missing, unknown or repeated key with `missing_field`, `unknown_field` or
`duplicate_key` unless unknown keys are explicitly ignored; a destination that refuses an
element SHALL be reported as `sink_rejected`; a record or scalar root SHALL be assigned only when
complete.

#### Scenario: U22 A unique index

- **GIVEN** a Boost.MultiIndex container with a unique index on `name`
- **WHEN** an array of two entries with the same name is read into it
- **THEN** reading fails with `sink_rejected` and the first entry is kept

### Requirement: U23 Typed paths agree

`parse_into`, `parser_for` at any split, a cursor driving `typed_reader` and `adapters::project`
SHALL accept the same inputs and produce the same values; `parse_into`, `parser_for` at any split
and the cursor SHALL report the same error, `parser_for` and the cursor at the same offset, also
for a root that is both malformed and refused by the destination.

#### Scenario: U23 Random values

- **GIVEN** 400 deterministic random values of a record with every supported leaf
- **WHEN** each is serialized and read back by every path
- **THEN** every path returns the original value

#### Scenario: U23 A refused and truncated string

- **GIVEN** a record whose integer member holds the truncated string `53 55 05 68 65`
- **WHEN** it is read with `parser_for` split at every position
- **THEN** every split fails with `incomplete` at the end of the input, as one write and the cursor
  do

### Requirement: U24 Bridge

The event writer SHALL write the generic events UBJSON represents exactly and SHALL refuse
undefined, tags, extensions, fragments, floats of width 16 and non-text keys with
`unsupported_value`, writing nothing; forwarding a cursor over an input in the writer's forms for
scalars and containers without an optimized type SHALL reproduce it byte for byte, and any other
input SHALL keep its values. A cursor SHALL present an integral `H` as an `integer` event from
-2^64 to 2^64-1 and as a `decimal` event beyond.

#### Scenario: U24 A serialized manifest

- **WHEN** the events of a cursor over a serialized manifest are forwarded into an encoder
- **THEN** the output equals the input

#### Scenario: U24 Negative zero

- **WHEN** a cursor reads `48 55 02 2d 30`
- **THEN** its generic event is the integer 0, which Wire's generic conversion reads into an
  unsigned type, and forwarding it writes `55 00`

### Requirement: U25 Codecs

The optional Codecs adapter SHALL report the exact size, SHALL write into a span of that size,
SHALL write nothing into a shorter span, and SHALL decode exactly one root.

#### Scenario: U25 A short output

- **WHEN** a value is encoded into a span one byte shorter than its size
- **THEN** encoding fails with `output_too_small` and the span is unchanged
