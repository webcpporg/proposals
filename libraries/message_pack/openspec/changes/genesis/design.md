## Context

The MessagePack specification (msgpack/msgpack `spec.md` at commit 8aa09e2) is short and mostly
descriptive. It states one SHOULD (serializers pick the smallest format), one must (timestamp
nanoseconds below one billion), the value limits of its type system and the never-used marker
`c1`. It is silent on duplicate keys, key types, non-minimal input, trailing bytes, nesting and
resource limits, and lets deserializers treat invalid UTF-8 in str as they wish while asking them
to expose the original bytes. msgpack-c (`cpp_master` 3863319) and jsoncons (v1.10.0) were read,
not executed, to learn their choices; the research checklist lists each spec statement, each
reference behaviour and every boundary vector.

WebCPP already has Bencode on Wire (views, direct events, output, Codecs) and CBOR with a Wire
binding. Wire supplies the schema, the output traversal, projection, generic events, the typed
reader, the pull serializer, sinks and the bridge.

## Goals and non-goals

Goals: every legal value is expressible by native events, views and the encoder, including raw
str bytes, non-minimal widths, keys of any type, NaN payloads and signed extension types; one
grammar for every reader; bounded resources on untrusted input, checked before allocating; the
shared application types of Wire with exact conversions; documented choices where the
specification is silent. Non-goals: an owning MessagePack document or DOM, a JSON intermediate,
transports, an application extension registry beyond the timestamp, a validation profile that
rejects non-minimal input.

## Decisions

### D1. One resumable recognizer

`detail/machine.hpp` examines input from its saved state and returns after at most one native
event, the bytes it consumed, a need for more input, or an error with its offset. It keeps a split
head in sixteen bytes of scratch, delivers str, bin and ext payloads in fragments, and delivers a
type -1 extension whole (at most twelve bytes) so it can be validated. The push parser, the cursor
and the view index all step it. Rejected: a separate fast path per reader (three grammars to keep
in agreement); a recursive descent reader (unbounded native stack).

### D2. Native events carry the wire format

Every native event names its exact `format`, position, depth and offset; container ends are
synthesized events that consume no byte. `encoder::write_event` writes any event back, so
copying events reproduces the input byte for byte. Rejected: normalizing widths in events (a
reader could no longer report or reproduce non-minimal input).

### D3. Final input versus fragments

A write marked final, the cursor and the views treat the remaining bytes as all there is: a
declared length or count the remaining bytes cannot satisfy fails at its head, as `incomplete`. A
fragment that is not final cannot be judged that way, so malformed input split into fragments can
report a later first error; acceptance never differs. Rejected: waiting for the end of every
container before reporting truncation (late errors and work on input that cannot succeed).

### D4. Budgets from heads, with 64-bit member counts

Depth, input bytes, payload bytes, values, array elements and map pairs are bounded per root and
checked from the head before anything is allocated or delivered. A map of N pairs has 2N members,
counted in 64 bits, so `df ff ff ff ff` cannot overflow a 32-bit `size_t`. Rejected: msgpack-c's
allocation of N objects right after the head.

### D5. Views are an index of records

`parse_view` builds one record per value (begin, end, subtree size), 12 bytes for inputs up to
4 GiB, in a `std::pmr` vector or caller storage; values decode their own bytes on demand. A
temporary owning input and `root()` of a temporary document are deleted overloads, and
`parse_view` returns a `parse_result` (a `boost::system::result` whose arrow operator is deleted on
a temporary), so `parse_view(input)->root()` cannot borrow from a document that dies at the end of
the expression. Rejected: an owning tree (copies, allocation per node); documenting the arrow
hole only, as Bencode does (the misuse compiles and dangles).

### D6. The cursor converts to the generic event

`cursor::current()` returns the native event, which converts implicitly to `wire::event`; the
cursor therefore models `wire::event_cursor` itself. The conversion is lossless: a str, bin or ext
fragment carries its total length in `count` and the bytes before it in `argument`. Rejected: a
separate `wire_cursor` adapter (a second object to keep in sync for the same events).

### D7. A validating encoder over Wire sinks

Each operation writes one complete token or fails without repairing; the first failure is kept
until reset. Containers declare counts and are closed explicitly; a missing member, a second
root, a wrong close and a payload of the wrong size are errors. Minimal widths by default, with
non-negative integers in the uint family (the tie-break of msgpack-c and jsoncons), any legal
width on request, the specification's compatibility mode, an optional UTF-8 check and budgets.
An lvalue sink is referenced and an rvalue sink held. `fail(ec)` lets a mapping record its own
failures in the encoder. Rejected: silently choosing another width or truncating lengths above
2^32^-1, as jsoncons does.

### D8. A deterministic profile as library policy

`encoding_profile::deterministic` accepts only minimal integer, str, bin, ext, array and map
formats and requires the keys of every map to increase strictly by their encodings as unsigned
bytes, which also rejects equal keys. Floats keep the width the caller chose. The typed writer
sorts dynamic keys by their encodings and writes record keys in Wire's length-first order, which
equals the encoded order for str keys in minimal formats. The specification's Profile section is
future discussion only, so the documentation names this a library policy. Rejected: sorting by
decoded value (no total order across key types).

### D9. Floats keep width and bits

A float keeps its width and raw bits everywhere. Widening binary32 to binary64 is integer
arithmetic, so a signaling NaN keeps its payload on every target. `floating(double)` and reading
binary64 into `float` narrow only when exact, a NaN only when its payload fits. Rejected: hardware
conversion (may quiet NaNs, and WebAssembly may canonicalize them); collapsing float32 into double
(loses the width on output).

### D10. str bytes stay raw; typed text is UTF-8

Native events and views expose str bytes unchanged (`as_utf8` checks on request). The typed
`std::string` mapping checks UTF-8 in both directions by default (`invalid_utf8`); the opt-in for
opaque bytes is the template argument `text_policy::opaque` of `parse_into`, `parser_for`,
`adapters::project`, `serialize`, `basic_serializer` and the Codecs format. Rejected: a run-time
option (Wire's leaf conversion is a static function of the binding, so a run-time flag would need
two instantiations of every typed path); a separate string type (the opt-in would leak into
application schemas).

### D11. Timestamps

A type -1 extension must be a valid timestamp under the default `timestamp_policy::validate`,
everywhere; `opaque` keeps it as data. `timestamp{seconds, nanoseconds}` takes seconds as the
floor of the instant, the only reading under which the stated 96-bit range holds, and the encoder
picks the smallest layout with correctly parenthesized tests. Conversions to `sys_time` check
overflow. Under `opaque` a fragmented reader can deliver a type -1 extension in fragments; the
typed `timestamp` leaf assembles its at most twelve bytes in the staged destination, which Wire
assigns to the application's object only when the value is complete, so typed acceptance never
depends on where the input was cut. Rejected: jsoncons' subtraction for negative seconds;
refusing a fragmented timestamp (acceptance would depend on fragmentation).

### D12. The Wire binding

Records are maps with str keys in declaration order; a non-str key never names a field. Leaves
are bool, integers up to 64 bits without character types, float, double, `std::string`,
`std::vector<std::byte>` and `timestamp`; dynamic map keys are `std::string` or integers. Every
shared condition reports the MessagePack code of the same name. A MessagePack head declares its
count, so `wire_source` requires every sequence and map reachable from a type to be a sized range:
a `std::forward_list`, or a record holding one, is excluded at compile time from `serialize`,
`adapters::write`, the Codecs format and the serializer's `reset` (through the serializer
description's `plan`, a check that runs entirely at compile time). Resolved record names are str
keys, so under the `utf8` text policy each must be well-formed UTF-8, checked at compile time by
every typed operation; under `opaque` they may be any bytes. Projection keeps Wire's cap on
reservations: a view's counts are checked against the input bytes, one per element at least, not
against the size of a destination element, so declaring them validated would let a 256 KiB
document reserve hundreds of MiB. Rejected: mapping bin to `std::string` (text and bytes would
mix); buffering unsized ranges to count them (hidden memory); refusing unsized ranges at run time
(the shape is always unsupported, so it is a compile-time exclusion); checking record names at run
time (they are constants).

### D13. Complete operations follow Bencode

`parse_into` (strict single root, the recognizer driving `wire::typed_reader`, no index),
`parse_view`, `adapters::project`, `serialize` (the pull serializer read to the end), throwing
overloads when exceptions are on, and the optional `codecs.hpp` (`formats::message_pack`): a
counting encoder sizes and the serializer writes. No other verbs until the owner rules on Codecs
decision 31.

### D14. The bridge declares what MessagePack represents

`adapters::event_writer` declares arrays and maps of known count, null, booleans, integers in
range, floats of width 32 or 64, complete str and bin, and extensions with a type in int8.
`wire::forward` refuses everything else with Wire's `unsupported_value` and writes nothing; the
writer refuses out-of-range values with the same code. Rejected: approximating (a float16 widened,
a decimal rounded, a tag dropped).

### D15. One error category

`errc` holds every reader, encoder and mapping failure with stable values in the category
`webcpp.message_pack`, whose 64-bit identity spells "message_". Readers add the byte offset. Three
codes stay in Wire's category because they belong to Wire's generic contracts: `unsupported_value`
when `wire::forward` or `adapters::event_writer` refuses an event (the bridge reports the same
code whichever side refuses), Wire's `stopped`, which has no MessagePack counterpart, and the codes
of a sink, such as `span_sink`'s `insufficient_buffer`, which the encoder keeps unchanged.

## Risks

- The typed reader relies on the fragment convention of `event::to_wire`: the total length in
  `count` and the payload bytes before the fragment in `wire::event::argument`, a use of
  `argument` that Wire does not define for text, bytes and extension events. A producer that
  fragments without it (Wire's own event builders and CBOR's generic events leave `argument` at
  zero) is refused with `invalid_state`: a fragment without a total, an offset that does not
  continue the bytes assembled, and a last fragment that leaves the total unmet all fail, so
  fragments are never silently dropped (O1).
- Typed reading costs about twice a hand-written cursor loop on the records benchmark; the cost is
  in the shared typed reader and the checks it makes.
- The deterministic profile is not part of the specification; other implementations may order
  keys differently.
- Clang 18 crashes in code generation for Wire's typed input states (`wire::detail::input_state`
  holds a `[[no_unique_address]] std::monostate`), so every typed input test fails to compile there
  until Wire drops the attribute (O8); with that one-line change the whole suite passes on Clang 18.
- WebAssembly lanes ran the tests; no timing was measured there.

## Migration

None: a new library. Applications that use msgpack-c or jsoncons keep their data: every value
those libraries write is read here; reads of non-str keys, signed extension types and negative
timestamps may differ from what those libraries report.

## Open questions

- O1. Should `wire::event` carry the payload offset of a fragment in a field of its own, or should
  Wire's typed input pass its per-leaf state (the `started` flag it already keeps) to
  `accept_leaf`, or call a binding's check on a complete string (a `check_text` hook)? Any of these
  lets a format check text without the `argument` convention, and the last would let the text
  policy become a run-time option.
- O2. Should `wire::output_traversal` count unsized forward ranges for formats whose heads declare
  counts, so such sources could be admitted instead of excluded at compile time?
- O3. Should `wire::basic_serializer::read` finish operations that write nothing when the buffer
  is full, so a buffer of exactly the encoded size reports `done()`?
- O4. Should application extension types map to application types through a registry, beyond the
  timestamp?
- O5. Should a validation profile reject non-minimal input?
- O6. Should bin be admitted as a dynamic map key (`std::vector<std::byte>` keys)?
- O7. The names of the complete operations wait for Codecs decision 31.
- O8. Wire should declare `input_state::decimal` without `[[no_unique_address]]`, which crashes
  Clang 18 code generation; this library does not specialize Wire's internals to avoid it.
