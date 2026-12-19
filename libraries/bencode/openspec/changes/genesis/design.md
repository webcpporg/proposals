## Context

[BEP 3](https://www.bittorrent.org/beps/bep_0003.html#bencoding) defines four
wire kinds. Its dictionaries can contain lists and arbitrary other values. Its
integers have no machine-width restriction. A correct `info` lookup in
`d4:infod4:name1:xee` borrows the interval [7,18). Reconstructing those bytes
after converting to a closed application schema risks losing unknown fields.

## Goals and non-goals

One grammar serves incremental processing, strict validation and navigation.
Readers preserve octets. Applications select storage, retain original input
when needed and own any mutable data. Files, networks, cryptography, UTF-8
validation and application protocols stay outside the format. There is no
universal document, editable Bencode tree or implicit JSON representation.

## Decisions

### D1. Share the grammar

The [reader](reference/source/include/webcpp/bencode/detail/reader.hpp)
has specialized consumers for indexed reads and incremental events. A structural
parser checks grammar, integer spelling and budgets. It stops after one
root, even with document mode in the options. A complete operation such as
`parse_into` separately rejects trailing bytes. Strict consumers
check ordering and uniqueness of keys. A custom handler can observe wire order
without retaining the previous key in the parser. An event parse alone is
insufficient to certify a canonical dictionary.

### D2. Bound callbacks and input lifetimes

Use `write_some(more, data, size, ec)`, per-call consumption, `done()`,
`fail(ec)` and `reset()`. A handler returns a boolean and can set an error.
Subsequent writes return the stored failure until reset. As in Boost.JSON,
an explicit `fail(ec)` installs a new error, even after a previous failure. No resumable voluntary
pause is required. Document begin and end have no payload. Dictionary events
keep protocol spelling, while typed nodes are objects and arrays.

Only strings and keys carry a byte count up front. Optional size callbacks
precede data callbacks. Consume each available slice at once. Cumulative lengths
exclude prefixes. A final callback carries only the last fragment. Empty byte
strings still complete. Integer fragments include the sign in their cumulative
count and exclude both delimiters. Digit budgets exclude the sign. Checked
machine projections use signed or unsigned 64-bit callbacks and fall back to
decimal fragments for larger integers. No callback slice survives by contract.

### D3. Read exact integers directly on a Bencode node

A [`views::value_view`](reference/source/include/webcpp/bencode/views/value.hpp)
already knows the wire kind and payload interval. With `namespace be = webcpp::bencode`,
`v.kind() == be::kind::integer` and `v.is_integer()` test the same condition.
Only then may the caller use `v.get_integer()`. It returns a borrowed
`std::string_view` in constant time. For `i-42e` it spans `-42`, including the
minus and excluding both delimiters. For `3:-42` the kind remains a byte string.
The node needs its live, unmoved index. A string view obtained earlier needs
only the original input, kept alive and unchanged.

The parser checks canonical spelling once. The node needs no extra field or
numeric wrapper. The [example and access guide](reference/source/doc/guide.adoc) and [numeric tests](reference/source/test/numeric.cpp)
exercise `v.try_to_number<T>()`, which returns `boost::system::result<T>`.
The kind check precedes conversion. A wrong kind reports `be::errc::type_mismatch`.
A minus sign for an unsigned target or an unrepresentable magnitude reports
`be::errc::integer_overflow`. Use the [Boost.Charconv integral overloads](https://github.com/boostorg/charconv/blob/boost-1.93.0/include/boost/charconv/from_chars.hpp#L20-L77)
in base ten and check full consumption. Checked conversion is allocation-free,
uses constant auxiliary space and takes at most linear time in the digit count.
The original text remains available after failure. When
`WEBCPP_BENCODE_NO_EXCEPTIONS` is absent, `v.to_number<T>()` delegates to the
checked result and throws `boost::system::system_error` with the same code on failure.

### D4. Borrow bytes and control the index

`byte_view` is `std::span<std::byte const>`. Use `encoded_bytes()` for the
whole spelling. `payload_bytes()` returns signed decimal text or raw string
bytes and an empty span for containers. Keys retain original offsets
through the object iterator's `key_node()`. Prefer `views::parse_view(input,
resource)` with a borrowed `std::pmr::memory_resource*`. It controls only
the index. Retain the input, unmoved document and resource for navigation.
Reacquire handles after moving a document. See the [PMR contract](reference/source/doc/guide.adoc).
Fixed records and frames permit checked exhaustion without relying on throwing
allocation. One top-level field can be selected with `find_view` without a token
table. Generic allocation and thread safety remain the caller's responsibility.

Use one record per value and one per key. When the input and configured
bounds fit, the strict growable index packs a record into 12 bytes. Keeping
both byte offsets makes the encoded interval available without consulting
another record. The subtree jump skips descendants. With spare capacity,
the builder can append a complete validated key, byte string or integer
directly, avoiding a temporary parent link and a second update. Containers
still need a closing update. Inspection retains warning information in a
wider record. Record layout is an implementation detail.

For repeated documents of a familiar shape, `initial_index_capacity` lets
the caller estimate the number of records without a counting pass. Zero
keeps automatic sizing. Reserve on the first record, cap the request at the
input and resource bounds, and grow geometrically if needed. A scalar root
needs one record even for a large payload. A high estimate can waste space
or exhaust an arena, while a low estimate can cost extra allocations.
Use fixed storage for a hard memory budget.

### D5. Give both read paths equal standing

The typed parser is a `basic_parser` alias binding the record handler.
`parse_into` enforces a strict single frame. A view supports repeated navigation
and optional `adapters::project` into a destination. It can also be processed
directly with iterators. An incremental consumer can discard each input fragment.
A persistent view over disposable buffers would dangle. This removes the case
for `parser`, `stream_parser`, a public stack and DOM release operations.

### D6. Use application ownership

Mutable records and indices live in the application. Arrays retain traversal
order. A unique index that refuses an insertion must surface an error. The
reference clears a root sequence or map at document start and commits each
complete entry. Projection rejects noncanonical input before clearing. A
single record is assigned at completion, before any suffix check. Errors can leave a prefix. Use staging and swap or a transaction when
atomicity matters. The optional Codecs decoder discards its temporary target
on error. There are no native owning `value`, `array`, `object`, `integer`,
`byte_string`, `storage_ptr`, `value_from` or `value_to` interfaces.

### D7. Describe once

The first version automatically maps finite schemas using Boost.Describe.
Describe each application record once. Specialize
`be::adapters::field_name<&T::member>` only for a member whose exact wire
key differs from its C++ identifier. Boost.Mp11 sorts the resolved byte names
at compile time. Duplicate effective names make the schema ineligible. The
same names drive streaming, projection, counting and writing. No textual
conversion or intermediate document is needed.

A described record is a closed dictionary. Its nonempty set of listed
public data members is required. A map is an open dictionary with arbitrary
binary `std::string` keys and one mapped type. A sequence denotes an array.
All three compose with one another and with `std::string` or checked signed
and unsigned integer leaves up to 64 bits. The automatic schema excludes
type cycles, described bases, inaccessible described fields and implicit
mappings for booleans, floats, nulls and missing fields. Applications can
inspect an open or recursive structure through events and views.

The typed event handler matches static keys directly against fragments.
Map keys have to survive discarded input buffers. The handler retains the
current and preceding key per active map, checks unsigned byte order, then
inserts the completed value. A container's equality relation can be coarser
than wire equality. A refused insertion is an error even when the input is
canonical. A stable forward range supplies sequence elements. Destinations
also provide `clear()` and `push_back()`. A unique map must provide stable
const entries and report the result of `emplace`.

Boost.Variant2 holds only the current field's traversal state. A collection
stages one pending element during input. Output retains pointers to the
entries of each active map and sorts them only when needed. Traversal costs
O(n) key comparisons for an ordered map and O(n log n) in the general case,
with O(n) pointers per active map. The wire budgets do not bound this scratch
memory. A custom root cursor may use a different source traversal.

### D8. Emit canonical bytes

The encoder checks ordering, completeness and budgets. A cursor submits one
operation at a time. `serializer::reset(&source)` borrows a stable source,
abandons prior work and emits no bytes. Consume the output view before
reusing the destination buffer. `done()` requires the final byte. Discard
a partial message after failure. The owner confirmed on 19 December 2026
that the event writer accepts Wire text as a byte string, including keys.
Bencode preserves the octets but cannot restore the text type. Rejecting
text would prevent this mapping even for a plain UTF-8 key.

For an existing top-level byte string, a
[consumer example](reference/source/test/preserve.cpp) preserves
unknown fields by sending the original prefix, a freshly encoded replacement
and the original suffix. It supports replacement only.

### D9. Complete operations

Retain `parse_into` and `serialize` as the familiar typed Boost.JSON-style
operations, with `views::parse_view` and `views::find_view` for borrowing.
Expose the same strict overloads at `be::parse_view` through a using
declaration. Both spellings enforce the same stable byte range constraint.
The old naming exception for an owning `parse` has no remaining use.
Request review under Codecs decision 31 for the format-local names that
remain. Use [the optional Codecs adapter](reference/source/doc/records.adoc)
for `webcpp::codecs::encode(format, input)` and `decode<T>`. The format
specializes the public `value_codec` hook. A counting sink checks size before
the serializer writes the final span. Both consume the same repeatable cursor.
No dependency on private Boost.JSON code or intermediate textual encoding
is required.

### D10. Share the typed layer through Wire

The schema, name resolution, canonical field order, destination checks, output traversal and
view projection of D7 and D8 now come from the [Wire library](../../../../wire/openspec/changes/genesis/proposal.md)
through a Bencode binding. Public names, the `bencode_cursor` ADL protocol, the B16 and B21 error
codes and the 59 and 60 registrations are unchanged. `adapters::field_name` remains the winning
override; `webcpp::wire::field_name` names a member for every format at once. The direct
`parse_into` handler stays native and optimized; Wire's typed reader is checked against it.
Rejected: keeping a private copy of the shared algorithms in each format.

## Risks and migration

The reference implements the approved local design for evaluation. Historical
sources and measurements remain available, with their original scope. Existing
applications that require independent data must keep the original bytes or
decode into their own type. A typed round trip can preserve only the fields
covered by its schema. Deep documents, output cursor allocations and target
performance require independent qualification.

## Open questions

- O2. Review the complete-operation names in D9 with maintainers.
- O3. The [view replay](reference/qualification/workloads/README.md) checks the
  ten native inputs on WASIp2, WASIp3, Node.js, Chrome and Firefox. Repeat it
  on the release candidate. The [browser comparison](reference/qualification/web/README.md)
  measures application operations separately. The 12-byte compact record and
  optional capacity estimate remain unchanged.
