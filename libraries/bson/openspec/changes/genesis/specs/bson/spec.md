## ADDED Requirements

### Requirement: B01 Documents and their lengths

A reader SHALL accept a root only when it is a document whose int32 length counts itself and its
terminating 0x00, is at least 5, and fits the input once the input is final. A negative length,
a length below 5 and an overrun SHALL be distinct errors reported at the length field.

#### Scenario: B01 The mission fixture

- **GIVEN** the bytes `0c 00 00 00 10 61 00 2a 00 00 00 00`
- **WHEN** the parser, the cursor and the views read them
- **THEN** each delivers `{"a": int32(42)}` with the value at offset 7

#### Scenario: B01 Malformed lengths

- **GIVEN** the fixture with its length replaced by -1, by 4 and by 13
- **WHEN** any reader reads each input
- **THEN** the errors are `negative_length`, `document_too_short` and `document_overrun`, all at
  offset 0

### Requirement: B02 Bounds before content

Every length SHALL be validated against its bound before anything inside it is read: a child
against its parent's terminator, a value against the end of its document, a code with scope's
string and scope against its total. No read SHALL cross a declared boundary, and payloads SHALL
never be scanned for delimiters.

#### Scenario: B02 A child that takes its parent's terminator

- **GIVEN** a document whose embedded array declares one byte more than remains before the
  parent's terminator
- **WHEN** it is read
- **THEN** the error is `document_overrun` at the array's length field and nothing inside the
  array is delivered

#### Scenario: B02 A value that takes its document's terminator

- **GIVEN** an array declaring 11 bytes whose int32 element would end on its last byte
- **WHEN** it is read
- **THEN** the error is `element_overrun` at the int32 value

### Requirement: B03 Element framing

A type byte SHALL be one of 0x01 to 0x13, 0x7F or 0xFF; any other byte SHALL be
`unknown_element_type`. A 0x00 type byte before a document's last byte SHALL be
`unexpected_terminator`, and the last byte SHALL be 0x00 (`invalid_terminator`). An element name
SHALL end with 0x00 before the terminator and SHALL be UTF-8.

#### Scenario: B03 A name written with an embedded zero

- **GIVEN** an element written with the name `k\0`
- **WHEN** it is read
- **THEN** the error is `unexpected_terminator` at the byte where a type byte was expected

### Requirement: B04 Strings

A string, JavaScript code, symbol or DBPointer namespace SHALL declare its content length plus one,
at least 1, SHALL end with 0x00 and SHALL hold UTF-8; embedded 0x00 bytes inside the content
SHALL be accepted and kept.

#### Scenario: B04 Embedded zeroes

- **GIVEN** a string whose content is `ab\0bab\0babab`
- **WHEN** it is read and written again
- **THEN** the content keeps all twelve bytes and the output equals the input

#### Scenario: B04 Invalid text

- **GIVEN** a string holding a lone 0xE9 byte
- **WHEN** it is read
- **THEN** the error is `invalid_utf8` at that byte

### Requirement: B05 Binary data

Binary length SHALL exclude the subtype byte. Subtype 0x02 SHALL hold an inner int32 equal to the
outer length minus 4, delivered as its inner payload and written back with it. Every subtype
SHALL be accepted and kept.

#### Scenario: B05 Old binary

- **GIVEN** binary subtype 0x02 of outer length 6 and inner length 3
- **WHEN** it is read
- **THEN** the error is `invalid_old_binary_length` at the inner length field

### Requirement: B06 Fixed-width and valueless types

Double, ObjectId, boolean, UTC datetime, int32, timestamp, int64 and decimal128 SHALL have their
fixed widths and end before the document's terminator; a boolean SHALL be 0x00 or 0x01; null,
undefined, min key and max key SHALL have no payload. Double and decimal128 bits SHALL be kept
exactly.

#### Scenario: B06 Boolean bytes

- **GIVEN** a boolean byte 0x03
- **WHEN** it is read
- **THEN** the error is `invalid_boolean` at that byte

#### Scenario: B06 NaN payloads

- **GIVEN** a double with bits `0x7ff8000000000012`
- **WHEN** it is read, mapped to `double` and written again
- **THEN** the bits are unchanged

### Requirement: B07 Arrays

In the strict policy, the default, array keys SHALL be "0", "1", ... in sequence
(`invalid_array_key` otherwise). The accept policy SHALL ignore array keys and keep the elements
in order. Writers SHALL always generate canonical keys.

#### Scenario: B07 Degenerate keys

- **GIVEN** an array keyed "1" then "0"
- **WHEN** it is read strictly and then with the accept policy and written again
- **THEN** the strict read fails with `invalid_array_key` and the lenient copy is keyed "0", "1"

### Requirement: B08 Regular expressions

A regex SHALL be two UTF-8 strings ending with 0x00 before the terminator. Readers SHALL keep
options in their encoded order by default; the sorted policy SHALL require strictly ascending
options. The encoder SHALL refuse unsorted options and 0x00 in either string.

#### Scenario: B08 Unsorted options

- **GIVEN** a regex with options `mix`
- **WHEN** it is read with the default and the sorted policy
- **THEN** the default keeps `mix` and the sorted policy fails with `unsorted_regex_options`

### Requirement: B09 Code with scope and DBPointer

A code with scope SHALL declare a total of at least 14 bytes equal to 4 plus its string plus its
scope, and its scope SHALL be validated as a document. A DBPointer SHALL be a string followed by
12 bytes inside its document.

#### Scenario: B09 A scope cut short

- **GIVEN** a code with scope declaring 31 bytes whose 19-byte scope would end one byte later
- **WHEN** it is read
- **THEN** the error is `document_overrun` at the scope's length field

### Requirement: B10 Single documents and sequences

A single-document read SHALL refuse bytes after the root (`trailing_data`). The parser SHALL
consume only the root's prefix and return the bytes it used; the cursor SHALL offer explicit
single and sequence framing, and a truncated buffer SHALL be an error, never a normal end.

#### Scenario: B10 Two documents in a row

- **GIVEN** two documents back to back
- **WHEN** a cursor reads them with sequence framing
- **THEN** both are delivered and the cursor ends without an error

### Requirement: B11 One recognizer and any fragmentation

The parser, the cursor and the views SHALL step one recognizer. Fed in one final write, the
parser SHALL report the same error and offset as the cursor and the views. Input split at any
byte SHALL produce the same events, fragments of names and strings joined.

#### Scenario: B11 Every split

- **GIVEN** each small fixture
- **WHEN** it is written to the parser in two parts at every position and one byte at a time
- **THEN** the joined events equal those of a single write

### Requirement: B12 Limits apart from format rules

Depth, document size, name, string and binary sizes and element counts SHALL be configurable
limits with their own errors. The defaults SHALL admit every document the format can express
except nesting deeper than 128 levels. MongoDB's 16 MiB SHALL be an opt-in value. No reader SHALL
allocate from a declared length or recurse over nesting.

#### Scenario: B12 A nesting bomb

- **GIVEN** 20,000 nested documents and a depth limit of 100,000
- **WHEN** the three readers read them
- **THEN** each accepts them with the same trace and no native recursion

### Requirement: B13 Borrowed views

`parse_view` SHALL index a whole document in records from a memory resource or caller storage,
SHALL give exact `encoded_bytes()` intervals and typed accessors that never convert between
types, and SHALL refuse a temporary document and a temporary owning input at compile time.

With exceptions enabled, `parse_view` SHALL report `allocation_failure` if its
resource refuses every allocation. With checked MSVC iterators a resource that
accepts a probe and then refuses the actual proxy can terminate the program.

#### Scenario: B13 Refusing resource

- **GIVEN** exceptions are enabled and a resource refuses every request
- **WHEN** a caller indexes a complete document with growable records
- **THEN** the error is `allocation_failure` at offset zero and no view is exposed

#### Scenario: B13 Caller storage

- **GIVEN** too few caller records for a document
- **WHEN** it is indexed into them
- **THEN** the error is `workspace_exhausted` and no view is exposed

### Requirement: B14 Validating push encoder

The encoder SHALL write into a seekable sink, patching lengths; a forward-only sink SHALL be a
compile-time error. It SHALL refuse a key outside a document, a value without a key, a second
root, unbalanced ends, a non-document root, 0x00 in names, invalid UTF-8 and the limits, without
repairing anything, and SHALL return the first failure until reset.

#### Scenario: B14 Misuse is sticky

- **GIVEN** an encoder inside a document
- **WHEN** a value is written without a key, then null and the end of the document
- **THEN** all three calls fail with `missing_key` until reset

### Requirement: B15 Pull serializer

The serializer SHALL write a described record or a dynamic map into caller buffers of any size,
SHALL size the whole output in a checked pass before the first byte, SHALL produce the same bytes
as the push encoder, SHALL report zero capacity without progress, and SHALL keep a failure until
reset. A source changed between the passes SHALL fail with `invalid_state`.

#### Scenario: B15 Buffer sizes

- **GIVEN** the shared manifest
- **WHEN** it is read through buffers of 1, 2, 3, 7 and 4096 bytes
- **THEN** every output equals the push encoder's

### Requirement: B16 Typed mapping

The Wire binding SHALL map records to documents in declaration order, `std::string` to UTF-8
strings, `std::vector<std::byte>` to binary subtype 0x00, signed integers up to 32 bits to
int32, 64-bit signed integers and unsigned integers up to 32 bits to int64, `std::uint64_t` to
int64 with `unsupported_value` above the int64 maximum, `double` to double, and maps with
`std::string` keys to documents. Reading SHALL be exact and range checked, records SHALL be
closed, and a refused insertion SHALL be reported. A root SHALL be a document at compile time;
`float`, the character types and maps without `std::string` keys SHALL be refused at compile
time. Element names written from map keys SHALL be refused with `embedded_null` when they hold
0x00, at any depth.

#### Scenario: B16 The shared file entry

- **GIVEN** `file_entry{"demo", 42}` with `size` renamed `length`
- **WHEN** it is serialized
- **THEN** the bytes are `24000000 02 6e616d6500 0500000064656d6f00 12 6c656e67746800
  2a00000000000000 00`, and parse_into, the views with project and Codecs read it back

#### Scenario: B16 A unique index refuses a duplicate

- **GIVEN** a record holding a Boost.MultiIndex container with a unique index on the name
- **WHEN** a document lists two entries with the same name
- **THEN** reading fails with `sink_rejected`

### Requirement: B17 Typed parsing without an index

`parse_into` SHALL decode one complete document directly through the parser, SHALL report
malformed input as malformed even after the destination refused a value, and `parser_for<T>`
SHALL accept the same input in fragments. After `reset()`, a `parser_for<T>` SHALL read its next
root as a fresh parser would, whatever ended the previous root.

#### Scenario: B17 Malformation after a refusal

- **GIVEN** a document whose unknown first name precedes an int32 that overruns the document
- **WHEN** `parse_into` reads it into a closed record
- **THEN** the error is `element_overrun`

#### Scenario: B17 Reuse after a failure

- **GIVEN** a `parser_for<file_entry>` stopped by a refusal, by a malformation inside a code with
  scope, or by `fail()` at any byte of a nested document
- **WHEN** it is reset and fed a valid document
- **THEN** the error is clear, the parser and its handler are done, and the destination holds
  the new document

### Requirement: B18 Generic events and the bridge

Each BSON value SHALL be one Wire event; integers SHALL carry their type byte in `subtype`. The
event writer SHALL declare only what BSON represents and SHALL refuse every other event with
`unsupported_value` without writing. It SHALL declare `integer(negative, argument, subtype)`, so
that forwarding a `wire_cursor` into the encoder through `adapters::forward` or plain
`wire::forward` keeps int32 and int64 apart and reproduces canonical input exactly. An integer
whose subtype is not a BSON integer type byte SHALL take the smallest of int32 and int64 that
holds it.

#### Scenario: B18 Lossless copy

- **GIVEN** a document of every native type, deprecated ones included
- **WHEN** its generic events are forwarded into the encoder
- **THEN** the output equals the input

#### Scenario: B18 Integer widths through wire::forward

- **GIVEN** a document of int32 and int64 values at the limits of both ranges, at the root and
  nested, including an int64 holding 1
- **WHEN** its `wire_cursor` events go through plain `wire::forward` into the encoder
- **THEN** the output equals the input, and an integer event of subtype 0x10 whose value needs
  int64 is refused with `unsupported_value`

#### Scenario: B18 Lossy events

- **GIVEN** the integer 2^64 - 1, a 32-bit float and a tag
- **WHEN** each is forwarded
- **THEN** each is refused with `unsupported_value`

### Requirement: B19 Codecs

The optional Codecs adapter SHALL measure the exact size, write into the preflighted span with
the serializer (`output_too_small` when it does not fit) and decode one strict document into a
fresh value.

#### Scenario: B19 Trailing bytes

- **GIVEN** an encoded file entry followed by one byte
- **WHEN** Codecs decodes it
- **THEN** the error is `trailing_data`

### Requirement: B20 Licensed test data

Third-party test data SHALL be part of the library only under a licence compatible with BSL-1.0
or with the owner's approval, unchanged, beside its licence and a record of its source, commit,
licence, files, adaptation and approval. The MongoDB corpus (CC BY-NC-SA 3.0 US, approved by the
owner on 2026-12-19) SHALL be committed in `test/external/bson-corpus`, and the test `corpus`
SHALL read it from there by default on every declared target, a directory the developer names
taking its place.

#### Scenario: B20 Committed corpus

- **GIVEN** the 31 committed corpus files and no directory named by the developer
- **WHEN** the test `corpus` runs on any lane
- **THEN** its 731 valid cases and 75 decode errors pass through the parser, the cursor and the
  views, and its 180 parse errors (Extended JSON and decimal128 text) are counted, not run

#### Scenario: B20 Named directory

- **GIVEN** a corpus directory given as the first argument or in `WEBCPP_BSON_CORPUS`
- **WHEN** the test `corpus` runs
- **THEN** it reads that directory instead of the committed one
