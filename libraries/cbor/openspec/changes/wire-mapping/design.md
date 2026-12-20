## Context

The CBOR library parses with `basic_parser`, steps the same machine through `basic_cursor`,
exposes lazily checked `views` and writes through `basic_encoder`. The Wire library contributes the
format-independent parts: the record schema and key orders, destination checks, the projection
algorithm, the generic event, the cursor contract and pump, the typed reader and the pull
serializer engine. This change binds the two without moving any CBOR grammar into Wire and
without making the core depend on Wire.

## Goals / Non-Goals

**Goals:** one description of an application type converts through every CBOR input path
(Codecs decoding, push parsing, cursor, lazy projection) with the same acceptance and the same
error codes, and through every output path (Codecs encoding, push writer, pull serializer) with
the same bytes under each profile.

The native API remains available for tags, null, undefined, simple values and integers
outside the typed mapping. This change preserves the grammar, limits and diagnostics.

## Decisions

- **D1. An optional target, one header per responsibility.** `/webcpp/data_formats//cbor_wire` adds Wire. The
  other CBOR targets remain independently selectable. `meta/include-boundaries.json`
  keeps Wire out of every other header. A mandatory dependency was rejected because it
  would make every CBOR user depend on it.
- **D2. Codecs is the only whole-value conversion (Codecs decision 31 and CBOR genesis D03).**
  `webcpp/data_formats/cbor/adapters/wire/codecs.hpp` specializes `codecs::value_codec` for Wire types that
  have no `value_traits` in either direction, so an existing codec always wins and nothing is
  ambiguous. `adapters::write` (one root into a caller's encoder) and `adapters::project` (a view
  into a destination) remain available for incremental output and projection. The Wire conformance milestone
  therefore calls `codecs::encode` and needs `/webcpp/data_formats//cbor_codecs`.
- **D3. Exact leaves and distinct strings.** Integers convert with a range check
  (`number_out_of_range`), never through floating point. Floats keep their width, `double`
  accepts every width with its NaN payload and `float` refuses a value it cannot hold exactly
  (`unsupported_representation`). Text never fills a byte vector and bytes never a string.
- **D4. Tags are refused on every input path** with `type_mismatch` at the tag. Dropping a tag
  would silently change meaning. Mapping tags needs an application type that Wire does not have.
- **D5. Key orders.** The general profile writes declaration order and the container's iteration
  order. The deterministic profiles write the length-first record permutation, which equals both
  RFC 8949 orders for definite text keys, and sort dynamic keys by complete preferred encoding.
  An unsized range writes an indefinite array, which the deterministic profiles refuse.
- **D6. Projection is lazy and checks every key.** It reads item views directly.
  A contiguous record key borrows the input. The binding joins a fragmented record key
  in a string that may allocate. Owning text and byte destinations copy their payloads.
  Descendant errors appear when reached. Each text key is UTF-8 checked at its entry,
  so a malformed key is `invalid_utf8` in every path, while the value of an entry ignored by
  `unknown_keys::ignore` is checked only structurally. Codecs decoding checks every byte.
- **D7. One event translation.** Push parsing and the cursor share one bounded, allocation-free
  translator from native to generic events. Each native event yields at most one generic event,
  so `flow::stop` is exact and resumable across writes.
- **D8. Priming failures remain observable.** Construction and reset report a priming error.
  The generic driver must inspect the cursor's sticky error before reporting completion.
- **D9. Forwarding preserves representation.** The writer accepts complete supported events
  and fragments it can reproduce. The unified adapter marks non-preferred
  heads. The bridge refuses the event before the writer can shorten the head.
  Reject unrepresentable decimals and extensions with `unsupported_value`.
- **D10. The serializer borrows.** `basic_encoder` lends caller string payload to a sink that
  satisfies `borrowing_sink_for`. The serializer's packet sink references it until delivered
  and copies only heads. `basic_encoder::done()` reports a completed root.
- **D11. Stack use.** Views carry their diagnostics inline, and WebAssembly keeps every frame
  in linear memory with a 64 KiB default stack. The binding keeps only the iterator and the
  current entry in the frame that stays alive across nested projection, and the structural
  scanner runs its two passes in separate frames. The stack canary uses a 64 KiB stack and seven nested levels.

## Risks / Trade-offs

- A deeply nested destination can exceed a 64 KiB WebAssembly stack in a debug build. The
  final tree needs a fresh stack check before publication.
- The structural scanner change touches the core. It moves two objects into separate
  member functions and keeps every result and diagnostic.
- Clang 18.1 on aarch64 crashes at `-O0` in GlobalISel on Wire's `input_state` (a
  `[[no_unique_address]]` member). Dropping that attribute in Wire fixes it.

## Wire contracts used by this binding

- `record_key(key, ec)` propagates a key error at the point of access. An eager
  validation pass would visit keys twice and change when errors surface.
- `wire::event::non_preferred` marks overlong argument encodings. The bridge
  refuses them before presenting the event to the writer. Retaining a flag is
  sufficient because this binding never requests exact re-emission of a wide head.
- `wire::drive` checks the cursor's sticky `error()` even on the first call.
  A priming failure therefore remains visible to generic consumers.

## Migration

The next incompatible release moves definitions and specializations into
`webcpp::data_formats::cbor`. Use `<webcpp/data_formats/cbor.hpp>` and
`/webcpp/data_formats//cbor`. Optional targets have suffixes `cbor_wire`,
`cbor_codecs`, `cbor_boost_json` and `cbor_document`. Update includes, macros,
qualified names, specializations, build dependencies and package registration together.
Recompile modules that exchange CBOR types because their mangled names change.
A namespace alias was rejected because it would create two supported spellings and
leave diagnostics and specialization ownership at the old location.

For option D, the owning decode and the direct hook use the same reader and error
translation. The public entry resets diagnostics once. The direct hook fills the
supplied object. When the input span exceeds the configured byte budget,
the adapter checks the read settings and reports the refusal before passing
any event to Wire. Invalid settings take priority. This constant-time check
needs no preliminary traversal. Incremental parsing continues to charge
bytes as they arrive. A late refusal can leave partial fields. No temporary DOM or
whole-object backup is required. Decoding into a temporary and moving it would
discard reserved capacity and exclude nonassignable values.

The accepted editable value change is a separate integration dependency. Qualify its
replay independently and report failures to its owner without editing its DOM here.

## Qualification boundary

The [unified results](reference/STATUS.md) cover the CBOR contracts and the
64 KiB Wasm stack test. Neither original standalone revision contains the
Codecs direct input hook. [Task 4.2](tasks.md#4-breaking-migration) remains open
for those revisions.
