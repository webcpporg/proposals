## Context

RFC 4180 (informational) documents the CSV grammar and registers `text/csv`; RFC 7111 adds
fragment identifiers and the current registration makes UTF-8 the default charset. The grammar
knows only CRLF, the comma and the double quote, and its `TEXTDATA` is printable ASCII; the
prose leaves the header, field counts and spaces to "should". jsoncons v1.10.0 (studied, never
linked) accepts LF, CR and CRLF mixed, skips blank lines, trims on request, infers types from
unquoted text, drops an unterminated quote's content and recovers from a quote inside an
unquoted field by discarding the prefix. The Wire core supplies the shared schema, typed input,
projection, output traversal, pull serializer and bridge; the Bencode reference is the model of
a complete library. The checklist of this genesis (decisions D1 to D25, fixtures F1, F2 and
X-01 to X-37) was written for it before any code.

## Goals and non-goals

Goals: every RFC choice explicit and strict by default; one recognizer for every reader; exact
raw slices and unescaped values without copies; an encoder whose output every reader with the
same dialect accepts; typed tables through Wire with closed records; bounded resources;
identical behaviour for every chunking. Non-goals: type inference, trimming, comment lines,
backslash escapes, sniffing dialects or headers, transcoding charsets, a DOM of owned strings.

## Decisions

### D1. Every choice is a dialect field, strict by default

`csv::dialect` holds the delimiter, the quote, line breaks, the final line break, the header,
the byte order mark, blank lines, empty input, the trailing delimiter, ragged rows, repeated
header names and text validation. The defaults read the RFC grammar exactly with UTF-8 text:
CRLF only, header absent, byte order mark rejected, a blank line as one empty field, an empty
input as zero records, `a,` as two fields, ragged rows and repeated names refused, controls
refused. `validate` checks a dialect at compile time. Rejected: a liberal default with a strict
mode (the robustness principle the registration quotes conflicts with WebCPP's strict
acceptance); sniffing a delimiter or a header.

### D2. Delimiter and quote are ASCII punctuation, escapes are doubled quotes

The delimiter is TAB or ASCII punctuation, the quote ASCII punctuation other than `+`, `-` and
`.`, and they differ, so neither can occur inside a UTF-8 sequence and the grammar runs on
bytes. No number text holds the quote, so a number is never escaped and every typed reader, the
index included, converts the same contiguous bytes. Rejected: a free byte (a delimiter equal to
LF or to a letter); backslash escapes (no registered dialect has them); a quote that numbers
use, with an unescaping conversion in the views (a correctly rounded float can need an
arbitrarily long text, so the views would need an unbounded buffer).

### D3. One resumable recognizer

`detail::machine` returns after at most one event, carries only its state, up to two byte order
mark bytes and an unfinished UTF-8 sequence, and checks every budget byte by byte, so every
chunking gives the same events up to piece boundaries and the same failure at the same offset.
The push parser, the cursor, the index builder, the Wire parser and the typed parser step it.
Rejected: a second parser for the cursor or the views (two grammars drift).

### D4. Pieces end at doubled quotes

A field arrives as nonempty pieces of its unescaped value; a doubled quote ends a piece and the
next piece starts with the second quote, which lies in the current chunk, so no piece needs a
byte the caller may have released. Rejected: copying every field (a hidden buffer per field);
delivering the first quote of a pair (it may lie in an expired chunk).

### D5. Views borrow the input and the index storage

`parse_view` builds one slot per record and per field in vectors of a memory resource or in
caller storage. Rows and fields refer to the storage, not to the document, so moving the
document keeps them valid; move assignment destroys and rebuilds, so no slot is copied even
across memory resources. A field view exposes the raw slice, the content, the contiguous value,
chunks and a scratch-buffer value; a temporary owning input and an rvalue document are refused
at compile time. Rejected: owning strings in the index; a document that cannot move.

### D6. The encoder quotes exactly when needed and validates every call

It quotes the delimiter, the quote, CR and LF, a record of one empty field, a leading U+FEFF in
the first field and an empty last field its dialect rejects; `quoting::all` and `quote_padded`
are explicit. It refuses a field outside a record, an empty record, a changed field count,
repeated header names, invalid text, a second table, an empty table its dialect reads as a
record and output beyond the budgets, keeping the first failure. Rejected: repairing calls;
quoting by default (larger output, no reader needs it); a "never quote" mode (it cannot write
every value).

### D7. Generic events: rows of text, never keys

A table is `begin_array` of rows, each row `begin_array` of text fields; counts are not
announced. Fragments are `partial` text. The Wire cursor unescapes each field into one complete
text event, borrowing the input when contiguous. Rejected: presenting a header row as keys (a
header is data, it can repeat names and be absent).

### D8. Lossless forwarding only

The event writer declares arrays and text only, so `wire::forward` refuses numbers, booleans,
nulls, bytes, maps and fragments with `unsupported_value` and writes nothing. Forwarding a
cursor's events reproduces canonical input byte for byte. Rejected: writing a number as its
decimal text (it would read back as text).

### D9. Typed tables: three shapes

A flat described record is a one-record table, a sequence of flat records a table, and a
sequence of sequences of leaves a table of positional rows. With a header (the default of the
typed operations) columns are the resolved member names in declaration order and are matched
by exact bytes in any order, with unknown, duplicate and missing columns checked once at the
header; without a header (explicit) field i is member i. Nested records, sequences and maps
inside a row, binary members, optional members and dynamic maps are compile-time exclusions.
Rejected: flattening nested records into dotted columns (a naming convention the format does
not have); mapping a dynamic map to a header (keys would depend on data).

### D10. Leaves convert only on request

`std::string` is UTF-8 text; integers up to 64 bits use an optional `-` and digits with
Boost.Charconv (leading zeros allowed, no `+`, no space, no locale; overflow distinct from a
mismatch); floats use Boost.Charconv's general format, correctly rounded, written in the
shortest round-trip form, with `inf` and `nan` spelled exactly; a NaN with a payload is refused;
a bool needs two explicit spellings and is otherwise `unsupported_value`. An empty field is an
empty string. Rejected: locale streams; inferring a type from the text; `true`/`false` by
default.

### D11. parse_into through the shared typed reader

The typed handler turns native events into the generic events of a record (keys from the
header or the declaration order) and offers them to `wire::typed_reader`, converting non-text
leaves from their complete text. A one-record destination is staged and assigned only when the
table holds exactly one data record. Row tables are filled with the shared destination rules
directly (see Risks). Rejected: building an index first (twice the memory); a CSV-only record
matcher (it would drift from Wire's closed-record rules).

### D12. The serializer is the shared pull serializer

`csv::serializer` wraps `wire::basic_serializer` over the CSV encoder, restricted to the table
shapes; the planning step binds the record type's column names because the header precedes the
first value. `serialize` drains it; `adapters::write` writes through a caller's encoder.
Rejected: buffering the first record to learn its keys (hidden storage).

### D13. Errors are one stable category

`webcpp.csv` codes name the grammar rule, the budget, the misuse or the conversion; shared Wire
conditions map to them through the binding. Readers report a located diagnostic: offset, record
and field. Rejected: exceptions as the only channel; Wire codes for conditions CSV names.

### D14. The media type and RFC 7111 are helpers

`dialect_of_media_type` reads `header` (exactly `present` or `absent`) and `charset` (UTF-8 or
US-ASCII, else `unsupported_charset`), refusing unknown parameters. `fragment` parses `row=`,
`col=` and `cell=` and selects fields with the RFC's rules (header is row one, single
out-of-range positions and inverse ranges select nothing, ranges are clipped, numbers
saturate). Rejected: transcoding; resolving fragments inside the parser.

### D15. Codecs is optional

`webcpp/csv/codecs.hpp` and the `/webcpp/csv//codecs` target specialize
`codecs::value_codec<csv::format, T>`: a counting pass sizes, the structural writer writes into
the prepared span, `parse_into` decodes. The core includes no Codecs header.

## Risks and trade-offs

- Clang 18.1.3 at `-O0` on aarch64 crashes compiling `wire::typed_reader` for a sequence of
  sequences (a `[[no_unique_address]] std::monostate` in Wire's leaf state). Row tables bypass
  the typed reader; the gap and a proposed fix are recorded for Wire.
- The serializer relies on Wire's planning step for the header; a future Wire writer hook
  that announces record keys would remove that coupling.
- Strict defaults refuse much real-world CSV (LF line breaks, byte order marks); each has an
  explicit dialect choice, and the guide names them.
- Leading zeros in integers are accepted, so `007` and `7` read the same; the writer never
  writes them.

## Migration

None: a new library.

## Open Questions

- O1. Should LF line breaks be accepted by default, given how much Unix-produced CSV uses them
  (spec-csv D3)? The genesis keeps CRLF and an explicit `crlf_or_lf`.
- O2. Should the default dialect reject or strip a UTF-8 byte order mark (D5)? The genesis
  rejects.
- O3. Is TAB-separated text in scope as a named dialect, with its own media type?
- O4. Should integers refuse leading zeros and `-0` for strict round trips?
- O5. How should an empty field map to `std::optional<T>` if optional members are admitted?
- O6. Should a header name that is empty be its own error (`empty_header_name`) rather than an
  unknown column?
- O7. Should RFC 7111 selections also produce sub-tables (re-encoded) rather than only a
  per-field predicate?
- O8. Default numeric budgets (64 MiB input, 16 MiB records and fields, 4,096 fields, 4 Mi
  records, 64 KiB of header names).
