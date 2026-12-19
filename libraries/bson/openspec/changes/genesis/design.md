## Context

BSON 1.1 (bsonspec.org) is a little-endian, length-prefixed document format. A value is always a
document; every document, string, binary and code with scope declares its length before its
content; element names are zero-terminated; field order is meaningful and names may repeat. The
MongoDB BSON corpus (mongodb/specifications, commit 49d9ac2) is the shared conformance oracle; it
is licensed CC BY-NC-SA 3.0 US and, by the owner's decision of 2026-12-19, committed in this
library's tests (D12). jsoncons 1.10 reads BSON with lengths checked only when a
document ends, accepts trailing bytes, and cannot read min key, max key, DBPointer or code with
scope (source reading). WebCPP Wire supplies the format-independent schema, events, cursors,
typed reader, projection, pull serializer and bridge; Bencode is the model of a complete format
library on it.

## Goals and non-goals

Goals: accept exactly BSON 1.1 and reject everything else with a stable error and offset; one
recognizer for every reader; any input fragmentation; no recursion over nesting and no
allocation from a declared length; exact preservation of every value; canonical, validating
output; the shared Wire mapping with exact bytes; separate format rules from MongoDB policies.
Non-goals: Extended JSON, decimal128 text conversion, ObjectId generation, a value tree, MongoDB
wire protocol framing.

## Decisions

### D1. One resumable recognizer

`detail::machine` examines input from its saved state and returns after at most one native event,
the bytes it consumed, a need for more input, or an error with its offset. Fixed-width fields
split across fragments are gathered in a 16-byte scratch; keys, strings, binary data and regex
strings are delivered as fragments. The parser, the cursor and the view index step it. Rejected:
a recursive descent reader for complete buffers next to a streaming one (two grammars drift).

### D2. Bounds before content

Every length is checked against its bound before anything inside it is read: the root against
the input once the input is final, a child against its parent's terminator, a value against the
end of its document, a code with scope's string and scope against its total. Rejected: checking
lengths when a document ends (jsoncons), which delivers content of malformed documents first.

### D3. Explicit stack with a memory resource

Nesting is a stack of 16 inline frames, then the caller's `std::pmr::memory_resource`, bounded by
`limits::max_depth` (default 128; a code with scope and its scope count as two). Rejected: native
recursion (a 16 MiB document can nest about 2.4 million levels).

### D4. Strict defaults with documented policies

Array keys must be "0", "1", ... (`array_key_policy::accept` reads corpus "degenerate" arrays);
regex options are preserved in any order (`regex_option_policy::sorted` requires ascending
order); names and regex strings are strict UTF-8; unknown type bytes are errors. Rejected:
silently renumbering arrays; sorting options on input; skipping unknown types (their size is
unknowable).

### D5. Every type preserved

Deprecated types (undefined, DBPointer, symbol, code with scope) are read, preserved and written.
Decimal128 and double keep their bits; binary subtype 0x02 is its inner payload; subtypes 0x0A to
0x7F are opaque. Rejected: converting deprecated types (corpus "converted" forms are a driver
choice); decimal128 text conversion without a complete, corpus-tested implementation.

### D6. Views as an index of records

`parse_view` stores one 24-byte record per value with 32-bit offsets (a document never exceeds
2^31 - 1 bytes) and a skip index, in a PMR vector or caller storage. `document_view` is move-only,
`root() &&` is deleted and temporary owning inputs are refused. Rejected: lazy views that
validate on access (errors would surface during application logic).

A caller with too few fixed slots needs more records. A refusing allocator
requires a different remedy, so `allocation_failure` is distinct from
`workspace_exhausted`. Checked MSVC iterators allocate a proxy inside a
`noexcept` constructor or move. The growable path checks one proxy block
before each such operation. A surrounding handler alone cannot intercept
a refusal inside that operation. The check does not reserve the next block.

### D7. A seekable push encoder

`encoder<Sink>` requires `wire::seekable_sink`: lengths and key type bytes are patched, so names
are never copied and no staging buffer exists. A forward-only sink is a compile-time error.
Misuse is refused without repair and the first failure is sticky. Rejected: staging the whole
document (jsoncons); accepting forward-only sinks with hidden buffering.

### D8. A pull serializer with a checked sizing plan

The serializer is `wire::basic_serializer` over a forward-only `pull_encoder`. Its `plan` runs the
output traversal once in planning mode, validating every operation and recording every document
and array length in pre-order (16 inline, then the caller's resource); the writing pass consumes
them and checks each when its container closes, so a source changed between passes fails with
`invalid_state`. Sources are stable, repeatable values. `serialize_options::planned_size` reports
the exact size once the plan has run, so `serialize` allocates once and a caller can announce a
length before the bytes. Rejected: computing each length when its container opens (quadratic in
depth); buffering the whole document; growing the result while reading (measured seven times
slower for a 256 KiB document).

### D9. Wire mapping

Records are documents in declaration order; `std::string` is a UTF-8 string; `std::vector<std::byte>`
is binary subtype 0x00; signed integers up to 32 bits are int32, 64-bit ones int64; unsigned
integers up to 32 bits are int64, `std::uint64_t` is int64 with `unsupported_value` above the int64
maximum; reading int32 or int64 into any integer type is exact and range checked; `double` is
double; `object_id`, `decimal128`, `timestamp` and `utc_datetime` map to their types; maps need
`std::string` keys; `float` is excluded at compile time; roots are documents. Rejected: writing
small unsigned values as int32 (a type that depends on the value); mapping `float` to double
(the width would not round trip).

### D10. Typed parsing through the parser

`parse_into` drives `wire::typed_reader` from the parser's named callbacks, with no index. When
the destination refuses a value, the rest of the input is validated without delivery so that
malformed input is always reported as malformed. The handler's nesting count, hidden scope count
and reader belong to one root; `basic_parser::reset()` calls an optional `on_reset() noexcept`
of its handler, which clears them, so a `parser_for<T>` is reusable after a success, a refusal, a
malformation or `fail()`. Rejected: indexing first (extra pass and memory); reporting whichever
error comes first (the error would depend on the destination); a separate root-begin callback
(the handler would keep stale state, and report a stale `done()`, until the next root's first
event).

### D11. The bridge keeps BSON integer types

The event writer declares exactly what BSON represents. `wire_cursor` puts the type byte of an
int32 or int64 (0x10 or 0x12) in the integer event's `subtype`, and since Wire commit 5d8dcf8
`wire::forward` passes `subtype` to a writer that declares `integer(negative, argument, subtype)`.
The event writer declares that overload: subtype 0x10 writes int32 (a value outside int32 is
refused), 0x12 writes int64, and any other subtype, as from another format, takes the smallest of
int32 and int64 that holds the value. So forwarding BSON to BSON through plain `wire::forward`,
`adapters::forward` or either `encoder_visitor` keeps int32 and int64 apart and copies canonical
input exactly (test `bridge`). `adapters::forward` is `wire::forward` with the refusals Wire
reports in its own category reported as `bson::errc::unsupported_value`. Native events carry no
format identity, so a native event is accepted only when its code is a BSON type byte and its data
a valid encoding of that type. Rejected: refusing all integers through `wire::forward` (no
cross-format bridging); writing every integer as int64 (int32 input would not copy exactly); a
BSON-specific integer path in `adapters::forward` beside Wire's (two copies of one rule, needed
only while `wire::forward` did not pass the subtype).

### D12. The MongoDB corpus is committed as an external oracle

Licence: the corpus is licensed Creative Commons Attribution-NonCommercial-ShareAlike 3.0 United
States (CC BY-NC-SA 3.0 US), unlike the library's BSL-1.0. The owner decided on 2026-12-19 that it
may be committed in the bson library's tests. The 31 JSON files of `source/bson-corpus/tests` of
https://github.com/mongodb/specifications at commit 49d9ac24315a5d4b3d0ab367bdc42b4374dd5e6d are
in `test/external/bson-corpus`, byte for byte, beside that repository's `LICENSE.md` and a
`README.md` recording the URL, the commit, the licence, the files with their case counts, the
adaptation (none) and the decision; `.gitattributes` marks them `-text`. `test/corpus.cpp` reads
that directory by default on every target (Wasmtime is given it with `webcpp.data`, Node reads the
host's files); a first argument or `WEBCPP_BSON_CORPUS` names another directory. Its 731 valid
cases and 75 decode errors run through the parser, the cursor and the views; its 180 parse errors
test Extended JSON and decimal128 text, which the library does not parse, and are counted without
running. The library's own fixtures stay written from the specification, so every rule is tested
without the corpus and no BSL-1.0 file holds corpus bytes. Rejected: an optional oracle read from a
developer's checkout (the earlier choice: skipped on every lane without one); generating C++
fixtures from the corpus (a derived work under its licence inside BSL-1.0 sources, and a generator
to maintain); deriving fixtures from its byte strings.

### D13. Format rules apart from policies

`limits` defaults admit everything the format can express except depth; MongoDB's 16 MiB is
`mongodb_max_document_size`, an opt-in value. Rejected: baking server limits into the format.

## Risks / Trade-offs

- [The pull serializer traverses the source twice] -> sources must be stable; a change is
  detected at the next container close, never written as a wrong length.
- [The length table grows with the number of containers] -> 4 bytes each, first 16 inline, from a
  caller resource, bounded by `max_document_size / 5`.
- [Typed parsing in fragments cannot look ahead] -> `parser_for` stops at the first refusal;
  `parse_into` on complete input reports malformations first.
- [A foreign integer event whose `subtype` happens to be 0x10 or 0x12 is written as that BSON
  type] -> a value outside int32 under 0x10 is refused, never truncated; events carry no format
  identity (O2).
- [The corpus's licence (non-commercial, share-alike) differs from the library's] -> it stays in
  `test/external/bson-corpus` with its licence and record, no header includes or installs it, and
  no BSL-1.0 file is derived from it; a distribution that leaves the directory out makes the test
  `corpus` fail visibly, never pass silently.

## Migration Plan

New library; nothing migrates. The Wire binding follows the shared Wire contracts and the Bencode
precedent for operation names until Codecs decision 31 rules on verbs.

## Open Questions

- O1. Should Wire's `forward` pass the event's `subtype` to `integer()` (or the whole event), so
  every format keeps integer widths through the generic bridge? Resolved by Wire commit 5d8dcf8,
  which passes it to `integer(negative, argument, subtype)` (D11).
- O2. Should Wire's native events carry a format identity, so a writer can refuse foreign native
  events whose codes collide with its own?
- O3. Should `wire::basic_serializer` expose a size hint from the plan? BSON reports it through its
  own `serialize_options::planned_size` meanwhile.
- O4. Should a decimal128 text conversion (DEC-MD rules, tested against the corpus) be added?
- O5. Should the library offer ObjectId generation, which needs a clock and randomness?
- O6. Should array keys default to the corpus's lenient reading instead of the specification's
  strict one?
