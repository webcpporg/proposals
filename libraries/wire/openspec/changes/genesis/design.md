## Context

The Bencode reference holds the first complete typed mapping in WebCPP: Boost.Describe records,
member-specific wire names, sequences and unique maps, direct incremental input, view projection,
canonical push and pull output and a Codecs adapter. CBOR holds a bounded parser with stop and
resume, lazy and checked views, a pull cursor built on the parser, deterministic profiles and
`value_traits`. Serde (v1.0.230) separates the data model from formats; jsoncons (v1.10.0)
offers visitors, pull cursors and encoders over a type-erased visitor; Boost.JSON 1.93 offers
`basic_parser` with handlers, a pull `serializer`, and `value_to`/`value_from` customization.
Study notes record the exact files and lines.

## Goals and non-goals

Goals: describe an application type once; share every algorithm two formats need identically;
keep native fidelity; no hidden tree, no textual round trip, no per-node allocation, no
mandatory virtual dispatch or RTTI; independent includes and targets; preserve every observable
Bencode and CBOR contract. Non-goals: a universal owning value, a universal grammar engine, a
JSON intermediate, a deserialize-any requirement, replacing native optimized loops.

## Decisions

### D1. A core with no format

Wire names no grammar, DOM, JSON storage, transport or runtime; `meta/include-boundaries.json`
enforces it. Formats depend on Wire; Wire never depends on a format. Cross-format conformance
tests live in a separate test directory that depends on the formats. Rejected: placing the
shared code in one format (every other format would depend on it); placing it in Codecs (Codecs
converts whole values; Wire streams events and views).

### D2. One schema, fixed name precedence

`record_schema<T, Binding>` lists the public described members, resolves keys with the
precedence format override, `wire::field_name`, identifier, and checks uniqueness after
resolution. A null view means the default; an explicit empty name and embedded zeroes keep their
meaning. Ineligible schemas fail the concepts, so overloads disappear and a static check can
explain why. Rejected: one macro system per format; run-time name tables.

### D3. Orders are precomputed permutations

`key_order` has declaration, bytewise (Bencode) and length-first (deterministic CBOR for definite
text keys in preferred form). The schema stores one permutation per order, computed at compile
time with a stable insertion sort (std::stable_sort is not constexpr before C++26); a writer
selects one at run time. Dynamic maps are sorted only when the writer asks, by pointers to stable
entries in scratch storage; the caller's map is never mutated. Writers that validate order (the
Bencode and CBOR encoders) check it again. Rejected: sorting record keys per call; sorting
encoded keys for records.

### D4. Output is a resumable traversal

`output_traversal<T, Binding>` submits exactly one writer operation per call, keeps the state of
the active record member only (a variant), an iterator per open sequence and the ordered entry
pointers per open map. A failed call does not advance. The writer protocol (`begin_record`,
`field`, `end_record`, `begin_sequence`, `begin_map`, `map_key`, `leaf`, ends) carries the known
size of every container so count-prefixed formats need no staging. This is Bencode's former
`emit_state`, generalized. Rejected: a recursive writer (no suspension for pull output); a
type-erased visitor per node.

### D5. Projection through a binding

`project<Binding>(node, out, ec)` asks the binding to visit elements and entries with callbacks,
so lazily checked views report a malformed descendant during projection. When a binding declares
`canonical_record_order`, its strict views guarantee unique keys in that order and records are
matched by position, keeping Bencode's former O(n) projection. Otherwise keys are looked up in
O(log n) with a bit set for duplicates. Rejected: requiring every view to expose standard ranges
(CBOR's ranges yield results).

### D6. A small generic event; native events stay native

`wire::event` is a trivially copyable structure of about 80 bytes: kind, position, depth,
integer sign and argument (covering -2^64 to 2^64-1), floating width and bits, string or payload
slice with a partial flag, counts, subtype and offset. A value without a generic model is a
`native` event with the format's type code and encoding. Rejected: a variant sized for the
largest feature of every format; a virtual visitor interface (jsoncons); deserialize-any.

### D7. Cursor contract and the pump

Cursors are primed at construction, `current()` lives until the next advance and borrows only
stable input, failures are sticky and `done()` distinguishes exhaustion. `drive(cursor, visitor,
ec)` delivers each event once; `flow::stop` consumes the event and returns, so resuming never
redelivers; `flow::skip` consumes a subtree. Bencode's legacy handlers keep `false` as failure;
voluntary suspension is a private resumable step of each format's machine.

### D8. Typed input is a visitor

`typed_reader<T, Binding>` fills an application destination from events: records match keys in
bounded storage without allocation, maps and sequences commit complete entries as they finish,
roots that are records or scalars are staged and assigned at completion, unknown keys are
rejected unless the caller selects `unknown_keys::ignore`. Direct parsing builds no index.

### D9. One pull serializer engine

`basic_serializer<Format>` binds a borrowed source with `reset(&source)`, writes nothing until
`read`, holds one encoder operation in a packet (inline bytes, an overflow buffer bounded by one
operation, borrowed payload), splits tokens across reads, reports zero capacity and keeps the
first failure. Formats whose lengths precede content supply a checked sizing pass (`plan`) over
the repeatable source. Rejected: rendering the document into a hidden string.

### D10. Bridges declare what they can represent

`forward(event, writer, ec)` maps an event to the writer's operation only if the writer declares
it; fragments, missing operations, counts a writer requires but the source lacks, and values
outside the target domain are `unsupported_value`. Conversions that need staging are documented
per pair.

### D11. Errors keep each format's domain

Wire algorithms report `wire::errc` through the binding's `error(errc)`, so Bencode keeps
`conversion_failed`, `sink_error` and `type_mismatch` and CBOR keeps `number_out_of_range` and
`duplicate_key`. The `webcpp.wire` category serves conditions a format has no code for.

### D12. Parser composition

Three options were evaluated: a generic `basic_parser<Grammar, Handler>`, a shared driver over
format machines, and native loops with shared helpers. Bencode and CBOR keep their native loops:
both already serve events, cursors and views from one recognizer, and moving them under a shared
driver would add copies or weaken their budgets. The four new formats each implement one
resumable machine that returns after at most one event, reused by their push parser, cursor,
index builder and typed parsing; Wire shares the event, cursor, typed input and serializer
contracts around them. A generic driver can be extracted when two machines prove identical
plumbing.

## Risks

Compile time grows with schema size (permutations, variants); measured per format. Generic
events cost a projection per event on cross-format paths; native paths are unaffected. Homebrew
GCC on macOS miscompiles constexpr Boost.System categories with mutable members (a toolchain
defect reproduced with Boost alone); GCC is qualified on Linux.

## Migration

Bencode's typed adapters were rebuilt on Wire with unchanged public names, ADL protocol and error
codes; its 59 and 60 registrations pass. CBOR adds an optional `/webcpp/cbor//wire` target.

## Open questions

- O1. Library name `wire`; the word also appears in format vocabulary (wire kind, wire name).
- O2. Complete-operation names of the new formats follow Bencode's pending D9 under Codecs
  decision 31.
- O3. The organization change `format-family` places all six components in the
  `data_formats` library. Wire stays independent. The optional Codecs adapters select
  direct storage reuse for complete input. The default reader stages record publication.
  A snapshot of the entire destination would prevent reuse of noncopyable storage.
