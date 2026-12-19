## Context

UBJSON Draft 12 lives in the specification repository (`ubjson/universal-binary-json`, directory
`spec12`, commit `b3037c8`); the pages published on ubjson.org are an older rendering that still
allow `N` as an optimized type. No official Draft 12 binary corpus exists. jsoncons 1.10.0 is
the most complete C++ implementation studied; the research note of the Wire mission lists its
behavior row by row. WebCPP Wire supplies the shared schema, generic events, the cursor
contract, the typed reader, the projection algorithm, the pull serializer engine, byte sinks and
the loss-checked bridge; Bencode and CBOR are the precedents for complete libraries and Wire
bindings.

## Goals and non-goals

Goals: every legal Draft 12 document read and every illegal one refused, with an absolute byte
offset; one grammar for every reader; outcomes independent of fragmentation; budgets checked
before any advance or allocation; borrowed views with exact encoded intervals; an encoder that
refuses misuse; native events, views and the encoder able to express every legal value; the
shared Wire mapping with exact conversions; Codecs as an optional target. Non-goals: BJData, the
markers of earlier drafts, a DOM, a JSON text bridge, automatic typing of containers on output.

## Decisions

### D1. One resumable token recognizer

`detail/machine.hpp` returns after at most one native event, consuming what it can, and accepts
input split at any byte; fixed payloads split across writes are gathered in eight bytes of
scratch, strings, keys and numbers are delivered as fragments. The push parser, the cursor, the
index builder and typed parsing step it. Rejected: a parser per input path (the paths would
drift); a recursive descent reader (unbounded stack, no suspension).

### D2. Outcomes never depend on fragmentation

The same input split anywhere gives the push parser the same complete events, error, offset and
consumed count; only the fragments of strings, keys and numbers differ, and before an error a
split input may have delivered fragments of the failing payload. A final write checks the
available bytes of a truncated string before reporting `incomplete`, and the valid prefix of a
failing payload counts as consumed. Typed parsing holds a destination's refusal of a fragment
until the value's last fragment, so a truncated or invalid payload reports its grammar error and
every split gives the same error at the same offset as one write and as the cursor. Rejected:
comparing a declared count with the remaining input (the error would depend on the split);
reporting a refused fragment at once (the error would depend on the split).

### D3. Budgets count logical values

`[$Z#n` has no payload, so declared counts are charged against `max_container_elements` and
`max_values` when the header is read; every addition is overflow-safe and no storage is reserved
from a declared count. Rejected: payload-byte budgets (13 bytes could claim 2^63 nulls).

### D4. The repository text is normative

`$N` is refused at header time, also with a zero count; the optimized type is validated before
any element. Rejected: following the published page (it contradicts the newer repository text).

### D5. No-op placement

`N` is skipped before and after the root, at element and key positions and between a key and its
value of unoptimized containers, and is never counted; a document of only `N` is `incomplete`;
after the last element of a counted container it belongs to the parent. Rejected: jsoncons'
counting of `N` as an element; refusing `N` in counted containers (Draft 12 calls it valueless).

### D6. Framing

`framing::single` reads one root followed only by no-op bytes (`trailing_data` otherwise);
`framing::sequence` reads consecutive roots. The push parser consumes one root and leaves the
suffix to its caller. Rejected: ignoring trailing bytes (jsoncons).

### D7. Views over an index of slots

One slot per value and key, except the elements of an optimized array of a fixed-size type,
which are addressed arithmetically; every other slot covers at least one input byte, so an index
never has more slots than input bytes. Slots come from a PMR resource or from caller storage;
`root()` is deleted on an rvalue document and temporary owning inputs are refused. Rejected: a
slot per element (binary payloads would cost a slot per byte); a DOM.

### D8. A validating push encoder

Every call writes one complete token or nothing; the first error is sticky until `reset()`. The
smallest integer markers (`U` for 0 to 255, `i` for -128 to -1, then `I`, `l`, `L`), unsigned
values above 2^63-1 as `H`, floats with their own width, containers in the form the caller
declares. High-precision text is copied, never lent, because integer spellings live in the
encoder's frame. Rejected: auto-typing containers (data-dependent bytes); repairing misuse.

### D9. Infinity and NaN

Decoders accept every bit pattern. The encoder refuses non-finite values by default; `preserve`
writes their bits and `null` writes `Z` as Draft 12 says for infinity. Rejected: writing `Z` by
default (silent loss); writing the bits by default (against the text).

### D10. High-precision numbers

`H` follows the JSON number grammar; the spelling is kept by views; integer conversion is exact by
value (`1.0e1` is 10, `0.5` is `unsupported_value`, beyond the type is `integer_overflow`).
Generic events carry an integral spelling as an `integer` from -2^64 to 2^64-1 (`-0` is 0), as a
`decimal` beyond, as Wire defines it, and any other spelling as `native` `H`; the parser bridge
joins a fragmented number before delivering it. Forwarding therefore writes an in-range integral
`H` with the smallest integer marker. Rejected: rounding through double; classifying `H` by
spelling only; a `decimal` for every integral spelling (in-range values would need a decimal
reader in every consumer, and Wire's generic conversion refuses `-0` for unsigned types).

### D11. The Wire mapping

Records are counted objects in declaration order with keys resolved by Wire (format override,
then `wire::field_name`, then the identifier); sized ranges and maps are counted, unsized ranges
unsized. `std::vector<std::byte>` is written as `[$U#n`; on input it is a sequence of `std::byte`
accepting any array of integers from 0 to 255, because Wire's leaf conversion has no per-value
state and `[$U#n` is an encoding of the same array; view projection accepts the same inputs and
copies `[$U#n` payloads at once. Three bindings share the names: output, typed input and views.
Rejected: unsized containers for records (the size is known); strict `[$U#n`-only binary input
(impossible to implement statelessly, and stricter than the data model).

### D12. Typed parsing through the push parser

`parse_into` and `parser_for<T>` drive `wire::typed_reader` from the push parser through
`adapters::wire_handler`, which receives native events through an optional `on_event` handler
hook and honors `flow::stop` (a parser pause hook) and `flow::skip`. Rejected: building an index
first (memory and a second pass); reconstructing events from named callbacks (offsets lost).

### D13. Errors

One category `webcpp.ubjson` with stable values; grammar errors carry absolute offsets; the Wire
binding translates shared conditions to UBJSON codes; Wire sinks keep the `webcpp.wire` codes.

### D14. Default limits

Depth 64, 2^24 elements and values, 64 MiB strings and documents, 4096-byte numbers; all
configurable. Rejected: jsoncons' depth 1024 and no string limit.

## Risks

Typed parsing fills binary data one element at a time (3.9 ms for 256 KiB on the measured Mac,
against 3 us for view projection) until Wire offers stateful leaves. The bridge cannot keep an
optimized container type, because `wire::forward` passes only the count, so binary data written
as `[$U#n` comes back as a counted array of `U` values. Benchmarks were taken on a loaded
machine. Clang 18 on arm64 crashes at `-O0`
on the Wire core's typed input state for sequences and maps of non-integral leaves until Wire
drops one `[[no_unique_address]]`.

## Migration

None: a new library. The ubjson core stage (token machine, parser, cursor, views, encoder) and the
integration stage (Wire mapping, serializer, Codecs, documentation, benchmarks) are one genesis.

## Open questions

- O1. Complete-operation names (`parse_into`, `serialize`, `adapters::project`) follow Bencode
  until the owner rules on Codecs decision 31.
- O2. The public spelling `ubson` requested for the family facade is a separate organization
  change owned by the lead; this library is `ubjson`.
- O3. Wire changes that would remove workarounds: stateful leaf conversion in `typed_reader`
  (binary without per-byte events), the container subtype in `wire::forward` (lossless optimized
  containers), a priming error visible to `wire::drive`, serializer steps that write nothing run
  eagerly after the last byte, exact float narrowing in the generic leaf conversion, and no
  `[[no_unique_address]]` on the typed input state's `decimal` member (Clang 18 arm64 crash).
- O4. Should the mapping write counted containers (as now, like jsoncons) or unsized ones (one
  byte smaller for small containers, independent of whether a range knows its size)?
- O5. Should `std::vector<std::byte>` accept only `[$U#n` on input once Wire allows it?
- O6. Is depth 64 the right default for a format whose optimized containers nest cheaply?
