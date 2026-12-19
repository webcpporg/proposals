## ADDED Requirements

### Requirement: M01 Type system

Every reader SHALL represent the nine types of the specification: nil, boolean, integers from
-(2^63) to 2^64-1, binary32 and binary64 floats, str, bin, arrays, maps and extensions with a
signed 8-bit type. Lengths and counts up to 2^32-1 SHALL be accepted within the configured budgets.

#### Scenario: M01 Extreme integers

- **GIVEN** the inputs `d3 80 00 00 00 00 00 00 00` and `cf ff ff ff ff ff ff ff ff`
- **WHEN** a view reads them as `std::int64_t` and `std::uint64_t`
- **THEN** the values are -(2^63) and 2^64-1

### Requirement: M02 Every width

The parser, the cursor and the views SHALL accept every format of every family, minimal or not,
and SHALL report the exact wire format of each token. A signed format holding a non-negative
value SHALL read as the same integer as its minimal form.

#### Scenario: M02 Non-minimal widths

- **GIVEN** the inputs `d0 05`, `d9 01 61`, `dc 00 01 c0` and `c7 01 01 aa`
- **WHEN** they are read
- **THEN** they denote 5, "a", `[nil]` and an extension of type 1 with data `aa`, with the
  formats int8, str8, array16 and ext8

### Requirement: M03 The never-used marker

A reader SHALL refuse the marker `c1` wherever a value is expected, with `reserved_marker` at its
offset. The encoder SHALL never write it.

#### Scenario: M03 Marker as a map key

- **GIVEN** the input `81 c1 c0`
- **WHEN** any reader reads it
- **THEN** it fails with reserved_marker at offset 1

### Requirement: M04 Floats keep their bits

Readers SHALL expose the raw bits and width of every float. Widening binary32 to binary64 SHALL
keep sign, quiet bit and payload. Narrowing SHALL happen only when binary32 holds the value
exactly, a NaN only when its payload fits.

#### Scenario: M04 Signaling NaN widened

- **GIVEN** the input `ca 7f 80 00 01`
- **WHEN** it is read as a double
- **THEN** the double has the bits `7ff0000020000000`

### Requirement: M05 str and bin

str and bin SHALL be distinct families. Native events and views SHALL expose str bytes unchanged,
valid UTF-8 or not, and SHALL offer a checked UTF-8 accessor.

#### Scenario: M05 Raw str bytes

- **GIVEN** the input `a2 c3 28`
- **WHEN** a view reads it with as_str and with as_utf8
- **THEN** as_str returns the two bytes and as_utf8 fails with invalid_utf8

### Requirement: M06 Arrays and maps

A map SHALL hold pairs whose keys can be values of any type, including arrays and maps. Native
events and views SHALL keep every pair in wire order, repeated keys included.

#### Scenario: M06 Keys of any type

- **GIVEN** the input `85 c0 c0 01 c2 a1 61 c3 c4 01 00 90 90 81 80 d4 05 00`
- **WHEN** the cursor reads it
- **THEN** it delivers five pairs whose keys are nil, 1, "a", a bin and an empty array

### Requirement: M07 Extensions

An extension SHALL expose its type as a signed 8-bit integer and its data byte for byte, for
every type, reserved types included.

#### Scenario: M07 Reserved type

- **GIVEN** the input `d4 fe 00`
- **WHEN** a view reads it
- **THEN** the type is -2 and the data is `00`

### Requirement: M08 Timestamp extension

Under the default timestamp policy every reader SHALL refuse, with invalid_timestamp at the
marker's offset, a type -1 extension whose length is not 4, 8 or 12 or whose nanoseconds reach one
billion, and the encoder SHALL refuse to write one. Under the opaque policy such an extension
SHALL be data like any other. The encoder SHALL write an instant in the smallest layout.

#### Scenario: M08 Nanoseconds out of range

- **GIVEN** the input `d7 ff ee 6b 28 00 00 00 00 00`
- **WHEN** it is indexed with the default options
- **THEN** indexing fails with invalid_timestamp at offset 0

#### Scenario: M08 Smallest layout

- **GIVEN** the instant of 1514862245 seconds and 678901234 nanoseconds
- **WHEN** the encoder writes it
- **THEN** the bytes are `d7 ff a1 dc d7 c8 5a 4a f6 a5`

### Requirement: M09 Negative instants

A timestamp SHALL hold seconds as the floor of the instant and nanoseconds below one billion that
are added to them. Conversions to and from nanosecond time points SHALL check overflow.

#### Scenario: M09 Half a second before the epoch

- **GIVEN** the input `c7 0c ff 1d cd 65 00 ff ff ff ff ff ff ff ff`
- **WHEN** it is read as a timestamp and converted to a time point
- **THEN** the timestamp is -1 seconds and 500000000 nanoseconds, and the time point is
  -500000000 nanoseconds

### Requirement: M10 Untrusted counts

Readers SHALL check every declared length and count against the configured budgets and, when the
input is final, against the remaining bytes, before allocating or delivering anything for the
value. Map members SHALL be counted as 2N in 64 bits.

#### Scenario: M10 A huge claim in a short buffer

- **GIVEN** the input `df ff ff ff ff`, which claims 2^32-1 pairs
- **WHEN** it is read with the default budgets, then with pair and input budgets that admit the claim
- **THEN** it fails at offset 0 with element_limit_exceeded, then with incomplete, before anything
  is reserved for the pairs

### Requirement: M11 Truncation and offsets

A reader SHALL distinguish input that ends too early (incomplete) from malformed input and SHALL
report the absolute offset of the failing token, or of the end of the input when a value was
expected there.

#### Scenario: M11 Truncated string

- **GIVEN** the input `d9 01`
- **WHEN** the cursor reads it
- **THEN** it fails with incomplete

### Requirement: M12 Push parser

`basic_parser` SHALL consume fragments of any size, including empty ones, stop at the end of one
root leaving the suffix, deliver payload fragments whose sizes add up to the declared length, keep
the first failure until reset, stop on `fail(ec)` and on a handler refusal.

#### Scenario: M12 Every split

- **GIVEN** a small fixture and every split of it into two writes
- **WHEN** the parser consumes the two writes
- **THEN** it delivers the same logical events as for one write and consumes every byte

### Requirement: M13 Cursor

The cursor SHALL be primed by its constructor, advance one event per `next`, skip a container with
`skip`, keep its first failure, read one root with single framing (trailing bytes are
trailing_data) or concatenated roots with sequence framing, and model `wire::event_cursor`.

#### Scenario: M13 Wire pump

- **GIVEN** a cursor over `{"a":42}`
- **WHEN** `wire::drive` runs a visitor that prints keys
- **THEN** the visitor sees the key "a" and the drive completes

### Requirement: M14 Views

`parse_view` SHALL index one complete root, borrow the input, keep its records in a caller-chosen
memory resource or in caller storage, and give each value its kind, format, exact encoded bytes
and payload. Temporary owning input, the root of a temporary document and a handle borrowed
through the arrow operator of a temporary result SHALL NOT compile.

#### Scenario: M14 Caller storage

- **GIVEN** the input `81 a1 61 2a` and an array of eight index records
- **WHEN** it is indexed into the array
- **THEN** the document has three records and the index allocates nothing

### Requirement: M15 Reader agreement

The parser, the cursor and the views SHALL accept the same inputs and report the same events,
errors and offsets, since all step one recognizer.

#### Scenario: M15 Random documents

- **GIVEN** documents from a seeded generator and their single-byte mutations
- **WHEN** each is read by the parser in one write, the parser in chunks, the cursor and a view
- **THEN** all four agree on acceptance and on the exact events

### Requirement: M16 Encoder validation

The encoder SHALL write each token completely or fail without writing, SHALL require exactly the
declared members before a container closes, SHALL refuse a second root, and SHALL keep its first
failure until reset.

#### Scenario: M16 Missing member

- **GIVEN** an encoder that opened a map of two pairs and wrote one pair
- **WHEN** `end_map` is called
- **THEN** it fails with count_mismatch and every later operation reports it

### Requirement: M17 Minimal and requested widths

The encoder SHALL write the smallest format by default, non-negative integers in the uint family,
and SHALL write a requested format when it holds the value.

#### Scenario: M17 Tie-break

- **GIVEN** the value 32767
- **WHEN** the encoder writes it by default and as int16
- **THEN** the bytes are `cd 7f ff` and `d1 7f ff`

### Requirement: M18 Compatibility mode and UTF-8 check

In compatibility mode the encoder SHALL use neither str8 nor the bin family. With UTF-8 checking
on, it SHALL refuse a str that is not well-formed UTF-8.

#### Scenario: M18 A 32-byte str

- **GIVEN** a 32-byte str and compatibility mode
- **WHEN** the encoder writes it
- **THEN** the head is `da 00 20`

### Requirement: M19 Deterministic profile

Under the deterministic profile, a library policy, the encoder SHALL accept only minimal integer,
str, bin, ext, array and map formats and SHALL require map keys to increase strictly by their
encoded bytes. The typed writer SHALL produce that order for records and dynamic maps.

#### Scenario: M19 One encoding for any iteration order

- **GIVEN** two equal manifests whose unordered tag maps iterate in different orders
- **WHEN** both are serialized under the deterministic profile
- **THEN** the bytes are equal and the keys increase by their encodings

### Requirement: M20 Typed records

A described record SHALL map to a map with str keys in declaration order, each key resolved as the
MessagePack override, then `wire::field_name`, then the identifier. Records SHALL be closed:
unknown keys are unknown_field unless ignored, missing ones missing_field, repeated ones
duplicate_key, and a key that is not a str is type_mismatch.

#### Scenario: M20 Shared file entry

- **GIVEN** `file_entry{"demo", 42}` whose member size is renamed "length"
- **WHEN** it is serialized
- **THEN** the bytes are `82 a4 6e 61 6d 65 a4 64 65 6d 6f a6 6c 65 6e 67 74 68 2a` and
  parse_into and projection read the same record back

### Requirement: M21 Typed text and bytes

`std::string` SHALL map to str and `std::vector<std::byte>` to bin; neither SHALL initialize from
the other family. `std::string` SHALL hold well-formed UTF-8 in both directions (invalid_utf8)
unless the operation is instantiated with `text_policy::opaque`. Under the default policy a record
name that is not well-formed UTF-8 SHALL NOT compile; under the opaque policy it SHALL be written
and matched as its bytes. Typed reading SHALL assemble a str fragmented by the library's readers
and SHALL refuse with invalid_state fragments that do not carry their total length and offset,
never keeping part of the text.

#### Scenario: M21 Opaque opt-in

- **GIVEN** a one-element array holding the str `c3 28`
- **WHEN** it is parsed into `std::vector<std::string>` by default and with the opaque policy
- **THEN** the default fails with invalid_utf8 and the opaque policy keeps the two bytes

### Requirement: M22 Typed numbers

Integers SHALL convert exactly with a range check (integer_overflow); integers and floats SHALL
NOT convert into each other (type_mismatch). `float` and `double` SHALL keep their width on output,
`double` SHALL read binary32 bit for bit and `float` SHALL read binary64 only when exact
(unsupported_value otherwise).

#### Scenario: M22 Overflow

- **GIVEN** a record with an `std::uint8_t` member and the value 256 on the wire
- **WHEN** it is parsed and projected
- **THEN** both fail with integer_overflow

### Requirement: M23 Typed timestamps and keys

`message_pack::timestamp` SHALL map to the timestamp extension, and typed reading SHALL accept or
refuse it the same way wherever fragmented input is cut, under either timestamp policy. Dynamic
maps SHALL admit `std::string` and integer keys; other key types, `char`, `long double` and
multimaps SHALL be excluded at compile time.

#### Scenario: M23 A timestamp cut anywhere

- **GIVEN** the input `c7 0c ff 1d cd 65 00 ff ff ff ff ff ff ff ff` and the opaque timestamp policy
- **WHEN** it is written to `parser_for<timestamp>` in two parts, for every split point
- **THEN** every split yields -1 seconds and 500000000 nanoseconds

#### Scenario: M23 Integer keys

- **GIVEN** `std::map<std::int32_t, std::string>{{-33, "m"}, {0, "z"}, {300, "w"}}`
- **WHEN** it is serialized
- **THEN** the bytes are `83 d0 df a1 6d 00 a1 7a cd 01 2c a1 77`

### Requirement: M24 Destinations

A record or scalar destination SHALL be assigned only when complete. A sequence or map destination
SHALL be cleared and receive complete entries one at a time; a refused insertion SHALL be
sink_rejected. Projection SHALL reserve at most 1 MiB for a sequence before its elements convert. A
source holding a sequence or map of unknown size SHALL NOT compile, since a MessagePack head
declares its count.

#### Scenario: M24 A small document with a large count

- **GIVEN** an array of 16384 empty maps and a destination whose element takes hundreds of bytes
- **WHEN** the array is projected into a `std::pmr::vector` of that element
- **THEN** projection fails with missing_field and no allocation exceeds 1 MiB

#### Scenario: M24 Unique index

- **GIVEN** a Boost.MultiIndex container with a unique index on the name
- **WHEN** an array holding two entries named "a" is parsed into it
- **THEN** parsing fails with sink_rejected and the container holds one entry

### Requirement: M25 Serializer

The serializer SHALL produce, for every buffer size, the bytes the encoder writes for the same
value; SHALL report insufficient_buffer for zero capacity without progress and invalid_state before
any reset; SHALL be reusable for another value after reset; and SHALL keep a failure until reset.

#### Scenario: M25 Buffer sizes

- **GIVEN** a record with strings and a bin larger than the packet's inline storage
- **WHEN** it is read with buffers of 1, 2, 3, 7 and 4096 bytes
- **THEN** every output equals the encoder's

### Requirement: M26 Complete operations

`parse_into` SHALL read exactly one root (trailing_data, incomplete), `serialize` SHALL return the
complete output, and with exceptions enabled the overloads without an error code SHALL throw
`boost::system::system_error`.

#### Scenario: M26 Trailing byte

- **GIVEN** the file entry fixture followed by `c0`
- **WHEN** it is parsed into a file entry
- **THEN** parsing fails with trailing_data

### Requirement: M27 Codecs

The optional Codecs adapter SHALL convert every Wire source and destination with
`formats::message_pack`, report the exact encoded size, write into exactly that many bytes, report
output_too_small for fewer, and decode exactly one root.

#### Scenario: M27 Exact size

- **GIVEN** the manifest fixture
- **WHEN** Codecs sizes and encodes it
- **THEN** the size is 37 and the bytes equal the fixture

### Requirement: M28 Bridge

The event writer SHALL declare only the operations MessagePack represents. Forwarding the events of
a cursor SHALL reproduce input in minimal formats byte for byte; an event MessagePack cannot
represent SHALL be refused with unsupported_value and SHALL write nothing.

#### Scenario: M28 Lossy event

- **GIVEN** a generic undefined event, a tag, a decimal integer and a float of width 16
- **WHEN** each is forwarded to the event writer
- **THEN** each is refused with unsupported_value and the encoder has written nothing

### Requirement: M29 Errors

Every failure SHALL be an error code in the category webcpp.message_pack with a stable value, a
sink's own code, or one of these codes of the category webcpp.wire: unsupported_value when
`wire::forward` or the event writer refuses an event, and stopped, which has no MessagePack
counterpart. Every other shared Wire condition SHALL use the MessagePack code of the same name.

#### Scenario: M29 Shared condition

- **GIVEN** the Wire condition invalid_text
- **WHEN** the binding translates it
- **THEN** the code is message_pack invalid_utf8

#### Scenario: M29 A refused forward

- **GIVEN** an integer below -(2^63) offered to the event writer
- **WHEN** it is forwarded
- **THEN** the encoder keeps webcpp.wire unsupported_value and has written nothing

### Requirement: M30 Exception configuration

`WEBCPP_MESSAGE_PACK_NO_EXCEPTIONS` SHALL remove every throwing overload; it SHALL be defined when
WebCPP has no exceptions and MAY be defined by the developer. Every other operation SHALL report
errors as values in both builds.

#### Scenario: M30 Both builds

- **GIVEN** the test suite
- **WHEN** it is built with exceptions on and off
- **THEN** every registered test passes in both builds
