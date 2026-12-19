## ADDED Requirements

### Requirement: B01 Four wire kinds

A reader SHALL distinguish integers, byte strings, lists and dictionaries without requiring an owning document. Array and object are the names used for container views. With `be` denoting `webcpp::bencode`, an indexed `be::views::value_view` SHALL report `is_integer()` exactly when `kind() == be::kind::integer`. A byte string containing digits SHALL retain its byte-string kind.

#### Scenario: B01 Four wire kinds

- **GIVEN** a list containing an integer, a byte string and an empty list
- **WHEN** the application inspects the elements
- **THEN** only the integer reports is_integer() as true

### Requirement: B02 Exact signed integers

The reader SHALL accept canonical signed decimal integers subject to explicit digit budgets. It SHALL reject negative zero, leading zeros, fractions and missing digits. On an integer node, `get_integer() const noexcept` SHALL return a borrowed `std::string_view` containing the original optional minus and every digit, excluding the `i` and `e` delimiters. The caller MUST establish the integer kind before calling this accessor. It SHALL take constant time and allocate nothing. The returned text SHALL remain usable after index destruction while the original input stays alive and unchanged.

#### Scenario: B02 Exact signed integers

- **GIVEN** the integer i18446744073709551616e
- **WHEN** a reader attempts conversion to uint64_t
- **THEN** conversion fails and the exact decimal spelling remains accessible

### Requirement: B03 Octet strings

Readers and writers SHALL preserve arbitrary octets including zero without applying a text encoding. The declared length counts payload bytes. When forwarding Wire text as a key or value, the writer SHALL preserve its octets as a byte string. A reader cannot recover the original text type.

#### Scenario: B03 Octet strings

- **GIVEN** a record contains an embedded zero
- **WHEN** a consumer encodes and decodes the record
- **THEN** all bytes and the original payload size are preserved

### Requirement: B04 Dictionary order

Strict view and typed consumers SHALL require strictly increasing keys in unsigned byte order. The structural event reader SHALL leave ordering to the handler.

#### Scenario: B04 Dictionary order

- **GIVEN** a dictionary repeats a key or decreases in byte order
- **WHEN** a caller requests strict navigation or length inspection
- **THEN** the operation rejects the dictionary

### Requirement: B05 Length inspection

Strict consumers SHALL reject redundant length digits. Explicit inspection SHALL preserve that spelling and flag it as noncanonical without relaxing integer or dictionary rules.

#### Scenario: B05 Length inspection

- **GIVEN** the input 03:abc
- **WHEN** the caller selects inspection
- **THEN** the view retains the input and marks the value noncanonical

### Requirement: B06 Frame boundaries

A complete parse SHALL require exactly one value. A partial write SHALL stop at its first complete frame and report bytes consumed in this call.

#### Scenario: B06 Frame boundaries

- **GIVEN** the input leX
- **WHEN** the typed parser reads one frame
- **THEN** two bytes are consumed and a complete parse would reject the suffix

### Requirement: B07 Partial input

The incremental reader SHALL account for the remaining length without scanning byte string payloads for delimiters. Empty nonfinal writes SHALL leave an incomplete string pending.

#### Scenario: B07 Partial input

- **GIVEN** a prefix containing one of three promised payload bytes
- **WHEN** empty nonfinal and final writes follow
- **THEN** only the final write reports an incomplete string

### Requirement: B08 Terminal failure

After failure subsequent writes SHALL report the stored error and consume no bytes until reset. An explicit fail(ec) SHALL replace the stored error.

#### Scenario: B08 Terminal failure

- **GIVEN** an explicit failure has been set
- **WHEN** the caller writes a valid frame before and after reset
- **THEN** the first write consumes nothing and the second completes

### Requirement: B09 Original intervals

Borrowed values SHALL expose exact bytes and half-open offsets into caller-owned input. Top-level selection SHALL work without a complete navigation index.

#### Scenario: B09 Original intervals

- **GIVEN** the input d4:infod4:name1:xee
- **WHEN** the caller selects info
- **THEN** the interval [7,18) contains d4:name1:xe

### Requirement: B10 Caller storage

The growable navigation index SHALL use the selected standard memory resource. The caller MUST keep its backing store and input alive. Fixed storage SHALL allow recoverable exhaustion.

`be::parse_view` SHALL expose the same overloads and stable byte range constraint as `be::views::parse_view`. The `std::size_t` member `parse_options::initial_index_capacity` SHALL default to zero for automatic sizing. For a growable strict or inspection index with an array or object root, a positive estimate SHALL request an initial reservation in records when the first slot is needed. The request SHALL be the minimum of the estimate, the input byte count, `limits.max_document_size`, `limits.max_tokens` and the vector's maximum size. The index SHALL grow past an underestimate subject to the existing limits and available memory. A scalar root SHALL request one record. Fixed indexes, `views::find_view` and event readers SHALL ignore the estimate.

#### Scenario: B10 Caller storage

- **GIVEN** a tracked resource and an immutable input
- **WHEN** the caller moves and destroys an indexed document
- **THEN** the payload is borrowed and all index allocations are returned to the resource

### Requirement: B11 Budgets

The consumer SHALL distinguish a configured structural limit from malformed input and check lengths before advancing past available bytes.

#### Scenario: B11 Budgets

- **GIVEN** a depth budget of one
- **WHEN** the consumer reads llee
- **THEN** it reports depth_limit_exceeded

### Requirement: B12 Read-only traversal

Array and object views SHALL support read-only forward traversal. Object keys SHALL be borrowed octets. Node handles require a live unmoved index.

#### Scenario: B12 Read-only traversal

- **GIVEN** two binary keys starting with 0x7f and 0x80
- **WHEN** the reader advances a copied iterator
- **THEN** the original iterator still observes the first key and the copy observes the second

### Requirement: B13 Canonical output

A repeatable record writer SHALL order described field names once at compile time. Incremental writes SHALL resume at the next byte. An encoder SHALL preserve its first failure until reset.

#### Scenario: B13 Canonical output

- **GIVEN** a record declares name before length
- **WHEN** the serializer drains one byte at a time
- **THEN** the output equals complete serialization with length before name

### Requirement: B14 Fixed output

The Codecs span operation SHALL check the required size before changing a short destination.

#### Scenario: B14 Fixed output

- **GIVEN** a destination that is too small
- **WHEN** the caller requests a complete encode
- **THEN** the call fails and leaves the destination unchanged

### Requirement: B15 Application ownership

The typed event and view adapters SHALL agree on accepted records. Failed insertion into a unique application index SHALL be observable. Direct targets may retain a committed prefix.

#### Scenario: B15 Application ownership

- **GIVEN** a described file record
- **WHEN** the application projects an indexed value and parses the same bytes directly
- **THEN** both routes deliver the same application fields

### Requirement: B16 Conversion errors

The concept `be::integer_target<T>` SHALL accept cv-unqualified integral types except `bool`, `char`, `wchar_t`, `char8_t`, `char16_t` and `char32_t`. Signed and unsigned byte-sized integers SHALL be supported.

For such a destination, `be::views::value_view::try_to_number<T>() const noexcept` SHALL return `boost::system::result<T>` with the exact value, `be::errc::type_mismatch` for a non-integer node or `be::errc::integer_overflow` for a minus sign on an unsigned destination or an out-of-range magnitude. Checked conversion SHALL use no dynamic allocation, preserve the input on failure and work with exceptions disabled. Only when `WEBCPP_BENCODE_NO_EXCEPTIONS` is absent, `to_number<T>() const` SHALL return the same successful value or throw `boost::system::system_error` carrying the same error code.

#### Scenario: B16 Conversion errors

- **GIVEN** the integer i-42e and the string 3:-42
- **WHEN** both are converted to unsigned integers
- **THEN** the first reports integer_overflow and the second reports type_mismatch

### Requirement: B17 Optional Codecs integration

The optional value_codec specialization SHALL deliver the same canonical bytes as the native serializer. Decoding SHALL reject suffixes and keep partial results private.

#### Scenario: B17 Optional Codecs integration

- **GIVEN** a record with a large binary field
- **WHEN** the user invokes both complete writers
- **THEN** the byte sequences are identical

### Requirement: B18 Evidence identity

A qualification report MUST identify its source, target and exception mode. Missing or incomplete lanes SHALL remain unverified.

#### Scenario: B18 Evidence identity

- **GIVEN** a known target with a required result missing
- **WHEN** the matrix is summarized
- **THEN** the lane stays unverified

### Requirement: B19 Nested application records

The first version SHALL map a finite composition of described records, sequences, unique maps, supported integral values up to 64 bits and owning byte strings without an intermediate document. Described records SHALL require exactly their effective wire fields at every level. A nested element SHALL reach its parent collection only after successful completion. A conversion error SHALL keep an unfinished root record private. Direct parsing, incremental parsing, projection and optional Codecs SHALL use the same field mapping.

#### Scenario: B19 Nested application records

- **GIVEN** a described record containing a nested record with a sequence of files
- **WHEN** the consumer decodes the canonical bytes directly, in fragments and from an indexed view
- **THEN** the three results agree and both complete writers reproduce the original bytes

### Requirement: B20 Field names

The variable template `be::adapters::field_name<Member>` SHALL select the described name by default and allow a compile-time binary wire name for an individual data member. Ordering SHALL use the effective wire names. A collision in any described record SHALL exclude that schema from automatic conversion at compile time. A renamed member SHALL accept only its selected key.

#### Scenario: B20 Field names

- **GIVEN** a member named piece_length mapped to the key piece length
- **WHEN** the application reads and writes its containing record
- **THEN** the adapter requires the spaced key and emits it in canonical position

### Requirement: B21 Dynamic maps

The adapters SHALL map unique-key associative containers with owning std::string keys to dictionaries with binary keys. Input SHALL reject duplicate and descending wire keys independently of container iteration order. Distinct keys that collide under the destination comparator SHALL report sink_error. The writer SHALL emit keys in ascending unsigned byte order without modifying the source.

#### Scenario: B21 Dynamic maps

- **GIVEN** a map with empty, embedded-zero and high-octet keys
- **WHEN** the application serializes it and reads it back
- **THEN** the dictionary has strictly increasing byte keys and the decoded map preserves all key and value bytes
