## ADDED Requirements

### Requirement: C01 Explicit, strict dialect

Every choice RFC 4180 leaves open SHALL be a field of `csv::dialect`: delimiter, quote, line
breaks, final line break, header, byte order mark, blank lines, empty input, trailing
delimiter, ragged rows, repeated header names and text validation. The default dialect SHALL
read the RFC 4180 grammar with UTF-8 text and SHALL NOT sniff a delimiter or a header. The
quote SHALL NOT be `+`, `-` or `.`, which number texts use. An invalid dialect SHALL be
`invalid_dialect`.

#### Scenario: C01 Default dialect

- **GIVEN** the default dialect
- **WHEN** `a\nb` is read
- **THEN** the read fails with `bare_lf` at offset 1, and with `line_breaks::crlf_or_lf` it
  yields two records

#### Scenario: C01 Inconsistent dialect

- **GIVEN** a dialect whose delimiter equals its quote
- **WHEN** it is validated or used
- **THEN** the result is `invalid_dialect`

#### Scenario: C01 Quote of number texts

- **GIVEN** a dialect whose quote is `-`, `+` or `.`
- **WHEN** it is validated or used
- **THEN** the result is `invalid_dialect`

### Requirement: C02 RFC 4180 grammar

A reader SHALL accept exactly the RFC 4180 grammar under the selected dialect: a quoted field
holds the delimiter, CR, LF and doubled quotes as data; a quote inside an unquoted field is
`quote_in_unquoted_field`; a closing quote followed by anything other than the delimiter, a
line break or the end is `unexpected_after_quote`; the end inside quotes is
`unterminated_quote` at the opening quote; a final line break never creates a record.

#### Scenario: C02 The quoted fixture

- **GIVEN** the input `a,"b,b","c""d"` CRLF
- **WHEN** any reader reads it
- **THEN** it yields one record with values `a`, `b,b` and `c"d` and raw slices `a`, `"b,b"`
  and `"c""d"`

#### Scenario: C02 Malformed quotes

- **WHEN** `"a" ` and `a"b` and `"a` are read
- **THEN** they fail with `unexpected_after_quote` at 3, `quote_in_unquoted_field` at 1 and
  `unterminated_quote` at 0

### Requirement: C03 Same result for every chunking

The push parser SHALL give the same events, up to piece boundaries, and the same failure at the
same position, for every partition of the input into chunks, empty chunks included; pieces
SHALL concatenate to the values.

#### Scenario: C03 Every split of the fixtures

- **GIVEN** the quoted fixture and the record fixture `name,length` CRLF `demo,42` CRLF
- **WHEN** they are written in every partition of the quoted fixture and every single and double
  split of the record fixture, including between CR and LF and between doubled quotes
- **THEN** the values, raw coordinates and outcomes equal those of one write

### Requirement: C04 Text validation

Under `text_validation::utf8` a field SHALL hold strict UTF-8 (no overlong form, surrogate or
value above U+10FFFF) and no control character other than CR and LF inside quotes; a UTF-8
sequence MAY straddle chunks. `utf8_controls` SHALL admit the controls; `none` SHALL check
nothing.

#### Scenario: C04 Invalid and split sequences

- **WHEN** `\xC3,` is read, and `\xE2\x82\xAC` is written after one and after two bytes
- **THEN** the first fails with `invalid_utf8` and the second yields the field `€`

### Requirement: C05 Byte order mark, blank lines and empty input

A UTF-8 byte order mark at offset 0 SHALL be `unexpected_bom` by default, text with
`bom_policy::accept` and removed with `strip`, also when split across chunks. A blank line SHALL
be one empty field, or skipped with `blank_lines::skip`. An empty input SHALL be zero records,
`missing_header` with a header, or one empty field with `empty_input::one_empty_field`.

#### Scenario: C05 Split mark

- **GIVEN** `bom_policy::strip`
- **WHEN** `\xEF\xBB\xBFa` is written as 1 and 3 bytes, and as 2 and 2 bytes
- **THEN** both yield one record `a` and report the stripped mark

### Requirement: C06 Records and headers

With `ragged_rows::reject` a record whose field count differs from the first record's SHALL be
`field_count_mismatch`. With a header, record 0 SHALL be the header, its names SHALL be kept by
the reader and two equal names SHALL be `duplicate_header` unless allowed.

#### Scenario: C06 Ragged rows

- **WHEN** `a,b` CRLF `c` is read with the default dialect
- **THEN** the read fails with `field_count_mismatch`

### Requirement: C07 Budgets

Every limit SHALL be a `std::uint64_t` checked before a byte is admitted, so that the error and
its offset do not depend on chunking; exceeding a limit SHALL be an error, never a truncation.

#### Scenario: C07 Field budget

- **GIVEN** `max_field_bytes` of 2
- **WHEN** `abc` is read in any chunking
- **THEN** the read fails with `field_limit_exceeded` at offset 2

### Requirement: C08 Pull cursor

The cursor SHALL be primed by its constructor, SHALL step the same recognizer, SHALL make
`done()` true with a sticky error on failure, SHALL skip a row or the table, SHALL present each
record as a root with `framing::rows`, and SHALL refuse a temporary owning input at compile
time.

#### Scenario: C08 Skipping a row

- **GIVEN** a cursor on a `row_begin` event
- **WHEN** `skip` is called
- **THEN** the cursor stands on the event after the matching `row_end`

### Requirement: C09 Borrowed views

`parse_view` SHALL index a whole table with one slot per record and per field, in a memory
resource or caller storage (`workspace_exhausted` when short), exposing for each field the raw
slice, the contiguous value when no doubled quote occurs, its chunks and a copy into caller
storage. Rows and fields SHALL stay valid when the document moves; a temporary document SHALL
NOT lend rows, records, a header or a root.

#### Scenario: C09 Escaped value

- **GIVEN** the index of the quoted fixture
- **WHEN** the third field is read
- **THEN** its raw slice is `"c""d"`, it is not contiguous, its chunks are `c` and `"d`, and
  `value(scratch)` is `c"d`

### Requirement: C10 Encoder

The encoder SHALL quote a value holding the delimiter, the quote, CR or LF, a record of one
empty field, a leading U+FEFF in the first field and an empty last field its dialect rejects;
it SHALL double quotes and write the selected line break after every record; it SHALL NOT trim,
type or rewrite a value. It SHALL refuse, writing nothing for the call, a field outside a record,
an empty record, a changed field count, repeated header names, invalid text, a second table and
output beyond its budgets, keeping the first failure until reset.

#### Scenario: C10 Exact bytes

- **WHEN** the values `a`, `b,b` and `c"d` are written as one record
- **THEN** the output is `a,"b,b","c""d"` CRLF

#### Scenario: C10 Misuse

- **WHEN** a field is written outside a record
- **THEN** the call fails with `invalid_state` and every later call reports it

### Requirement: C11 Generic events

The Wire presentation SHALL be a sequence of rows of text: `begin_array` for the table and each
row, `text` for each field (fragments marked `partial`), `end_array` for each row and the table;
columns SHALL NOT be presented as keys. `wire_cursor` SHALL satisfy `wire::event_cursor`; the
Wire parser SHALL pause on `flow::stop` and skip on `flow::skip`.

#### Scenario: C11 Generic algorithms

- **WHEN** `wire::drive` runs a key-printing visitor and a row-collecting visitor over the
  quoted fixture
- **THEN** neither sees a key and the rows are `a`, `b,b`, `c"d`

### Requirement: C12 Lossless bridge

The event writer SHALL declare only arrays and complete text, so that `wire::forward` refuses
any other event and any fragment with `unsupported_value`, writing nothing; a third array level
or text outside a row SHALL be `unsupported_shape`. Forwarding a cursor's events SHALL
reproduce input the encoder writes with the same options.

#### Scenario: C12 Lossy event

- **WHEN** an integer event is forwarded into a row
- **THEN** the result is `unsupported_value` and nothing is written

### Requirement: C13 Typed table shapes

A flat described record, a sequence of flat records and a sequence of sequences of leaves SHALL
map to tables; any other shape (nested records, sequences or maps inside a row, binary members,
optional members, dynamic maps) SHALL be refused at compile time.

#### Scenario: C13 The manifest

- **GIVEN** the shared manifest with a vector of `file_entry` and a map of tags
- **WHEN** it is passed to `serialize`
- **THEN** the program does not compile, while its vector of `file_entry` serializes

### Requirement: C14 Columns by name or by position

With a header, columns SHALL be the resolved member names in declaration order (CSV override,
then `wire::field_name`, then the identifier) and SHALL be matched by exact bytes in any order;
a column no member names SHALL be `unknown_field` unless ignored, two columns of one member
`duplicate_key`, a member without a column `missing_field`, checked at the header. Without a
header, field i SHALL map to member i.

#### Scenario: C14 The shared record

- **GIVEN** `file_entry{name, size}` with `size` renamed `length`
- **WHEN** `file_entry{"demo", 42}` is serialized and parsed back
- **THEN** the text is `name,length` CRLF `demo,42` CRLF and the record is equal

#### Scenario: C14 Missing column without records

- **WHEN** `name` CRLF is parsed into a vector of `file_entry`
- **THEN** the result is `missing_field`

### Requirement: C15 Leaf conversions

Integers SHALL be an optional `-` and digits converted with Boost.Charconv, with
`integer_overflow` distinct from `type_mismatch`; floats SHALL be correctly rounded on input and
written in the shortest round-trip form, refusing a NaN payload; a bool SHALL convert only
through explicit spellings and SHALL otherwise be `unsupported_value`; an empty field SHALL be an
empty string.

#### Scenario: C15 Overflow and mismatch

- **WHEN** `-1`, `18446744073709551616` and `+1` are read into a `std::uint64_t` member
- **THEN** the first two are `integer_overflow` and the third is `type_mismatch`

### Requirement: C16 parse_into

`parse_into` SHALL parse a complete table into a destination without an index, records through
`wire::typed_reader`; a sequence destination SHALL receive each record at its line break and a
one-record destination SHALL be assigned only when the table holds exactly one data record,
otherwise `record_count_mismatch`. `parser_for<T>` SHALL do the same from chunks.

#### Scenario: C16 Unique index

- **GIVEN** a Boost.MultiIndex destination with a unique index on `name`
- **WHEN** two records with the same name are parsed
- **THEN** the result is `sink_rejected`

### Requirement: C17 Projection

`adapters::project` SHALL fill the same destinations from an index with the same header checks,
grammars and errors as `parse_into`, and SHALL project a single record node.

#### Scenario: C17 Agreement

- **WHEN** the same text is read by `parse_into`, by `parse_view` and `project`, and by Codecs
- **THEN** the three results and errors are equal

### Requirement: C18 Serializer

`csv::serializer` SHALL be `wire::basic_serializer` over the CSV encoder: its output SHALL equal
`serialize` for every buffer size, a zero capacity read SHALL be `insufficient_buffer` without
progress, a read before reset SHALL be `invalid_state`, and a failure SHALL persist until reset.

#### Scenario: C18 Buffer sizes

- **WHEN** a table is read with buffers of 1, 2, 3, 7 and 4096 bytes
- **THEN** every concatenation equals `serialize`

### Requirement: C19 Codecs

`webcpp/csv/codecs.hpp` SHALL specialize `codecs::value_codec` for `csv::format` and every table
source, as text, with an exact `encoded_size`; the core headers SHALL NOT include Codecs.

#### Scenario: C19 Short span

- **WHEN** a table is encoded into a span one character shorter than its size
- **THEN** the result is `output_too_small` and the span is unchanged past its end

### Requirement: C20 Media type

`dialect_of_media_type` SHALL read the `header` (exactly `present` or `absent`) and `charset`
(`utf-8` or `us-ascii`, any case) parameters of `text/csv`, keep the base dialect's other
choices, and refuse other charsets with `unsupported_charset` and unknown or repeated parameters
with `invalid_media_type`.

#### Scenario: C20 Header parameter

- **WHEN** `text/csv; charset=utf-8; header=present` is read
- **THEN** the dialect has a header

### Requirement: C21 RFC 7111 fragments

`fragment::parse` SHALL accept `row=`, `col=` and `cell=` selections and refuse any other text
with `invalid_fragment`; `selects` SHALL count rows from one with the header, select nothing for
an out-of-range single position, a zero position or an inverse range, and clip ranges.

#### Scenario: C21 Cell of the record fixture

- **WHEN** `cell=2,2` selects in the record fixture
- **THEN** only the field `42` is selected

### Requirement: C22 Errors and exception modes

Every failure SHALL be a stable `webcpp.csv` code whose message is its name; readers SHALL locate
failures by offset, record and field. Every operation SHALL work without exceptions, and the
throwing overloads SHALL exist only when exceptions are enabled.

#### Scenario: C22 Both modes

- **WHEN** the test suite is built with exceptions on and off
- **THEN** every registration passes in both modes
