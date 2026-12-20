## ADDED Requirements

### Requirement: Family ownership and dependencies

The C++23 header-only library SHALL own Bencode, CBOR, MessagePack, BSON, Universal Binary JSON
and CSV in real namespaces beneath `webcpp::data_formats`. Each format SHALL supply its own
entry header, directory and B2 target. Including one native component SHALL leave Codecs and
all sibling components unused. The family header SHALL load only configuration.

#### Scenario: Native reader without Codecs

- **WHEN** a program links only the CSV component and reads a table through a cursor
- **THEN** the program compiles without Codecs and includes no binary format header

#### Scenario: Customization belongs to one component

- **WHEN** the application specializes a Bencode field name in a shared header
- **THEN** every translation unit sees the same specialization and all other formats retain their own names

### Requirement: Complete conversions and storage

With its optional adapter, each component SHALL provide `codecs::encode`, `codecs::decode<T>`
and `codecs::decode_into` for eligible types through the corresponding value codec. The
component SHALL NOT publish synonyms for complete typed conversion. Complete input SHALL use
the component's grammar and reject trailing bytes outside that grammar. The owning decoder
SHALL publish only a complete value. A direct decoder SHALL use existing destination storage
without replacing the destination allocator or constructing a complete intermediate record.
Preflight refusals SHALL leave the destination unchanged. A failure after dispatch MAY leave
a partial result that SHALL remain valid for destruction and reuse. Input and mutable storage
SHALL be disjoint.

#### Scenario: Reuse after failure

- **GIVEN** a described record whose string field has reserved storage
- **WHEN** a complete conversion succeeds, an empty input fails and a second complete conversion succeeds within capacity
- **THEN** the field uses the original storage and the last value has no stale contents

#### Scenario: Trailing data after a root

- **WHEN** an owning decoder and a direct decoder encounter a second root in a single-root encoding
- **THEN** both report an error, only the direct destination may contain the first root, and neither reports success

#### Scenario: Native operations without Codecs

- **WHEN** the program selects only a native component target
- **THEN** the parser, cursor, views and encoder are usable without Codecs
- **AND** the Bencode, MessagePack, BSON, UBJSON and CSV targets also provide projection and pull serialization

#### Scenario: Optional CBOR binding

- **GIVEN** a program that reads CBOR without Wire or Codecs through the `cbor` target
- **WHEN** the program adds `cbor_wire` and includes `webcpp/data_formats/cbor/adapters/wire.hpp`
- **THEN** it can project views and use the pull serializer without Codecs
- **AND** complete conversions of Wire records require both `cbor_wire` and `cbor_codecs` with `webcpp/data_formats/cbor/adapters/wire/codecs.hpp`

### Requirement: Native structure and diagnostics

Each format SHALL retain a single recognizer for its native grammar. Push parsing, cursor
iteration, indexing and typed parsing SHALL obey the same framing and resource limits.
The format SHALL report its native diagnostics after dispatch. A saturated size refusal
during Codecs preflight SHALL report `codecs::error::input_too_long`. A fixed index SHALL NOT
construct a dynamic index container. Checked MSVC builds SHALL probe a caller's resource
before construction where a refused proxy in a nonthrowing constructor would terminate.

#### Scenario: Saturated size and caller storage

- **GIVEN** a format whose output budget makes the encoded size of the reference record `SIZE_MAX`
- **WHEN** the caller tries owning output and spans of zero, exact and larger capacity
- **THEN** each operation reports `codecs::error::input_too_long`
- **AND** every byte of caller storage retains its original value

#### Scenario: Refusing memory resource

- **GIVEN** an exception-enabled build and a caller resource that refuses every allocation
- **WHEN** a growable index first needs storage
- **THEN** the operation reports the component's allocation error and exposes no document

### Requirement: Event payload lifetime

Every native or Wire event writer SHALL consume borrowed input within the
call. A sink that defers delivery SHALL retain the value seen by the writer
even if the parser reuses its scratch space or the application immediately
refills its input buffer. Direct encoder calls MAY lend stable application
buffers under their declared lifetime contract.

#### Scenario: A delayed packet after input reuse

- **GIVEN** a parser whose input slot is overwritten after every callback
- **WHEN** the event writer queues the output until the root completes
- **THEN** delivery matches the output produced by draining after each callback
- **AND** the guarantee covers a split UTF-8 character, a binary payload, object keys and escaped CSV fields

#### Scenario: Consecutive MessagePack timestamps

- **GIVEN** the MessagePack array `92 d6 ff 00 00 00 01 d6 ff 00 00 00 02`
- **WHEN** the parser receives one byte at a time and the writer queues all events
- **THEN** both the native and Wire paths deliver the two distinct timestamps in order

### Requirement: CBOR ownership and native representation

The family SHALL preserve the [approved CBOR behavior](../../../../../../cbor/openspec/specs/cbor/spec.md)
for native encodings, views, errors, checked limits and diagnostic lifetime, with public names
migrated to `webcpp::data_formats::cbor` in the next incompatible release. The CBOR core SHALL
remain independent of Wire and Codecs. The optional Wire mapping SHALL honor explicit application
customization, preserve supported values and refuse an unrepresentable conversion.

For complete Wire reads the CBOR adapter SHALL check invalid read settings before
the total input byte limit. With valid settings, an oversized input SHALL fail
with `size_limit` at offset zero before modifying the destination. This check
SHALL NOT require incremental parsers to buffer a root.

#### Scenario: Refuse an oversized complete CBOR input

- **GIVEN** a destination containing `[9, 8]` and a two-byte input budget
- **WHEN** the caller decodes `82 01 02` directly into it
- **THEN** the contents and storage are unchanged and a retry with a three-byte budget produces `[1, 2]` in the same storage

The mapping SHALL mark non-shortest integer, tag and length heads and refuse to forward
them as preferred encodings. It SHALL stream split definite strings with a known total.

#### Scenario: Non-preferred argument

- **WHEN** an application forwards the CBOR integer encoded as `18 05`
- **THEN** the writer reports unsupported_value without emitting `05`

The CBOR push parser and complete-buffer cursor SHALL share a single bounded
event machine. Pull SHALL expose the same events and locations for the same
contiguous input without dispatching a handler. Reset SHALL clear failure,
partial heads, text state and budgets while leaving borrowed input caller-owned.

On visitor refusal the push adapter SHALL report the physical offset of the
rejected Wire event and preserve the containing item's offset and path.

#### Scenario: Reject a final empty CBOR string fragment

- **WHEN** a visitor rejects the final Wire text event of `7f ff`
- **THEN** the sticky conversion diagnostic identifies the break at offset one and the item at offset zero
- **AND** rejection of the empty definite string `60` instead reports offset zero

#### Scenario: Independent sequence roots share one budget

- **GIVEN** two consecutive CBOR roots and a header budget consumed by the first
- **WHEN** a sequence cursor reaches the first header in the next root
- **THEN** it reports the resource limit at its absolute position
- **AND** the diagnostic persists until reset

A CBOR cursor SHALL retain a consistent snapshot of the open frames and input
position across move construction and assignment. Both reset overloads SHALL
reject a temporary owning contiguous range.

#### Scenario: Move inside a text chunk

- **GIVEN** a cursor at an open string chunk inside a tagged array
- **WHEN** it is moved into a new cursor or assigned over a cursor with a different stack
- **THEN** both cursors can continue independently at the same event and absolute offset
- **AND** neither cursor requires a new input buffer

#### Scenario: A pause after the last payload byte

- **GIVEN** a handler that accepts the last definite string fragment and requests a stop
- **WHEN** the caller resumes with empty input
- **THEN** closing events require no extra transport bytes and the accepted fragment is not repeated
- **AND** a complete-buffer cursor retains the same chunk and document boundaries

#### Scenario: Core-only consumption

- **WHEN** a consumer links the CBOR component alone
- **THEN** native operations compile without Wire, Codecs, Document or Boost.JSON

#### Scenario: Optional mapping

- **WHEN** an application opts into the CBOR Wire and Codecs adapters and encodes a described record
- **THEN** the encoder uses the resolved field names and selected CBOR ordering and both decoders recover the record

### Requirement: Text crossing a Bencode boundary

A Bencode event writer SHALL accept a text string as a byte string, preserving its exact
octets. Dictionary keys SHALL still obey canonical byte ordering. A read back from Bencode
SHALL identify bytes, since the grammar cannot distinguish text from bytes.

#### Scenario: Interior zero

- **WHEN** an event writer receives the three text octets 61 00 62
- **THEN** it emits 33 3a 61 00 62 without truncation or transcoding

### Requirement: Bencode B01 Four wire kinds

A reader SHALL distinguish integers, byte strings, lists and dictionaries without requiring an owning document. Array and object are the names used for container views. With `be` denoting `webcpp::data_formats::bencode`, an indexed `be::views::value_view` SHALL report `is_integer()` exactly when `kind() == be::kind::integer`. A byte string containing digits SHALL retain its byte-string kind.

#### Scenario: Bencode B01 Four wire kinds

- **GIVEN** a list containing an integer, a byte string and an empty list
- **WHEN** the application inspects the elements
- **THEN** only the integer reports is_integer() as true

### Requirement: Bencode B02 Exact signed integers

The reader SHALL accept canonical signed decimal integers subject to explicit digit budgets. It SHALL reject negative zero, leading zeros, fractions and missing digits. On an integer node, `get_integer() const noexcept` SHALL return a borrowed `std::string_view` containing the original optional minus and every digit, excluding the `i` and `e` delimiters. The caller MUST establish the integer kind before calling this accessor. It SHALL take constant time and allocate nothing. The returned text SHALL remain usable after index destruction while the original input stays alive and unchanged.

#### Scenario: Bencode B02 Exact signed integers

- **GIVEN** the integer i18446744073709551616e
- **WHEN** a reader attempts conversion to uint64_t
- **THEN** conversion fails and the exact decimal spelling remains accessible

### Requirement: Bencode B03 Octet strings

Readers and writers SHALL preserve arbitrary octets including zero without applying a text encoding. The declared length counts payload bytes. When forwarding Wire text as a key or value, the writer SHALL preserve its octets as a byte string. A reader cannot recover the original text type.

#### Scenario: Bencode B03 Octet strings

- **GIVEN** a record contains an embedded zero
- **WHEN** a consumer encodes and decodes the record
- **THEN** all bytes and the original payload size are preserved

### Requirement: Bencode B04 Dictionary order

Strict view and typed consumers SHALL require strictly increasing keys in unsigned byte order. The structural event reader SHALL leave ordering to the handler.

#### Scenario: Bencode B04 Dictionary order

- **GIVEN** a dictionary repeats a key or decreases in byte order
- **WHEN** a caller requests strict navigation or length inspection
- **THEN** the operation rejects the dictionary

### Requirement: Bencode B05 Length inspection

Strict consumers SHALL reject redundant length digits. Explicit inspection SHALL preserve that spelling and flag it as noncanonical without relaxing integer or dictionary rules.

#### Scenario: Bencode B05 Length inspection

- **GIVEN** the input 03:abc
- **WHEN** the caller selects inspection
- **THEN** the view retains the input and marks the value noncanonical

### Requirement: Bencode B06 Frame boundaries

A complete parse SHALL require exactly one value. A partial write SHALL stop at its first complete frame and report bytes consumed in this call.

#### Scenario: Bencode B06 Frame boundaries

- **GIVEN** the input leX
- **WHEN** the typed parser reads one frame
- **THEN** two bytes are consumed and a complete parse would reject the suffix

### Requirement: Bencode B07 Partial input

The incremental reader SHALL account for the remaining length without scanning byte string payloads for delimiters. Empty nonfinal writes SHALL leave an incomplete string pending.

#### Scenario: Bencode B07 Partial input

- **GIVEN** a prefix containing one of three promised payload bytes
- **WHEN** empty nonfinal and final writes follow
- **THEN** only the final write reports an incomplete string

### Requirement: Bencode B08 Terminal failure

After failure subsequent writes SHALL report the stored error and consume no bytes until reset. An explicit fail(ec) SHALL replace the stored error.

#### Scenario: Bencode B08 Terminal failure

- **GIVEN** an explicit failure has been set
- **WHEN** the caller writes a valid frame before and after reset
- **THEN** the first write consumes nothing and the second completes

### Requirement: Bencode B09 Original intervals

Borrowed values SHALL expose exact bytes and half-open offsets into caller-owned input. Top-level selection SHALL work without a complete navigation index.

#### Scenario: Bencode B09 Original intervals

- **GIVEN** the input d4:infod4:name1:xee
- **WHEN** the caller selects info
- **THEN** the interval [7,18) contains d4:name1:xe

### Requirement: Bencode B10 Caller storage

The growable navigation index SHALL use the selected standard memory resource. The caller MUST keep its backing store and input alive. Fixed storage SHALL allow recoverable exhaustion.

`be::parse_view` SHALL expose the same overloads and stable byte range constraint as `be::views::parse_view`. The `std::size_t` member `parse_options::initial_index_capacity` SHALL default to zero for automatic sizing. For a growable strict or inspection index with an array or object root, a positive estimate SHALL request an initial reservation in records when the first slot is needed. The request SHALL be the minimum of the estimate, the input byte count, `limits.max_document_size`, `limits.max_tokens` and the vector's maximum size. The index SHALL grow past an underestimate subject to the existing limits and available memory. A scalar root SHALL request one record. Fixed indexes, `views::find_view` and event readers SHALL ignore the estimate.

#### Scenario: Bencode B10 Caller storage

- **GIVEN** a tracked resource and an immutable input
- **WHEN** the caller moves and destroys an indexed document
- **THEN** the payload is borrowed and all index allocations are returned to the resource

### Requirement: Bencode B11 Budgets

The consumer SHALL distinguish a configured structural limit from malformed input and check lengths before advancing past available bytes.

#### Scenario: Bencode B11 Budgets

- **GIVEN** a depth budget of one
- **WHEN** the consumer reads llee
- **THEN** it reports depth_limit_exceeded

### Requirement: Bencode B12 Read-only traversal

Array and object views SHALL support read-only forward traversal. Object keys SHALL be borrowed octets. Node handles require a live unmoved index.

#### Scenario: Bencode B12 Read-only traversal

- **GIVEN** two binary keys starting with 0x7f and 0x80
- **WHEN** the reader advances a copied iterator
- **THEN** the original iterator still observes the first key and the copy observes the second

### Requirement: Bencode B13 Canonical output

A repeatable record writer SHALL order described field names once at compile time. Incremental writes SHALL resume at the next byte. An encoder SHALL preserve its first failure until reset.

#### Scenario: Bencode B13 Canonical output

- **GIVEN** a record declares name before length
- **WHEN** the serializer drains one byte at a time
- **THEN** the output equals complete serialization with length before name

### Requirement: Bencode B14 Fixed output

The Codecs span operation SHALL check the required size before changing a short destination.

#### Scenario: Bencode B14 Fixed output

- **GIVEN** a destination that is too small
- **WHEN** the caller requests a complete encode
- **THEN** the call fails and leaves the destination unchanged

### Requirement: Bencode B15 Application ownership

The typed event and view adapters SHALL agree on accepted records. Failed insertion into a unique application index SHALL be observable. Direct targets may retain a committed prefix.

#### Scenario: Bencode B15 Application ownership

- **GIVEN** a described file record
- **WHEN** the application projects an indexed value and parses the same bytes directly
- **THEN** both routes deliver the same application fields

### Requirement: Bencode B16 Conversion errors

The concept `be::integer_target<T>` SHALL accept cv-unqualified integral types except `bool`, `char`, `wchar_t`, `char8_t`, `char16_t` and `char32_t`. Signed and unsigned byte-sized integers SHALL be supported.

For such a destination, `be::views::value_view::try_to_number<T>() const noexcept` SHALL return `boost::system::result<T>` with the exact value, `be::errc::type_mismatch` for a non-integer node or `be::errc::integer_overflow` for a minus sign on an unsigned destination or an out-of-range magnitude. Checked conversion SHALL use no dynamic allocation, preserve the input on failure and work with exceptions disabled. Only when `WEBCPP_DATA_FORMATS_BENCODE_NO_EXCEPTIONS` is absent, `to_number<T>() const` SHALL return the same successful value or throw `boost::system::system_error` carrying the same error code.

#### Scenario: Bencode B16 Conversion errors

- **GIVEN** the integer i-42e and the string 3:-42
- **WHEN** both are converted to unsigned integers
- **THEN** the first reports integer_overflow and the second reports type_mismatch

### Requirement: Bencode B17 Optional Codecs integration

The optional value_codec specialization SHALL deliver the same canonical bytes as the native serializer. Both decoders SHALL reject suffixes. Only owning decode SHALL keep partial results private.

#### Scenario: Bencode B17 Optional Codecs integration

- **GIVEN** a record with a large binary field
- **WHEN** the user drains the serializer and calls Codecs encode
- **THEN** the byte sequences are identical

### Requirement: Bencode B18 Evidence identity

A qualification report MUST identify its source, target and exception mode. Missing or incomplete lanes SHALL remain unverified.

#### Scenario: Bencode B18 Evidence identity

- **GIVEN** a known target with a required result missing
- **WHEN** the matrix is summarized
- **THEN** the lane stays unverified

### Requirement: Bencode B19 Nested application records

The first version SHALL map a finite composition of described records, sequences, unique maps, supported integral values up to 64 bits and owning byte strings without an intermediate document. Described records SHALL require exactly their effective wire fields at every level. An appended element SHALL reach its parent collection only after successful completion. An owning conversion error SHALL keep an unfinished root record private. A direct conversion MAY retain partially updated elements. Direct parsing, incremental parsing, projection and optional Codecs SHALL use the same field mapping.

#### Scenario: Bencode B19 Nested application records

- **GIVEN** a described record containing a nested record with a sequence of files
- **WHEN** the consumer decodes the canonical bytes directly, in fragments and from an indexed view
- **THEN** the three results agree and both complete writers reproduce the original bytes

### Requirement: Bencode B20 Field names

The variable template `be::adapters::field_name<Member>` SHALL select the described name by default and allow a compile-time binary wire name for an individual data member. Ordering SHALL use the effective wire names. A collision in any described record SHALL exclude that schema from automatic conversion at compile time. A renamed member SHALL accept only its selected key.

#### Scenario: Bencode B20 Field names

- **GIVEN** a member named piece_length mapped to the key piece length
- **WHEN** the application reads and writes its containing record
- **THEN** the adapter requires the spaced key and emits it in canonical position

### Requirement: Bencode B21 Dynamic maps

The adapters SHALL map unique-key associative containers with owning std::string keys to dictionaries with binary keys. Input SHALL reject duplicate and descending wire keys independently of container iteration order. Distinct keys that collide under the destination comparator SHALL report sink_error. The writer SHALL emit keys in ascending unsigned byte order without modifying the source.

#### Scenario: Bencode B21 Dynamic maps

- **GIVEN** a map with empty, embedded-zero and high-octet keys
- **WHEN** the application serializes it and reads it back
- **THEN** the dictionary has strictly increasing byte keys and the decoded map preserves all key and value bytes

### Requirement: MessagePack M01 Type system

Every reader SHALL represent the nine types of the specification: nil, boolean, integers from
-(2^63) to 2^64-1, binary32 and binary64 floats, str, bin, arrays, maps and extensions with a
signed 8-bit type. Lengths and counts up to 2^32-1 SHALL be accepted within the configured budgets.

#### Scenario: MessagePack M01 Extreme integers

- **GIVEN** the inputs `d3 80 00 00 00 00 00 00 00` and `cf ff ff ff ff ff ff ff ff`
- **WHEN** a view reads them as `std::int64_t` and `std::uint64_t`
- **THEN** the values are -(2^63) and 2^64-1

### Requirement: MessagePack M02 Every width

The parser, the cursor and the views SHALL accept every format of every family, minimal or not,
and SHALL report the exact wire format of each token. A signed format holding a non-negative
value SHALL read as the same integer as its minimal form.

#### Scenario: MessagePack M02 Non-minimal widths

- **GIVEN** the inputs `d0 05`, `d9 01 61`, `dc 00 01 c0` and `c7 01 01 aa`
- **WHEN** they are read
- **THEN** they denote 5, "a", `[nil]` and an extension of type 1 with data `aa`, with the
  formats int8, str8, array16 and ext8

### Requirement: MessagePack M03 The never-used marker

A reader SHALL refuse the marker `c1` wherever a value is expected, with `reserved_marker` at its
offset. The encoder SHALL never write it.

#### Scenario: MessagePack M03 Marker as a map key

- **GIVEN** the input `81 c1 c0`
- **WHEN** any reader reads it
- **THEN** it fails with reserved_marker at offset 1

### Requirement: MessagePack M04 Floats keep their bits

Readers SHALL expose the raw bits and width of every float. Widening binary32 to binary64 SHALL
keep sign, quiet bit and payload. Narrowing SHALL happen only when binary32 holds the value
exactly, a NaN only when its payload fits.

#### Scenario: MessagePack M04 Signaling NaN widened

- **GIVEN** the input `ca 7f 80 00 01`
- **WHEN** it is read as a double
- **THEN** the double has the bits `7ff0000020000000`

### Requirement: MessagePack M05 str and bin

str and bin SHALL be distinct families. Native events and views SHALL expose str bytes unchanged,
valid UTF-8 or not, and SHALL offer a checked UTF-8 accessor.

#### Scenario: MessagePack M05 Raw str bytes

- **GIVEN** the input `a2 c3 28`
- **WHEN** a view reads it with as_str and with as_utf8
- **THEN** as_str returns the two bytes and as_utf8 fails with invalid_utf8

### Requirement: MessagePack M06 Arrays and maps

A map SHALL hold pairs whose keys can be values of any type, including arrays and maps. Native
events and views SHALL keep every pair in wire order, repeated keys included.

#### Scenario: MessagePack M06 Keys of any type

- **GIVEN** the input `85 c0 c0 01 c2 a1 61 c3 c4 01 00 90 90 81 80 d4 05 00`
- **WHEN** the cursor reads it
- **THEN** it delivers five pairs whose keys are nil, 1, "a", a bin and an empty array

### Requirement: MessagePack M07 Extensions

An extension SHALL expose its type as a signed 8-bit integer and its data byte for byte, for
every type, reserved types included.

#### Scenario: MessagePack M07 Reserved type

- **GIVEN** the input `d4 fe 00`
- **WHEN** a view reads it
- **THEN** the type is -2 and the data is `00`

### Requirement: MessagePack M08 Timestamp extension

Under the default timestamp policy every reader SHALL refuse, with invalid_timestamp at the
marker's offset, a type -1 extension whose length is not 4, 8 or 12 or whose nanoseconds reach one
billion, and the encoder SHALL refuse to write one. Under the opaque policy such an extension
SHALL be data like any other. The encoder SHALL write an instant in the smallest layout.

#### Scenario: MessagePack M08 Nanoseconds out of range

- **GIVEN** the input `d7 ff ee 6b 28 00 00 00 00 00`
- **WHEN** it is indexed with the default options
- **THEN** indexing fails with invalid_timestamp at offset 0

#### Scenario: MessagePack M08 Smallest layout

- **GIVEN** the instant of 1514862245 seconds and 678901234 nanoseconds
- **WHEN** the encoder writes it
- **THEN** the bytes are `d7 ff a1 dc d7 c8 5a 4a f6 a5`

### Requirement: MessagePack M09 Negative instants

A timestamp SHALL hold seconds as the floor of the instant and nanoseconds below one billion that
are added to them. Conversions to and from nanosecond time points SHALL check overflow.

#### Scenario: MessagePack M09 Half a second before the epoch

- **GIVEN** the input `c7 0c ff 1d cd 65 00 ff ff ff ff ff ff ff ff`
- **WHEN** it is read as a timestamp and converted to a time point
- **THEN** the timestamp is -1 seconds and 500000000 nanoseconds, and the time point is
  -500000000 nanoseconds

### Requirement: MessagePack M10 Untrusted counts

Readers SHALL check every declared length and count against the configured budgets and, when the
input is final, against the remaining bytes, before allocating or delivering anything for the
value. Map members SHALL be counted as 2N in 64 bits.

#### Scenario: MessagePack M10 A huge claim in a short buffer

- **GIVEN** the input `df ff ff ff ff`, which claims 2^32-1 pairs
- **WHEN** it is read with the default budgets, then with pair and input budgets that admit the claim
- **THEN** it fails at offset 0 with element_limit_exceeded, then with incomplete, before anything
  is reserved for the pairs

### Requirement: MessagePack M11 Truncation and offsets

A reader SHALL distinguish input that ends too early (incomplete) from malformed input and SHALL
report the absolute offset of the failing token, or of the end of the input when a value was
expected there.

#### Scenario: MessagePack M11 Truncated string

- **GIVEN** the input `d9 01`
- **WHEN** the cursor reads it
- **THEN** it fails with incomplete

### Requirement: MessagePack M12 Push parser

`basic_parser` SHALL consume fragments of any size, including empty ones, stop at the end of one
root leaving the suffix, deliver payload fragments whose sizes add up to the declared length, keep
the first failure until reset, stop on `fail(ec)` and on a handler refusal.

#### Scenario: MessagePack M12 Every split

- **GIVEN** a small fixture and every split of it into two writes
- **WHEN** the parser consumes the two writes
- **THEN** it delivers the same logical events as for one write and consumes every byte

### Requirement: MessagePack M13 Cursor

The cursor SHALL be primed by its constructor, advance one event per `next`, skip a container with
`skip`, keep its first failure, read one root with single framing (trailing bytes are
trailing_data) or concatenated roots with sequence framing, and model `wire::event_cursor`.

#### Scenario: MessagePack M13 Wire pump

- **GIVEN** a cursor over `{"a":42}`
- **WHEN** `wire::drive` runs a visitor that prints keys
- **THEN** the visitor sees the key "a" and the drive completes

### Requirement: MessagePack M14 Views

`parse_view` SHALL index one complete root, borrow the input, keep its records in a caller-chosen
memory resource or in caller storage, and give each value its kind, format, exact encoded bytes
and payload. Temporary owning input, the root of a temporary document and a handle borrowed
through the arrow operator of a temporary result SHALL NOT compile.

#### Scenario: MessagePack M14 Caller storage

- **GIVEN** the input `81 a1 61 2a` and an array of eight index records
- **WHEN** it is indexed into the array
- **THEN** the document has three records and the index allocates nothing

### Requirement: MessagePack M15 Reader agreement

The parser, the cursor and the views SHALL accept the same inputs and report the same events,
errors and offsets, since all step one recognizer.

#### Scenario: MessagePack M15 Random documents

- **GIVEN** documents from a seeded generator and their single-byte mutations
- **WHEN** each is read by the parser in one write, the parser in chunks, the cursor and a view
- **THEN** all four agree on acceptance and on the exact events

### Requirement: MessagePack M16 Encoder validation

The encoder SHALL validate each call before writing. On a validation failure
or insufficient capacity in a span or counting sink it SHALL leave the output
unchanged. Previously accepted calls SHALL remain committed. If another sink
accepts a header and refuses the payload, the encoder SHALL count all accepted
bytes and retain the error. The encoder SHALL require exactly the declared
members before a container closes, refuse a second root and keep its first
failure until reset.

Native payload events SHALL preserve the declared total, kind, format and
extension type across fragments. Offsets and the partial flag SHALL agree
with the delivered bytes. The encoder SHALL reject an inconsistent fragment
before emitting its bytes.

#### Scenario: MessagePack M16 One call and two calls

- **GIVEN** a span sink with three bytes remaining
- **WHEN** the caller submits `str("abc")`
- **THEN** the call reports `insufficient_buffer` without publishing the header
- **AND** a separate successful `begin_str(3)` followed by a refused payload retains its header

#### Scenario: MessagePack M16 Last fragment

- **GIVEN** a deterministic map with a previous key
- **WHEN** a final string fragment would complete a duplicate key
- **THEN** the encoder rejects the fragment without writing it
- **AND** the prefix accepted in earlier calls remains intact

#### Scenario: MessagePack M16 Changed total at an equal remaining length

- **GIVEN** a three-byte string whose first byte was already written
- **WHEN** an event announces a four-byte string at offset two with two bytes left
- **THEN** the encoder reports `count_mismatch` and retains the previous position

#### Scenario: MessagePack M16 Missing member

- **GIVEN** an encoder that opened a map of two pairs and wrote one pair
- **WHEN** `end_map` is called
- **THEN** it fails with count_mismatch and every later operation reports it

### Requirement: MessagePack M17 Minimal and requested widths

The encoder SHALL write the smallest format by default, non-negative integers in the uint family,
and SHALL write a requested format when it holds the value.

#### Scenario: MessagePack M17 Tie-break

- **GIVEN** the value 32767
- **WHEN** the encoder writes it by default and as int16
- **THEN** the bytes are `cd 7f ff` and `d1 7f ff`

### Requirement: MessagePack M18 Compatibility mode and UTF-8 check

In compatibility mode the encoder SHALL use neither str8 nor the bin family. With UTF-8 checking
on, it SHALL refuse a str that is not well-formed UTF-8.

#### Scenario: MessagePack M18 A 32-byte str

- **GIVEN** a 32-byte str and compatibility mode
- **WHEN** the encoder writes it
- **THEN** the head is `da 00 20`

### Requirement: MessagePack M19 Deterministic profile

Under the deterministic profile, a library policy, the encoder SHALL accept only minimal integer,
str, bin, ext, array and map formats and SHALL require map keys to increase strictly by their
encoded bytes. The typed writer SHALL produce that order for records and dynamic maps.

#### Scenario: MessagePack M19 One encoding for any iteration order

- **GIVEN** two equal manifests whose unordered tag maps iterate in different orders
- **WHEN** both are serialized under the deterministic profile
- **THEN** the bytes are equal and the keys increase by their encodings

### Requirement: MessagePack M20 Typed records

A described record SHALL map to a map with str keys in declaration order, each key resolved as the
MessagePack override, then `wire::field_name`, then the identifier. Records SHALL be closed:
unknown keys are unknown_field unless ignored, missing ones missing_field, repeated ones
duplicate_key, and a key that is not a str is type_mismatch. Under the UTF-8 policy a
malformed key SHALL be invalid_utf8 before any decision to ignore unknown names.

#### Scenario: MessagePack M20 Shared file entry

- **GIVEN** `file_entry{"demo", 42}` whose member size is renamed "length"
- **WHEN** it is serialized
- **THEN** the bytes are `82 a4 6e 61 6d 65 a4 64 65 6d 6f a6 6c 65 6e 67 74 68 2a` and
  codecs::decode_into and projection read the same record back

### Requirement: MessagePack M21 Typed text and bytes

`std::string` SHALL map to str and `std::vector<std::byte>` to bin; neither SHALL initialize from
the other family. `std::string` SHALL hold well-formed UTF-8 in both directions (invalid_utf8)
unless the operation is instantiated with `text_policy::opaque`. Under the default policy a record
name that is not well-formed UTF-8 SHALL NOT compile; under the opaque policy it SHALL be written
and matched as its bytes. Typed reading SHALL assemble a str fragmented by the library's readers
and SHALL refuse with invalid_state fragments that do not carry their total length and offset,
without reporting success for a prefix.

#### Scenario: MessagePack M21 Opaque opt-in

- **GIVEN** a one-element array holding the str `c3 28`
- **WHEN** it is parsed into `std::vector<std::string>` by default and with the opaque policy
- **THEN** the default fails with invalid_utf8 and the opaque policy keeps the two bytes

### Requirement: MessagePack M22 Typed numbers

Integers SHALL convert exactly with a range check (integer_overflow); integers and floats SHALL
NOT convert into each other (type_mismatch). `float` and `double` SHALL keep their width on output,
`double` SHALL read binary32 bit for bit and `float` SHALL read binary64 only when exact
(unsupported_value otherwise).

#### Scenario: MessagePack M22 Overflow

- **GIVEN** a record with an `std::uint8_t` member and the value 256 on the wire
- **WHEN** it is parsed and projected
- **THEN** both fail with integer_overflow

### Requirement: MessagePack M23 Typed timestamps and keys

`message_pack::timestamp` SHALL map to the timestamp extension, and typed reading SHALL accept or
refuse it the same way wherever fragmented input is cut, under either timestamp policy. Dynamic
maps SHALL admit `std::string` and integer keys; other key types, `char`, `long double` and
multimaps SHALL be excluded at compile time.

#### Scenario: MessagePack M23 A timestamp cut anywhere

- **GIVEN** the input `c7 0c ff 1d cd 65 00 ff ff ff ff ff ff ff ff` and the opaque timestamp policy
- **WHEN** it is written to `parser_for<timestamp>` in two parts, for every split point
- **THEN** every split yields -1 seconds and 500000000 nanoseconds

#### Scenario: MessagePack M23 Integer keys

- **GIVEN** `std::map<std::int32_t, std::string>{{-33, "m"}, {0, "z"}, {300, "w"}}`
- **WHEN** it is serialized
- **THEN** the bytes are `83 d0 df a1 6d 00 a1 7a cd 01 2c a1 77`

### Requirement: MessagePack M24 Destinations

In the default incremental reader a record or scalar SHALL be assigned only when complete. A sequence or map destination
SHALL be cleared and receive complete entries one at a time; a refused insertion SHALL be
sink_rejected. Projection SHALL reserve at most 1 MiB for a sequence before its elements convert. A
source holding a sequence or map of unknown size SHALL NOT compile, since a MessagePack head
declares its count.

#### Scenario: MessagePack M24 A small document with a large count

- **GIVEN** an array of 16384 empty maps and a destination whose element takes hundreds of bytes
- **WHEN** the array is projected into a `std::pmr::vector` of that element
- **THEN** projection fails with missing_field and no allocation exceeds 1 MiB

#### Scenario: MessagePack M24 Unique index

- **GIVEN** a Boost.MultiIndex container with a unique index on the name
- **WHEN** an array holding two entries named "a" is parsed into it
- **THEN** parsing fails with sink_rejected and the container holds one entry

### Requirement: MessagePack M25 Serializer

The serializer SHALL produce, for every buffer size, the bytes the encoder writes for the same
value; SHALL report insufficient_buffer for zero capacity without progress and invalid_state before
any reset; SHALL be reusable for another value after reset; and SHALL keep a failure until reset.

#### Scenario: MessagePack M25 Buffer sizes

- **GIVEN** a record with strings and a bin larger than the packet's inline storage
- **WHEN** it is read with buffers of 1, 2, 3, 7 and 4096 bytes
- **THEN** every output equals the encoder's

### Requirement: MessagePack M26 Complete operations

`codecs::decode_into` SHALL read exactly one root and report `trailing_data` or `incomplete` when appropriate. `codecs::encode` SHALL return the complete output or the conversion error.

#### Scenario: MessagePack M26 Trailing byte

- **GIVEN** the file entry fixture followed by `c0`
- **WHEN** it is parsed into a file entry
- **THEN** parsing fails with trailing_data

### Requirement: MessagePack M27 Codecs

The optional Codecs adapter SHALL convert every Wire source and destination with
`formats::message_pack`, report the exact encoded size, write into exactly that many bytes, report
output_too_small for fewer, and decode exactly one root.

#### Scenario: MessagePack M27 Exact size

- **GIVEN** the manifest fixture
- **WHEN** Codecs sizes and encodes it
- **THEN** the size is 37 and the bytes equal the fixture

### Requirement: MessagePack M28 Bridge

The event writer SHALL declare only the operations MessagePack represents. Forwarding the events of
a cursor SHALL reproduce input in minimal formats byte for byte; an event MessagePack cannot
represent SHALL be refused with unsupported_value and SHALL write nothing.

#### Scenario: MessagePack M28 Split string

- **WHEN** a producer supplies a definite str or bin in successive fragments
- **THEN** one complete string is written with its original length and bytes

#### Scenario: MessagePack M28 Lossy event

- **GIVEN** a generic undefined event, a tag, a decimal integer and a float of width 16
- **WHEN** each is forwarded to the event writer
- **THEN** each is refused with unsupported_value and the encoder has written nothing

### Requirement: MessagePack M29 Errors

Native MessagePack failures SHALL use stable codes in the category `webcpp.message_pack`.
A sink MAY return its own error. A refused event in `wire::forward` or the event writer
SHALL retain `wire::errc::unsupported_value`. The Wire condition `stopped` has no
MessagePack counterpart. The binding SHALL translate `invalid_text` to `invalid_utf8`
and use the matching native code for other shared conditions with a native counterpart.
Complete conversions SHALL preserve Codecs preflight errors.

#### Scenario: MessagePack M29 Shared condition

- **GIVEN** the Wire condition invalid_text
- **WHEN** the binding translates it
- **THEN** the code is message_pack invalid_utf8

#### Scenario: MessagePack M29 A refused forward

- **GIVEN** an integer below -(2^63) offered to the event writer
- **WHEN** it is forwarded
- **THEN** the encoder keeps webcpp.wire unsupported_value and has written nothing

### Requirement: MessagePack M30 Exception configuration

`WEBCPP_DATA_FORMATS_MESSAGE_PACK_NO_EXCEPTIONS` SHALL remove every throwing overload; it SHALL be defined when
WebCPP has no exceptions and MAY be defined by the developer. Every other operation SHALL report
errors as values in both builds.

#### Scenario: MessagePack M30 Both builds

- **GIVEN** the test suite
- **WHEN** it is built with exceptions on and off
- **THEN** every registered test passes in both builds

### Requirement: BSON B01 Documents and their lengths

A reader SHALL accept a root only when it is a document whose int32 length counts itself and its
terminating 0x00, is at least 5, and fits the input once the input is final. A negative length,
a length below 5 and an overrun SHALL be distinct errors reported at the length field.

#### Scenario: BSON B01 The mission fixture

- **GIVEN** the bytes `0c 00 00 00 10 61 00 2a 00 00 00 00`
- **WHEN** the parser, the cursor and the views read them
- **THEN** each delivers `{"a": int32(42)}` with the value at offset 7

#### Scenario: BSON B01 Malformed lengths

- **GIVEN** the fixture with its length replaced by -1, by 4 and by 13
- **WHEN** any reader reads each input
- **THEN** the errors are `negative_length`, `document_too_short` and `document_overrun`, all at
  offset 0

### Requirement: BSON B02 Bounds before content

Every length SHALL be validated against its bound before anything inside it is read: a child
against its parent's terminator, a value against the end of its document, a code with scope's
string and scope against its total. No read SHALL cross a declared boundary, and payloads SHALL
never be scanned for delimiters.

#### Scenario: BSON B02 A child that takes its parent's terminator

- **GIVEN** a document whose embedded array declares one byte more than remains before the
  parent's terminator
- **WHEN** it is read
- **THEN** the error is `document_overrun` at the array's length field and nothing inside the
  array is delivered

#### Scenario: BSON B02 A value that takes its document's terminator

- **GIVEN** an array declaring 11 bytes whose int32 element would end on its last byte
- **WHEN** it is read
- **THEN** the error is `element_overrun` at the int32 value

### Requirement: BSON B03 Element framing

A type byte SHALL be one of 0x01 to 0x13, 0x7F or 0xFF; any other byte SHALL be
`unknown_element_type`. A 0x00 type byte before a document's last byte SHALL be
`unexpected_terminator`, and the last byte SHALL be 0x00 (`invalid_terminator`). An element name
SHALL end with 0x00 before the terminator and SHALL be UTF-8.

#### Scenario: BSON B03 A name written with an embedded zero

- **GIVEN** an element written with the name `k\0`
- **WHEN** it is read
- **THEN** the error is `unexpected_terminator` at the byte where a type byte was expected

### Requirement: BSON B04 Strings

A string, JavaScript code, symbol or DBPointer namespace SHALL declare its content length plus one,
at least 1, SHALL end with 0x00 and SHALL hold UTF-8; embedded 0x00 bytes inside the content
SHALL be accepted and kept.

#### Scenario: BSON B04 Embedded zeroes

- **GIVEN** a string whose content is `ab\0bab\0babab`
- **WHEN** it is read and written again
- **THEN** the content keeps all twelve bytes and the output equals the input

#### Scenario: BSON B04 Invalid text

- **GIVEN** a string holding a lone 0xE9 byte
- **WHEN** it is read
- **THEN** the error is `invalid_utf8` at that byte

### Requirement: BSON B05 Binary data

Binary length SHALL exclude the subtype byte. Subtype 0x02 SHALL hold an inner int32 equal to the
outer length minus 4, delivered as its inner payload and written back with it. Every subtype
SHALL be accepted and kept.

#### Scenario: BSON B05 Old binary

- **GIVEN** binary subtype 0x02 of outer length 6 and inner length 3
- **WHEN** it is read
- **THEN** the error is `invalid_old_binary_length` at the inner length field

### Requirement: BSON B06 Fixed-width and valueless types

Double, ObjectId, boolean, UTC datetime, int32, timestamp, int64 and decimal128 SHALL have their
fixed widths and end before the document's terminator; a boolean SHALL be 0x00 or 0x01; null,
undefined, min key and max key SHALL have no payload. Double and decimal128 bits SHALL be kept
exactly.

#### Scenario: BSON B06 Boolean bytes

- **GIVEN** a boolean byte 0x03
- **WHEN** it is read
- **THEN** the error is `invalid_boolean` at that byte

#### Scenario: BSON B06 NaN payloads

- **GIVEN** a double with bits `0x7ff8000000000012`
- **WHEN** it is read, mapped to `double` and written again
- **THEN** the bits are unchanged

### Requirement: BSON B07 Arrays

In the strict policy, the default, array keys SHALL be "0", "1", ... in sequence
(`invalid_array_key` otherwise). The accept policy SHALL ignore array keys and keep the elements
in order. Writers SHALL always generate canonical keys.

#### Scenario: BSON B07 Degenerate keys

- **GIVEN** an array keyed "1" then "0"
- **WHEN** it is read strictly and then with the accept policy and written again
- **THEN** the strict read fails with `invalid_array_key` and the lenient copy is keyed "0", "1"

### Requirement: BSON B08 Regular expressions

A regex SHALL be two UTF-8 strings ending with 0x00 before the terminator. Readers SHALL keep
options in their encoded order by default; the sorted policy SHALL require strictly ascending
options. The encoder SHALL refuse unsorted options and 0x00 in either string.

#### Scenario: BSON B08 Unsorted options

- **GIVEN** a regex with options `mix`
- **WHEN** it is read with the default and the sorted policy
- **THEN** the default keeps `mix` and the sorted policy fails with `unsorted_regex_options`

### Requirement: BSON B09 Code with scope and DBPointer

A code with scope SHALL declare a total of at least 14 bytes equal to 4 plus its string plus its
scope, and its scope SHALL be validated as a document. A DBPointer SHALL be a string followed by
12 bytes inside its document.

#### Scenario: BSON B09 A scope cut short

- **GIVEN** a code with scope declaring 31 bytes whose 19-byte scope would end one byte later
- **WHEN** it is read
- **THEN** the error is `document_overrun` at the scope's length field

### Requirement: BSON B10 Single documents and sequences

A single-document read SHALL refuse bytes after the root (`trailing_data`). The parser SHALL
consume only the root's prefix and return the bytes it used; the cursor SHALL offer explicit
single and sequence framing, and a truncated buffer SHALL be an error, never a normal end.

#### Scenario: BSON B10 Two documents in a row

- **GIVEN** two documents back to back
- **WHEN** a cursor reads them with sequence framing
- **THEN** both are delivered and the cursor ends without an error

### Requirement: BSON B11 One recognizer and any fragmentation

The parser, the cursor and the views SHALL step one recognizer. Fed in one final write, the
parser SHALL report the same error and offset as the cursor and the views. Input split at any
byte SHALL produce the same events, fragments of names and strings joined.

#### Scenario: BSON B11 Every split

- **GIVEN** each small fixture
- **WHEN** it is written to the parser in two parts at every position and one byte at a time
- **THEN** the joined events equal those of a single write

### Requirement: BSON B12 Limits apart from format rules

Depth, document size, name, string and binary sizes and element counts SHALL be configurable
limits with their own errors. The defaults SHALL admit every document the format can express
except nesting deeper than 128 levels. MongoDB's 16 MiB SHALL be an opt-in value. No reader SHALL
allocate from a declared length or recurse over nesting.

#### Scenario: BSON B12 A nesting bomb

- **GIVEN** 20,000 nested documents and a depth limit of 100,000
- **WHEN** the three readers read them
- **THEN** each accepts them with the same trace and no native recursion

### Requirement: BSON B13 Borrowed views

`parse_view` SHALL index a whole document in records from a memory resource or caller storage,
SHALL give exact `encoded_bytes()` intervals and typed accessors that never convert between
types, and SHALL refuse a temporary document and a temporary owning input at compile time.

With exceptions enabled, `parse_view` SHALL report `allocation_failure` if its
resource refuses every allocation. With checked MSVC iterators a resource that
accepts a probe and then refuses the actual proxy can terminate the program.

#### Scenario: BSON B13 Refusing resource

- **GIVEN** exceptions are enabled and a resource refuses every request
- **WHEN** a caller indexes a complete document with growable records
- **THEN** the error is `allocation_failure` at offset zero and no view is exposed

#### Scenario: BSON B13 Caller storage

- **GIVEN** too few caller records for a document
- **WHEN** it is indexed into them
- **THEN** the error is `workspace_exhausted` and no view is exposed

### Requirement: BSON B14 Validating push encoder

The encoder SHALL write into a seekable sink, patching lengths; a forward-only sink SHALL be a
compile-time error. It SHALL refuse a key outside a document, a value without a key, a second
root, unbalanced ends, a non-document root, 0x00 in names, invalid UTF-8 and the limits, without
repairing anything, and SHALL return the first failure until reset.

#### Scenario: BSON B14 Misuse is sticky

- **GIVEN** an encoder inside a document
- **WHEN** a value is written without a key, then null and the end of the document
- **THEN** all three calls fail with `missing_key` until reset

### Requirement: BSON B15 Pull serializer

The serializer SHALL write a described record or a dynamic map into caller buffers of any size,
SHALL size the whole output in a checked pass before the first byte, SHALL produce the same bytes
as the push encoder, SHALL report zero capacity without progress, and SHALL keep a failure until
reset. A source changed between the passes SHALL fail with `invalid_state`.

#### Scenario: BSON B15 Buffer sizes

- **GIVEN** the shared manifest
- **WHEN** it is read through buffers of 1, 2, 3, 7 and 4096 bytes
- **THEN** every output equals the push encoder's

### Requirement: BSON B16 Typed mapping

The Wire binding SHALL map records to documents in declaration order, `std::string` to UTF-8
strings, `std::vector<std::byte>` to binary subtype 0x00, signed integers up to 32 bits to
int32, 64-bit signed integers and unsigned integers up to 32 bits to int64, `std::uint64_t` to
int64 with `unsupported_value` above the int64 maximum, `double` to double, and maps with
`std::string` keys to documents. Reading SHALL be exact and range checked, records SHALL be
closed, and a refused insertion SHALL be reported. A root SHALL be a document at compile time;
`float`, the character types and maps without `std::string` keys SHALL be refused at compile
time. Element names written from map keys SHALL be refused with `embedded_null` when they hold
0x00, at any depth.

#### Scenario: BSON B16 The shared file entry

- **GIVEN** `file_entry{"demo", 42}` with `size` renamed `length`
- **WHEN** it is serialized
- **THEN** the bytes are `24000000 02 6e616d6500 0500000064656d6f00 12 6c656e67746800
  2a00000000000000 00`, and codecs::decode_into, the views with project and Codecs read it back

#### Scenario: BSON B16 A unique index refuses a duplicate

- **GIVEN** a record holding a Boost.MultiIndex container with a unique index on the name
- **WHEN** a document lists two entries with the same name
- **THEN** reading fails with `sink_rejected`

### Requirement: BSON B17 Typed parsing without an index

`codecs::decode_into` SHALL decode one complete document directly through the parser, SHALL report
malformed input as malformed even after the destination refused a value, and `parser_for<T>`
SHALL accept the same input in fragments. After `reset()`, a `parser_for<T>` SHALL read its next
root as a fresh parser would, whatever ended the previous root.

#### Scenario: BSON B17 Malformation after a refusal

- **GIVEN** a document whose unknown first name precedes an int32 that overruns the document
- **WHEN** `codecs::decode_into` reads it into a closed record
- **THEN** the error is `element_overrun`

#### Scenario: BSON B17 Reuse after a failure

- **GIVEN** a `parser_for<file_entry>` stopped by a refusal, by a malformation inside a code with
  scope, or by `fail()` at any byte of a nested document
- **WHEN** it is reset and fed a valid document
- **THEN** the error is clear, the parser and its handler are done, and the destination holds
  the new document

### Requirement: BSON B18 Generic events and the bridge

Each BSON value SHALL be one Wire event; integers SHALL carry their type byte in `subtype`. The
event writer SHALL declare only what BSON represents and SHALL refuse every other event with
`unsupported_value` without writing. It SHALL declare `integer(negative, argument, subtype)`, so
that forwarding a `wire_cursor` into the encoder through `adapters::forward` or plain
`wire::forward` keeps int32 and int64 apart and reproduces canonical input exactly. An integer
whose subtype is not a BSON integer type byte SHALL take the smallest of int32 and int64 that
holds it.

#### Scenario: BSON B18 Lossless copy

- **GIVEN** a document of every native type, deprecated ones included
- **WHEN** its generic events are forwarded into the encoder
- **THEN** the output equals the input

#### Scenario: BSON B18 Integer widths through wire::forward

- **GIVEN** a document of int32 and int64 values at the limits of both ranges, at the root and
  nested, including an int64 holding 1
- **WHEN** its `wire_cursor` events go through plain `wire::forward` into the encoder
- **THEN** the output equals the input, and an integer event of subtype 0x10 whose value needs
  int64 is refused with `unsupported_value`

#### Scenario: BSON B18 Lossy events

- **GIVEN** the integer 2^64 - 1, a 32-bit float and a tag
- **WHEN** each is forwarded
- **THEN** each is refused with `unsupported_value`

### Requirement: BSON B19 Codecs

The optional Codecs adapter SHALL measure the exact size, write into the preflighted span with
the serializer (`output_too_small` when it does not fit) and decode one strict document into a
fresh value.

#### Scenario: BSON B19 Trailing bytes

- **GIVEN** an encoded file entry followed by one byte
- **WHEN** Codecs decodes it
- **THEN** the error is `trailing_data`

### Requirement: BSON text input

The Decimal128 parser SHALL preserve all significant digits, signed zero and exact exponent
adjustments and SHALL reject malformed input and inexact rounding. The optional Extended
JSON v2 adapter SHALL validate the complete shape and values of recognized wrappers,
including keys in either order, before accepting their BSON representation. It SHALL reject
invalid Base64, invalid object identifiers and out-of-range numbers. Neither text facility
SHALL introduce a JSON dependency into the native BSON reader.

#### Scenario: Inexact conversion

- **WHEN** a decimal requires discarding a nonzero digit to fit 34 significant digits
- **THEN** conversion reports invalid_decimal128_text

#### Scenario: Relaxed real number below the binary64 range

- **WHEN** a relaxed real number such as `1e-9999` would round a nonzero value to zero
- **THEN** the adapter reports `invalid_extended_json` before writing any BSON bytes
- **AND** a true signed zero retains its sign and representable subnormal results remain valid

#### Scenario: Invalid nested wrapper

- **WHEN** a nested scope appears without its code
- **THEN** the adapter rejects the document and callers discard any written prefix

### Requirement: BSON B20 Licensed test data

Third-party test data SHALL be part of the library only under a licence compatible with BSL-1.0
or with the owner's approval, unchanged, beside its licence and a record of its source, commit,
licence, files, adaptation and approval. The MongoDB corpus (CC BY-NC-SA 3.0 US, approved by the
owner on 2026-12-19) SHALL be committed in `test/bson/external/bson-corpus`, and the test `bson_corpus`
SHALL read it from there by default on every declared target, a directory the developer names
taking its place.

#### Scenario: BSON B20 Committed corpus

- **GIVEN** the 31 committed corpus files and no directory named by the developer
- **WHEN** the test `bson_corpus` runs on any lane
- **THEN** its 731 valid cases and 75 decode errors pass through the parser, the cursor and the
  views, and its 180 parse errors (Extended JSON and decimal128 text) are rejected by the corresponding text parsers

#### Scenario: BSON B20 Named directory

- **GIVEN** a corpus directory given as the first argument or in `WEBCPP_DATA_FORMATS_BSON_CORPUS`
- **WHEN** the test `bson_corpus` runs
- **THEN** it reads that directory instead of the committed one

### Requirement: UBJSON U01 Draft 12 markers only

The grammar SHALL accept exactly the Draft 12 markers `Z N T F i U I l L d D H C S [ ] { } $ #`
in their positions and SHALL refuse every other byte where a marker is expected, including the
BJData markers `u m M h B` and the Draft 8 markers `E s a o A`, with `invalid_marker` at the
offset of the byte.

#### Scenario: UBJSON U01 A BJData marker

- **GIVEN** the input `75 01 00`
- **WHEN** any reader reads it
- **THEN** it fails with `invalid_marker` at offset 0

### Requirement: UBJSON U02 Numbers

Integers and floats SHALL be read big-endian with their exact widths; every bit pattern SHALL be
accepted, including non-minimal integer markers, negative zero, infinities and NaN with its
payload.

#### Scenario: UBJSON U02 A non-minimal integer

- **WHEN** the input `4c 00 00 00 00 00 00 00 05` is read
- **THEN** the value is the integer 5 with the marker `L`

### Requirement: UBJSON U03 High-precision numbers

The text of `H` SHALL follow the JSON number grammar (no sign `+`, no leading zero, no bare dot,
no empty text, ASCII digits only) and SHALL be refused with `invalid_number` otherwise. Views
SHALL keep the spelling. Conversion to an integer type SHALL be exact by value: an integral
value converts, any other value is `unsupported_value`, a value outside the type is
`integer_overflow`.

#### Scenario: UBJSON U03 An integral value spelled with an exponent

- **GIVEN** the input `48 55 05 31 2e 30 65 31` (the text `1.0e1`)
- **WHEN** it is converted to `int`
- **THEN** the result is 10 and the view's spelling is still `1.0e1`

#### Scenario: UBJSON U03 The specification's own erratum

- **WHEN** the input `48 55 0a 2d 31 2e 39 33 2b 45 31 39 30` (`-1.93+E190`) is read
- **THEN** it fails with `invalid_number`

### Requirement: UBJSON U04 Characters

A `C` value SHALL be a byte from 0 to 127 and SHALL be refused with `invalid_char` above 127,
also as an element of an optimized `C` array.

#### Scenario: UBJSON U04 A char above 127

- **WHEN** the input `43 80` is read
- **THEN** it fails with `invalid_char` at offset 1

### Requirement: UBJSON U05 Strings and keys

Strings and object keys SHALL be well-formed UTF-8 (no overlong form, surrogate, value above
U+10FFFF, stray continuation or truncated sequence) and MAY contain zero bytes. Object keys SHALL
be a length and text without the `S` marker.

#### Scenario: UBJSON U05 A key with an S marker

- **WHEN** the input `7b 53 55 01 61 54 7d` is read
- **THEN** it fails with `key_expected` at offset 1

### Requirement: UBJSON U06 Lengths and counts

Lengths and counts SHALL use one of `i U I l L`; a negative value SHALL be `negative_length`, any
other marker `invalid_length`, and a value above the configured budget or the addressable size
`size_limit_exceeded` or `element_limit_exceeded`, before any allocation.

#### Scenario: UBJSON U06 A huge string length

- **WHEN** the input `53 4c 7f ff ff ff ff ff ff ff` is read
- **THEN** it fails with `size_limit_exceeded` at offset 1 and nothing is allocated for it

### Requirement: UBJSON U07 Optimized containers

A type after `$` SHALL be a value or container marker other than `N`, checked when the header is
read even for a zero count, and SHALL be followed by `#` and a count; elements of an optimized
container SHALL have no marker; optimized arrays of `Z`, `T` and `F` SHALL have no payload.

#### Scenario: UBJSON U07 No-op as a type

- **WHEN** the input `5b 24 4e 23 55 00` is read
- **THEN** it fails with `invalid_container_type` at offset 2

#### Scenario: UBJSON U07 A type without a count

- **WHEN** the input `5b 24 55 55 01 5d` is read
- **THEN** it fails with `missing_count` at offset 3

### Requirement: UBJSON U08 Counted containers

A counted container SHALL end right after its last element and SHALL NOT consume a closing
marker, which then belongs to the parent.

#### Scenario: UBJSON U08 A close after a counted array

- **WHEN** the input `7b 55 01 61 5b 23 55 00 5d 7d` is read
- **THEN** it fails with `unexpected_close` at offset 8

### Requirement: UBJSON U09 No-op placement

A no-op byte SHALL be skipped before and after the root, at element and key positions and
between a key and its value of an unoptimized container, and SHALL never count as an element; a
document of only no-op bytes SHALL be `incomplete`.

#### Scenario: UBJSON U09 A no-op in a counted array

- **WHEN** the input `5b 23 55 02 4e 55 01 55 02` is read
- **THEN** the value is the array `[1, 2]`

### Requirement: UBJSON U10 Framing

A single-root reader SHALL accept exactly one root followed only by no-op bytes and SHALL report
`trailing_data` at the first other byte; the cursor SHALL also read a sequence of roots on
request; the push parser SHALL consume one root and leave the suffix to its caller.

#### Scenario: UBJSON U10 Two roots

- **WHEN** a single-root reader reads `5a 5a`
- **THEN** it fails with `trailing_data` at offset 1

### Requirement: UBJSON U11 Logical budgets

Element and value budgets SHALL count logical elements and SHALL charge a declared count when the
header is read, so a container without payload bytes cannot exceed them.

#### Scenario: UBJSON U11 Many nulls from few bytes

- **WHEN** the input `5b 24 5a 23 4c 7f ff ff ff ff ff ff ff` is read with default limits
- **THEN** it fails with `element_limit_exceeded` at offset 4

### Requirement: UBJSON U12 One grammar, any fragmentation

The push parser, the cursor, the index builder and typed parsing SHALL step one token machine and
SHALL accept the same documents with the same errors at the same offsets; the push parser SHALL
give the same complete events (fragments concatenated), error, offset and consumed count for every
split of its input.

#### Scenario: UBJSON U12 Every split

- **GIVEN** any vector of the checklist
- **WHEN** it is written to the push parser in two pieces at every position
- **THEN** the complete events, the error, its offset and the consumed count equal those of one
  write

### Requirement: UBJSON U13 Push parser

`basic_parser<Handler>` SHALL deliver named callbacks returning `bool` with an error code, SHALL
deliver string, key and number fragments when input ends inside them, SHALL keep its first error
until reset, and SHALL deliver native events to a handler that declares `on_event` and suspend
after an event when the handler reports `paused()`.

#### Scenario: UBJSON U13 A refused callback

- **WHEN** a handler returns false from a callback without setting an error
- **THEN** the write fails with `handler_error` at the event's offset and later writes report it

### Requirement: UBJSON U14 Cursor

The cursor SHALL be primed by its constructor, SHALL report a truncated input as `incomplete`
distinct from the normal end, SHALL keep its failure, SHALL skip a subtree with `skip`, and SHALL
satisfy `wire::event_cursor` through a conversion of its native event.

#### Scenario: UBJSON U14 The Wire pump

- **WHEN** `wire::drive` runs a key-printing visitor over a cursor
- **THEN** every key is printed once with its depth

### Requirement: UBJSON U15 Views

`parse_view` SHALL publish an index only for a completely valid input, SHALL give each value its
exact encoded interval, SHALL address the elements of optimized fixed-size arrays without index
slots, and SHALL refuse temporary inputs and rvalue documents at compile time.

#### Scenario: UBJSON U15 The mission fixture as binary

- **WHEN** `5b 24 55 23 55 02 01 02` is indexed
- **THEN** `as_binary()` borrows the two bytes `01 02` and `at(1)` converts to 2

### Requirement: UBJSON U16 Encoder

The encoder SHALL validate each call before writing. On a validation failure
or insufficient capacity in a span or counting sink it SHALL leave the output
unchanged. If another sink refuses the payload after accepting the header,
the accepted bytes SHALL remain in the count. The encoder SHALL keep its first
error until reset, use the smallest integer markers, write an unsigned value
above the int64 range as `H` and check UTF-8, number text, counts, key positions
and closing calls.

#### Scenario: UBJSON U16 A short destination

- **GIVEN** a span sink with space for the header but one byte short of the whole token
- **WHEN** the caller submits a string, a key, high-precision number text or an optimized byte array
- **THEN** the encoder reports `insufficient_buffer` without changing the span, position or count

#### Scenario: UBJSON U16 Too many elements

- **GIVEN** an array opened with a count of 1 that already holds one element
- **WHEN** another element is written
- **THEN** the call fails with `count_mismatch` and nothing is written

### Requirement: UBJSON U17 Non-finite values

The encoder SHALL refuse infinity and NaN with `unsupported_value` by default, SHALL write their
bits with `non_finite::preserve`, and SHALL write `Z` with `non_finite::null`.

#### Scenario: UBJSON U17 The default

- **WHEN** a NaN double is written with default options
- **THEN** the call fails with `unsupported_value`

### Requirement: UBJSON U18 Pull serializer

`serializer` SHALL write the same bytes as `codecs::encode` for every buffer size, SHALL report a
zero-capacity read as `insufficient_buffer` without progress, SHALL keep a failure until reset,
and SHALL be reusable for another value after reset.

#### Scenario: UBJSON U18 One-byte reads

- **WHEN** a nested record with binary data is read through buffers of 1, 2, 3, 7 and 4096 bytes
- **THEN** every concatenation equals the complete output

### Requirement: UBJSON U19 Mapping of records

Described records SHALL be written as counted objects in declaration order with keys resolved by
the format override, then `wire::field_name`, then the identifier, written as lengths and text
without `S`; reading SHALL accept any order and any container form.

#### Scenario: UBJSON U19 The shared file entry

- **GIVEN** `file_entry{"demo", 42}` whose `size` member is renamed `length` by `wire::field_name`
- **WHEN** it is serialized
- **THEN** the bytes are `7b 23 55 02 55 04 6e 61 6d 65 53 55 04 64 65 6d 6f 55 06 6c 65 6e 67
  74 68 55 2a`

### Requirement: UBJSON U20 Exact conversions

Typed reading SHALL convert integers with a range check (`integer_overflow`), high-precision
numbers by value, floats by their bits (`float` takes `D` only when nothing is lost), and SHALL
never convert between integers and floats (`type_mismatch`).

#### Scenario: UBJSON U20 A float that does not fit

- **WHEN** `D` 0.1 is read into a `float`
- **THEN** reading fails with `unsupported_value`

### Requirement: UBJSON U21 Text and binary

`std::string` SHALL be read from `S` or `C` and written as `S`; `std::vector<std::byte>` SHALL be
written as `[$U#n` and read from an array of integers from 0 to 255; each SHALL refuse the other
with `type_mismatch`.

#### Scenario: UBJSON U21 The mission fixture

- **WHEN** `std::vector<std::byte>{1, 2}` is serialized
- **THEN** the bytes are `5b 24 55 23 55 02 01 02`

### Requirement: UBJSON U22 Closed records

A record SHALL refuse a missing, unknown or repeated key with `missing_field`, `unknown_field` or
`duplicate_key` unless unknown keys are explicitly ignored; a destination that refuses an
element SHALL be reported as `sink_rejected`; the default incremental reader SHALL assign a record or scalar root only when complete.

#### Scenario: UBJSON U22 A unique index

- **GIVEN** a Boost.MultiIndex container with a unique index on `name`
- **WHEN** an array of two entries with the same name is read into it
- **THEN** reading fails with `sink_rejected` and the first entry is kept

### Requirement: UBJSON U23 Typed paths agree

`codecs::decode_into`, `parser_for` at any split, a cursor driving `typed_reader` and `adapters::project`
SHALL accept the same inputs and produce the same values; `codecs::decode_into`, `parser_for` at any split
and the cursor SHALL report the same error, `parser_for` and the cursor at the same offset, also
for a root that is both malformed and refused by the destination.

#### Scenario: UBJSON U23 Random values

- **GIVEN** 400 deterministic random values of a record with every supported leaf
- **WHEN** each is serialized and read back by every path
- **THEN** every path returns the original value

#### Scenario: UBJSON U23 A refused and truncated string

- **GIVEN** a record whose integer member holds the truncated string `53 55 05 68 65`
- **WHEN** it is read with `parser_for` split at every position
- **THEN** every split fails with `incomplete` at the end of the input, as one write and the cursor
  do

### Requirement: UBJSON U24 Bridge

The event writer SHALL write the generic events UBJSON represents exactly and SHALL refuse
undefined, tags, extensions, fragments, floats of width 16 and non-text keys with
`unsupported_value`, writing nothing; forwarding a cursor over an input in the writer's forms for
scalars and containers SHALL reproduce it byte for byte, including the optimized value marker
on arrays and objects. Other accepted inputs SHALL keep their values. A cursor SHALL present an integral `H` as an `integer` event from
-2^64 to 2^64-1 and as a `decimal` event beyond.

#### Scenario: UBJSON U24 A serialized manifest

- **WHEN** the events of a cursor over a serialized manifest are forwarded into an encoder
- **THEN** the output equals the input

#### Scenario: UBJSON U24 Negative zero

- **WHEN** a cursor reads `48 55 02 2d 30`
- **THEN** its generic event is the integer 0, which Wire's generic conversion reads into an
  unsigned type, and forwarding it writes `55 00`

### Requirement: UBJSON U25 Codecs

The optional Codecs adapter SHALL report the exact size, SHALL write into a span of that size,
SHALL write nothing into a shorter span, and SHALL decode exactly one root.

#### Scenario: UBJSON U25 A short output

- **WHEN** a value is encoded into a span one byte shorter than its size
- **THEN** encoding fails with `output_too_small` and the span is unchanged

### Requirement: CSV C01 Explicit, strict dialect

Every choice RFC 4180 leaves open SHALL be a field of `csv::dialect`: delimiter, quote, line
breaks, final line break, header, byte order mark, blank lines, empty input, trailing
delimiter, ragged rows, repeated header names and text validation. The default dialect SHALL
read the RFC 4180 grammar with UTF-8 text and SHALL NOT sniff a delimiter or a header. The
quote SHALL NOT be `+`, `-` or `.`, which number texts use. An invalid dialect SHALL be
`invalid_dialect`.

#### Scenario: CSV C01 Default dialect

- **GIVEN** the default dialect
- **WHEN** `a\nb` is read
- **THEN** the read fails with `bare_lf` at offset 1, and with `line_breaks::crlf_or_lf` it
  yields two records

#### Scenario: CSV C01 Inconsistent dialect

- **GIVEN** a dialect whose delimiter equals its quote
- **WHEN** it is validated or used
- **THEN** the result is `invalid_dialect`

#### Scenario: CSV C01 Quote of number texts

- **GIVEN** a dialect whose quote is `-`, `+` or `.`
- **WHEN** it is validated or used
- **THEN** the result is `invalid_dialect`

### Requirement: CSV C02 RFC 4180 grammar

A reader SHALL accept exactly the RFC 4180 grammar under the selected dialect: a quoted field
holds the delimiter, CR, LF and doubled quotes as data; a quote inside an unquoted field is
`quote_in_unquoted_field`; a closing quote followed by anything other than the delimiter, a
line break or the end is `unexpected_after_quote`; the end inside quotes is
`unterminated_quote` at the opening quote; a final line break never creates a record.

#### Scenario: CSV C02 The quoted fixture

- **GIVEN** the input `a,"b,b","c""d"` CRLF
- **WHEN** any reader reads it
- **THEN** it yields one record with values `a`, `b,b` and `c"d` and raw slices `a`, `"b,b"`
  and `"c""d"`

#### Scenario: CSV C02 Malformed quotes

- **WHEN** `"a" ` and `a"b` and `"a` are read
- **THEN** they fail with `unexpected_after_quote` at 3, `quote_in_unquoted_field` at 1 and
  `unterminated_quote` at 0

### Requirement: CSV C03 Same result for every chunking

The push parser SHALL give the same events, up to piece boundaries, and the same failure at the
same position, for every partition of the input into chunks, empty chunks included; pieces
SHALL concatenate to the values.

#### Scenario: CSV C03 Every split of the fixtures

- **GIVEN** the quoted fixture and the record fixture `name,length` CRLF `demo,42` CRLF
- **WHEN** they are written in every partition of the quoted fixture and every single and double
  split of the record fixture, including between CR and LF and between doubled quotes
- **THEN** the values, raw coordinates and outcomes equal those of one write

### Requirement: CSV C04 Text validation

Under `text_validation::utf8` a field SHALL hold strict UTF-8 (no overlong form, surrogate or
value above U+10FFFF) and no control character other than CR and LF inside quotes; a UTF-8
sequence MAY straddle chunks. `utf8_controls` SHALL admit the controls; `none` SHALL check
nothing.

#### Scenario: CSV C04 Invalid and split sequences

- **WHEN** `\xC3,` is read, and `\xE2\x82\xAC` is written after one and after two bytes
- **THEN** the first fails with `invalid_utf8` and the second yields the field `€`

### Requirement: CSV C05 Byte order mark, blank lines and empty input

A UTF-8 byte order mark at offset 0 SHALL be `unexpected_bom` by default, text with
`bom_policy::accept` and removed with `strip`, also when split across chunks. A blank line SHALL
be one empty field, or skipped with `blank_lines::skip`. An empty input SHALL be zero records,
`missing_header` with a header, or one empty field with `empty_input::one_empty_field`.

#### Scenario: CSV C05 Split mark

- **GIVEN** `bom_policy::strip`
- **WHEN** `\xEF\xBB\xBFa` is written as 1 and 3 bytes, and as 2 and 2 bytes
- **THEN** both yield one record `a` and report the stripped mark

### Requirement: CSV C06 Records and headers

With `ragged_rows::reject` a record whose field count differs from the first record's SHALL be
`field_count_mismatch`. With a header, record 0 SHALL be the header, its names SHALL be kept by
the reader and two equal names SHALL be `duplicate_header` unless allowed.

#### Scenario: CSV C06 Ragged rows

- **WHEN** `a,b` CRLF `c` is read with the default dialect
- **THEN** the read fails with `field_count_mismatch`

### Requirement: CSV C07 Budgets

Every limit SHALL be a `std::uint64_t` checked before a byte is admitted, so that the error and
its offset do not depend on chunking; exceeding a limit SHALL be an error, never a truncation.

#### Scenario: CSV C07 Field budget

- **GIVEN** `max_field_bytes` of 2
- **WHEN** `abc` is read in any chunking
- **THEN** the read fails with `field_limit_exceeded` at offset 2

### Requirement: CSV C08 Pull cursor

The cursor SHALL be primed by its constructor, SHALL step the same recognizer, SHALL make
`done()` true with a sticky error on failure, SHALL skip a row or the table, SHALL present each
record as a root with `framing::rows`, and SHALL refuse a temporary owning input at compile
time.

#### Scenario: CSV C08 Skipping a row

- **GIVEN** a cursor on a `row_begin` event
- **WHEN** `skip` is called
- **THEN** the cursor stands on the event after the matching `row_end`

### Requirement: CSV C09 Borrowed views

`parse_view` SHALL index a whole table with one slot per record and per field, in a memory
resource or caller storage (`workspace_exhausted` when short), exposing for each field the raw
slice, the contiguous value when no doubled quote occurs, its chunks and a copy into caller
storage. Rows and fields SHALL stay valid when the document moves; a temporary document SHALL
NOT lend rows, records, a header or a root.

#### Scenario: CSV C09 Escaped value

- **GIVEN** the index of the quoted fixture
- **WHEN** the third field is read
- **THEN** its raw slice is `"c""d"`, it is not contiguous, its chunks are `c` and `"d`, and
  `value(scratch)` is `c"d`

### Requirement: CSV C10 Encoder

The encoder SHALL quote a value holding the delimiter, the quote, CR or LF, a record of one
empty field, a leading U+FEFF in the first field and an empty last field its dialect rejects;
it SHALL double quotes and write the selected line break after every record; it SHALL NOT trim,
type or rewrite a value. It SHALL refuse, writing nothing for the call, a field outside a record,
an empty record, a changed field count, repeated header names, invalid text, a second table and
output beyond its budgets, keeping the first failure until reset.

#### Scenario: CSV C10 Exact bytes

- **WHEN** the values `a`, `b,b` and `c"d` are written as one record
- **THEN** the output is `a,"b,b","c""d"` CRLF

#### Scenario: CSV C10 Misuse

- **WHEN** a field is written outside a record
- **THEN** the call fails with `invalid_state` and every later call reports it

### Requirement: CSV C11 Generic events

The Wire presentation SHALL be a sequence of rows of text: `begin_array` for the table and each
row, `text` for each field (fragments marked `partial`), `end_array` for each row and the table;
columns SHALL NOT be presented as keys. `wire_cursor` SHALL satisfy `wire::event_cursor`; the
Wire parser SHALL pause on `flow::stop` and skip on `flow::skip`.

#### Scenario: CSV C11 Generic algorithms

- **WHEN** `wire::drive` runs a key-printing visitor and a row-collecting visitor over the
  quoted fixture
- **THEN** neither sees a key and the rows are `a`, `b,b`, `c"d`

### Requirement: CSV C12 Lossless bridge

The event writer SHALL declare only arrays and complete text, so that `wire::forward` refuses
any other event and any fragment with `unsupported_value`, writing nothing; a third array level
or text outside a row SHALL be `unsupported_shape`. Forwarding a cursor's events SHALL
reproduce input the encoder writes with the same options.

#### Scenario: CSV C12 Lossy event

- **WHEN** an integer event is forwarded into a row
- **THEN** the result is `unsupported_value` and nothing is written

### Requirement: CSV C13 Typed table shapes

A flat described record, a sequence of flat records and a sequence of sequences of leaves SHALL
map to tables; any other shape (nested records, sequences or maps inside a row, binary members,
optional members, dynamic maps) SHALL be refused at compile time.

#### Scenario: CSV C13 The manifest

- **GIVEN** the shared manifest with a vector of `file_entry` and a map of tags
- **WHEN** it is passed to `codecs::encode`
- **THEN** the program does not compile, while its vector of `file_entry` serializes

### Requirement: CSV C14 Columns by name or by position

With a header, columns SHALL be the resolved member names in declaration order (CSV override,
then `wire::field_name`, then the identifier) and SHALL be matched by exact bytes in any order;
a column no member names SHALL be `unknown_field` unless ignored, two columns of one member
`duplicate_key`, a member without a column `missing_field`, checked at the header. Without a
header, field i SHALL map to member i.

#### Scenario: CSV C14 The shared record

- **GIVEN** `file_entry{name, size}` with `size` renamed `length`
- **WHEN** `file_entry{"demo", 42}` is serialized and parsed back
- **THEN** the text is `name,length` CRLF `demo,42` CRLF and the record is equal

#### Scenario: CSV C14 Missing column without records

- **WHEN** `name` CRLF is parsed into a vector of `file_entry`
- **THEN** the result is `missing_field`

### Requirement: CSV C15 Leaf conversions

Integers SHALL be an optional `-` and digits converted with Boost.Charconv, with
`integer_overflow` distinct from `type_mismatch`; floats SHALL be correctly rounded on input and
written in the shortest round-trip form, refusing a NaN payload; a bool SHALL convert only
through explicit spellings and SHALL otherwise be `unsupported_value`; an empty field SHALL be an
empty string.

#### Scenario: CSV C15 Overflow and mismatch

- **WHEN** `-1`, `18446744073709551616` and `+1` are read into a `std::uint64_t` member
- **THEN** the first two are `integer_overflow` and the third is `type_mismatch`

### Requirement: CSV C16 Direct input

`codecs::decode_into` SHALL parse a complete table into a destination without an index, records through
`wire::typed_reader`; a sequence destination SHALL receive each record at its line break and a
one-record destination SHALL report `record_count_mismatch` unless exactly one data record
is present. The incremental `parser_for<T>` SHALL accept the same chunks and publish a single
record only when the table is complete.

#### Scenario: CSV C16 Unique index

- **GIVEN** a Boost.MultiIndex destination with a unique index on `name`
- **WHEN** two records with the same name are parsed
- **THEN** the result is `sink_rejected`

### Requirement: CSV C17 Projection

`adapters::project` SHALL fill the same destinations from an index with the same header checks,
grammars and errors as `codecs::decode_into`, and SHALL project a single record node.

#### Scenario: CSV C17 Agreement

- **WHEN** the same text is read by `codecs::decode_into`, by `parse_view` and `project`, and by `codecs::decode<T>`
- **THEN** the three results and errors are equal

### Requirement: CSV C18 Serializer

`csv::serializer` SHALL be `wire::basic_serializer` over the CSV encoder: its output SHALL equal
`codecs::encode` for every buffer size, a zero capacity read SHALL be `insufficient_buffer` without
progress, a read before reset SHALL be `invalid_state`, and a failure SHALL persist until reset.

#### Scenario: CSV C18 Buffer sizes

- **WHEN** a table is read with buffers of 1, 2, 3, 7 and 4096 bytes
- **THEN** every concatenation equals `codecs::encode`

### Requirement: CSV C19 Codecs

The header `webcpp/data_formats/csv/codecs.hpp` SHALL specialize `codecs::value_codec`
for `csv::format` and every table source as text with an exact `encoded_size`.
The core headers SHALL NOT include Codecs.

#### Scenario: CSV C19 Short span

- **WHEN** a table is encoded into a span one character shorter than its size
- **THEN** the result is `output_too_small` and the span is unchanged past its end

### Requirement: CSV C20 Media type

`dialect_of_media_type` SHALL read the `header` (exactly `present` or `absent`) and `charset`
(`utf-8` or `us-ascii`, any case) parameters of `text/csv`, keep the base dialect's other
choices, and refuse other charsets with `unsupported_charset` and unknown or repeated parameters
with `invalid_media_type`.

#### Scenario: CSV C20 Header parameter

- **WHEN** `text/csv; charset=utf-8; header=present` is read
- **THEN** the dialect has a header

### Requirement: CSV C21 RFC 7111 fragments

`fragment::parse` SHALL accept `row=`, `col=` and `cell=` selections and refuse any other text
with `invalid_fragment`; `selects` SHALL count rows from one with the header, select nothing for
an out-of-range single position, a zero position or an inverse range, and clip ranges.

#### Scenario: CSV C21 Cell of the record fixture

- **WHEN** `cell=2,2` selects in the record fixture
- **THEN** only the field `42` is selected

### Requirement: CSV C22 Errors and exception modes

Native CSV failures SHALL use stable `webcpp.csv` codes whose messages are their names.
Readers SHALL locate failures by offset, record and field. Complete conversions SHALL
preserve Codecs preflight errors. Every operation SHALL work without exceptions.
Throwing overloads SHALL exist only when exceptions are enabled.

#### Scenario: CSV C22 Both modes

- **WHEN** the test suite is built with exceptions on and off
- **THEN** every registration passes in both modes
