# CBOR Specification

## Purpose

Define native CBOR encoding, decoding and borrowed inspection for structured protocols, with bounded resource use, explicit memory ownership and diagnostics that remain observable during deferred parsing.

The detailed contract cited as `reference/spec.md` below is the [approved CBOR specification](../../changes/archive/2026-12-07-genesis/reference/spec.md). Its reference-preparation workflow is preserved as historical context; production integration follows the repository's CONTRIBUTING.md.

## Requirements

### Requirement: Library foundation and owned diagnostics

The library SHALL implement the library foundation and owned diagnostics contract in reference/spec.md, without replacing its detailed guarantees with weaker behavior. Publish explicit error numbers and a Boost.System category, bounded diagnostic formatting into caller storage and ADL throwing-accessor integration. Configuration includes webcpp/config.hpp first; core dependencies exclude DOM/codecs.

#### Scenario: Observable contract 1

- **WHEN** the corresponding acceptance cases are exercised against the reference implementation
- **THEN** the following behavior SHALL hold: A diagnostic copied out of a destroyed source retains code and offsets. Invalid runtime capacities fail before reading even empty input. A path of 18 components retains the first 16 and sets path_truncated. Header-only and exception-disabled consumers compile.

### Requirement: Wire headers, numeric representations and UTF-8

The library SHALL implement the wire headers, numeric representations and utf-8 contract in reference/spec.md, without replacing its detailed guarantees with weaker behavior. Use a single checked header decoder, integer-only raw float operations and incremental UTF-8 state. Never narrow wire lengths before checking SIZE_MAX; never load raw signaling NaNs for preservation.

#### Scenario: Observable contract 2

- **WHEN** the corresponding acceptance cases are exercised against the reference implementation
- **THEN** the following behavior SHALL hold: Table-driven RFC 8949 headers exercise each major type, all reserved additional-information values, every integer width boundary and truncated headers. -2^64 remains sign plus UINT64_MAX. All 65,536 binary16 patterns retain exact raw bits. UTF-8 rejects overlong forms, surrogate scalars and out-of-range values.

### Requirement: Bounded structural scanner and lazy item entry

The library SHALL implement the bounded structural scanner and lazy item entry contract in reference/spec.md, without replacing its detailed guarantees with weaker behavior. Use explicit fixed-capacity frames and one operation-local item budget. Recognize only leading tags and the root header at read. Keep structural extent separate from UTF-8/semantic validation. Descriptors retain original input, offset, inherited depth and read options, never parent-state pointers.

#### Scenario: Observable contract 3

- **WHEN** the corresponding acceptance cases are exercised against the reference implementation
- **THEN** the following behavior SHALL hold: A01, A02, A04, A07 and A10: 83010218 recognizes an array; full validation fails at offset 4/item 3. 828118 recognizes the child header but skipping fails at 3/item 2. 0102 exposes root 1 and rejects trailing data at 1. Root scalar is allowed at depth zero; containers are not.

### Requirement: Error-aware container and string iteration

The library SHALL implement the error-aware container and string iteration contract in reference/spec.md, without replacing its detailed guarantees with weaker behavior. Implement cached result dereference without advertising STL iterator categories. Structural skip errors become visible result elements. Maintain work budgets across increments. String iteration validates each encoded chunk independently; copies preflight before writing.

#### Scenario: Observable contract 4

- **WHEN** the corresponding acceptance cases are exercised against the reference implementation
- **THEN** the following behavior SHALL hold: A01-A09: iteration yields values then one error then end; repeated dereference is stable; copies advance independently; missing map values identify map_value. Conversion errors do not poison traversal. Indefinite text contiguous reports non_contiguous even with one chunk. copy_to leaves output unchanged on invalid UTF-8 or short storage.

### Requirement: Checked indexes and standard algorithms

The library SHALL implement the checked indexes and standard algorithms contract in reference/spec.md, without replacing its detailed guarantees with weaker behavior. Store relative offsets, lengths and recognized header metadata in caller records. Build only after full structural/UTF-8 checks. Guard PTRDIFF_MAX and representability, preserve input/workspace lifetime constraints.

#### Scenario: Observable contract 5

- **WHEN** the corresponding acceptance cases are exercised against the reference implementation
- **THEN** the following behavior SHALL hold: A08/A11: insufficient records return workspace_too_small, UTF-8 faults prevent publication, saved indexed children remain valid, std::ranges::find_if and lower_bound work on explicitly ordered fixtures. Compile assertions cover view/forward/common/borrowed/sized semantics; measured operations remain constant with large descendants.

### Requirement: Incremental event parser and cursor

The library SHALL implement the incremental event parser and cursor contract in reference/spec.md, without replacing its detailed guarantees with weaker behavior. Implement bounded partial-header and UTF-8 state plus explicit frames. Dispatch all 24 required callbacks by value-owned Handler. Commit state before callbacks so stop means accepted event. Drain zero-byte events before need_input. Cursor wraps the same event engine and preserves first error.

#### Scenario: Observable contract 6

- **WHEN** the corresponding acceptance cases are exercised against the reference implementation
- **THEN** the following behavior SHALL hold: A14/A18: each split of short scalar/container/string/tag fixtures and byte-at-a-time feeding has the same nontransport events and error offsets. Stop at every event, including document_end; resume never repeats an event. finish while stopped yields sticky invalid_state; incomplete finish yields EOF. Single cursor rejects trailing data; sequence cursor accepts empty input.

### Requirement: Span/counting sinks and streaming encoder

The library SHALL implement the span/counting sinks and streaming encoder contract in reference/spec.md, without replacing its detailed guarantees with weaker behavior. Use fixed frames for containers/strings, counted root completion and checked sink writes. Share header and numeric rules with decoding; never infer successful truncation. Sink errors preserve original error_code.

#### Scenario: Observable contract 7

- **WHEN** the corresponding acceptance cases are exercised against the reference implementation
- **THEN** the following behavior SHALL hold: A12/A13: sticky output_too_small prevents every subsequent write; reset rebinds output and clears accounting. Container counts, dangling tags, mismatched closes and writes after finish fail. Definite streaming text permits UTF-8 split across parts; indefinite chunk boundaries do not. General raw float output preserves every binary16 pattern.

### Requirement: Deterministic profiles and key workspace

The library SHALL implement the deterministic profiles and key workspace contract in reference/spec.md, without replacing its detailed guarantees with weaker behavior. Normalize floats exactly with bit arithmetic. Low-level maps verify ordered encoded keys without sorting. Retain previous/current key encodings in caller arena across nested maps, reclaim at frame boundaries. Validation shares the profile comparison rules.

#### Scenario: Observable contract 8

- **WHEN** the corresponding acceptance cases are exercised against the reference implementation
- **THEN** the following behavior SHALL hold: A13/A16: 64-bit 1.5 becomes f93e00, -0 remains f98000, NaNs become f97e00, integral floats stay float. General accepts nonpreferred integers; profiles reject them. Nested composite map keys need simultaneous arena storage; exhaustion is sticky. Core byte order and length-first order differ on selected keys.

### Requirement: Known tags, duplicate policies and embedded CBOR

The library SHALL implement the known tags, duplicate policies and embedded cbor contract in reference/spec.md, without replacing its detailed guarantees with weaker behavior. Implement explicit bounded logical fragment reader and embedded frames sharing operation budget; no concatenation or recursive calls. Validate RFC3339 syntax and tag shapes. Duplicate comparison is explicit, bounded by the same work policy; document its quadratic worst-case cost.

#### Scenario: Observable contract 9

- **WHEN** the corresponding acceptance cases are exercised against the reference implementation
- **THEN** the following behavior SHALL hold: A16/A17: wrong content for tags 0/1/2/3/4/5/24 fails only selected semantic checks; unknown tags survive. Fragmented tag-24 errors map to physical outer offsets; EOF excludes outer break. Empty embedded data points after outer header. Nested embedded scalars consume depth. Differently chunked equal text keys are duplicates; nontext keys fail text policy.

### Requirement: Codecs value bridge, contexts and diagnostic entry hook

The library SHALL implement the codecs value bridge, contexts and diagnostic entry hook contract in reference/spec.md, without replacing its detailed guarantees with weaker behavior. Patch the codecs public operation boundary in an isolated dependency checkout, with a reference patch and exact base pin. Implement counting/writing passes through the existing value_codec contract. Keep output allocation separate from DOM context; wrappers forward entry exactly once.

#### Scenario: Observable contract 10

- **WHEN** the corresponding acceptance cases are exercised against the reference implementation
- **THEN** the following behavior SHALL hold: Custom value traits encode/decode through codecs only. Standalone encoded_size preserves collector; every public conversion clears it once before even short output/token rejection. Native failures preserve custom-traits path capacity. Nested adapters work in either order. Unsupported directions are constrained at compile time.

### Requirement: Strict Boost.JSON adapter

The library SHALL implement the strict boost.json adapter contract in reference/spec.md, without replacing its detailed guarantees with weaker behavior. Materialize directly from events with fixed traversal frames and caller storage_ptr. Publish only a complete validated root. Encode directly from JSON values without serialization intermediates, preserving signed zero where representable.

#### Scenario: Observable contract 11

- **WHEN** the corresponding acceptance cases are exercised against the reference implementation
- **THEN** the following behavior SHALL hold: A15: supported nested values roundtrip, nontext and duplicate keys fail, bytes/simple/undefined/unmapped tags fail without coercion. Empty/root object/array mismatches are explicit. Custom memory_resource receives all DOM allocations. Deterministic sorting uses explicit workspace/context.

### Requirement: Exact document adapter and explicit dates

The library SHALL implement the exact document adapter and explicit dates contract in reference/spec.md, without replacing its detailed guarantees with weaker behavior. Use public document construction/handle APIs and configured numeric traits. No intermediate double for decimals. Explicit owned capacity/external backing, no silent allocator fallback. Validate exact year/date range and unsupported leap seconds.

#### Scenario: Observable contract 12

- **WHEN** the corresponding acceptance cases are exercised against the reference implementation
- **THEN** the following behavior SHALL hold: A15: bytes remain native, decimal128 values beyond double precision retain exact coefficient/exponent, tag-4 bignums range-check, external insufficient capacity publishes no document. Date defaults reject; enabled tag0 preserves milliseconds, tag1 accepts only exact binary seconds and rejects fractional loss.

### Requirement: Pinned corpus, robustness and cross-target acceptance

The library SHALL implement the pinned corpus, robustness and cross-target acceptance contract in reference/spec.md, without replacing its detailed guarantees with weaker behavior. Pin CBOR WG and QCBOR sources with notices under external test source layout. Generate typed expected values independently and never edit generated fixtures. Provide deterministic local tests and fuzz entry points; no external CBOR runtime dependency.

#### Scenario: Observable contract 13

- **WHEN** the corresponding acceptance cases are exercised against the reference implementation
- **THEN** the following behavior SHALL hold: A01-A18, all proper prefixes of complete fixtures, mutation generators, raw float edges, independent parser/cursor/views/DOM agreement, no allocation on core errors and maximum depth. Test native sanitizers, native/wasm32 and exceptions on/off; report only measured lanes.

### Requirement: Examples, documentation, lint and final review

The library SHALL implement the examples, documentation, lint and final review contract in reference/spec.md, without replacing its detailed guarantees with weaker behavior. Document allocation, complexity, lifetimes, profile narrowing, error stages, mapping and build recipes. Run reviewer after all tasks, reproduce and fix important findings, retain honest portability evidence. No push/merge or manual changelog edits.

#### Scenario: Observable contract 14

- **WHEN** the corresponding acceptance cases are exercised against the reference implementation
- **THEN** the following behavior SHALL hold: Examples build and output matches captured expected files. Every public header compiles alone with and without exceptions. OpenSpec strict validation, proposal index checks, lint and full tests pass. Fresh reviewer assesses all contracts and ownership/workspace edge cases.

### Requirement: A01 Deferred scalar truncation

The implementation SHALL satisfy this reviewed acceptance contract:

Given input 83 01 02 18, views::read succeeds and recognizes the root array.
Iteration yields uint 1, uint 2, then unexpected_eof with offset 4 and
item_offset 3. The next increment reaches end. Repeated dereference of the
error returns the same diagnostic.

#### Scenario: Deferred scalar truncation

- **WHEN** the inputs and operations described above are exercised
- **THEN** the observable values, failures, lifetimes and resource behavior SHALL match that contract

### Requirement: A02 Deferred nested truncation

The implementation SHALL satisfy this reviewed acceptance contract:

Given 82 81 18, the outer array can yield the first nested array header.
Walking that child discovers unexpected_eof at offset 3, item_offset 2.
Skipping the child to reach the next outer element also reports a structural
error instead of normal end. These independent traversals may report it twice.

#### Scenario: Deferred nested truncation

- **WHEN** the inputs and operations described above are exercised
- **THEN** the observable values, failures, lifetimes and resource behavior SHALL match that contract

### Requirement: A03 Accessor errors do not poison iteration

The implementation SHALL satisfy this reviewed acceptance contract:

Given a well-formed array containing a text and then an integer, as_uint64 on
the text returns type_mismatch. Advancing the original iterator still reaches
the integer.

#### Scenario: Accessor errors do not poison iteration

- **WHEN** the inputs and operations described above are exercised
- **THEN** the observable values, failures, lifetimes and resource behavior SHALL match that contract

### Requirement: A04 Framing differs from sequence traversal

The implementation SHALL satisfy this reviewed acceptance contract:

Given 01 02, views::read can expose the first root. document.validate rejects
trailing_data at offset 1. views::sequence yields both integers and normal end.
Empty input fails document read at offset 0 and is an empty sequence.

#### Scenario: Framing differs from sequence traversal

- **WHEN** the inputs and operations described above are exercised
- **THEN** the observable values, failures, lifetimes and resource behavior SHALL match that contract

### Requirement: A05 Missing map value

The implementation SHALL satisfy this reviewed acceptance contract:

An indefinite map ending after a key yields a diagnostic identifying that
entry's value position. It never yields a successful partial entry_view.

#### Scenario: Missing map value

- **WHEN** the inputs and operations described above are exercised
- **THEN** the observable values, failures, lifetimes and resource behavior SHALL match that contract

### Requirement: A06 Saved diagnostics and views

The implementation SHALL satisfy this reviewed acceptance contract:

A copied diagnostic survives source-buffer destruction and formats the same
code/location. A saved item_view survives iterator advancement while its input
remains alive. Tests do not access a view after destroying its input.

#### Scenario: Saved diagnostics and views

- **WHEN** the inputs and operations described above are exercised
- **THEN** the observable values, failures, lifetimes and resource behavior SHALL match that contract

### Requirement: A07 Early termination remains partial

The implementation SHALL satisfy this reviewed acceptance contract:

Stopping after a valid first element of a malformed container does not claim
the container is valid. Explicit validation discovers the later fault.

#### Scenario: Early termination remains partial

- **WHEN** the inputs and operations described above are exercised
- **THEN** the observable values, failures, lifetimes and resource behavior SHALL match that contract

### Requirement: A08 Key preservation and algorithms

The implementation SHALL satisfy this reviewed acceptance contract:

Map traversal preserves text, positive/negative integer, byte-string and
composite keys and duplicate entries. No lookup member is required.
Indexed search examples use standard algorithms and the correct comparator.
A nontext key is rejected by a strict JSON adapter, not by core traversal.

#### Scenario: Key preservation and algorithms

- **WHEN** the inputs and operations described above are exercised
- **THEN** the observable values, failures, lifetimes and resource behavior SHALL match that contract

### Requirement: A09 Strings and chunks

The implementation SHALL satisfy this reviewed acceptance contract:

Test definite, indefinite, empty and empty-chunk strings. Mixed chunk kinds,
nested indefinite chunks and missing breaks fail. A UTF-8 scalar split across
transport writes succeeds; the same scalar split across encoded text chunks
fails UTF-8 validation. contiguous never performs an implicit join.

#### Scenario: Strings and chunks

- **WHEN** the inputs and operations described above are exercised
- **THEN** the observable values, failures, lifetimes and resource behavior SHALL match that contract

### Requirement: A10 Bounds and allocation

The implementation SHALL satisfy this reviewed acceptance contract:

Depth/tag counts at the configured limit succeed; exceeding it fails.
Huge advertised lengths/counts do not overflow, allocate proportionally or
read beyond input. All default no-allocation paths remain allocation-free,
including errors and path truncation.

#### Scenario: Bounds and allocation

- **WHEN** the inputs and operations described above are exercised
- **THEN** the observable values, failures, lifetimes and resource behavior SHALL match that contract

### Requirement: A11 Index contracts

The implementation SHALL satisfy this reviewed acceptance contract:

Index construction either yields a usable checked view or reports failure.
Exhausted workspace performs no heap fallback. Indexed iterator concept tests,
independent-copy tests and measured operation bounds support advertised
semantics. Reusing workspace is documented as invalidating indexed views.

#### Scenario: Index contracts

- **WHEN** the inputs and operations described above are exercised
- **THEN** the observable values, failures, lifetimes and resource behavior SHALL match that contract

### Requirement: A12 Encoder state

The implementation SHALL satisfy this reviewed acceptance contract:

Trigger a first failure, then attempt multiple writes and finish. Output does
not change after the first failure and the same diagnostic is returned.
Reset with a fresh sink clears the failure and byte count.
Unclosed maps, odd pair counts, unfinished tags and count mismatches fail.

#### Scenario: Encoder state

- **WHEN** the inputs and operations described above are exercised
- **THEN** the observable values, failures, lifetimes and resource behavior SHALL match that contract

### Requirement: A13 Numeric exactness

The implementation SHALL satisfy this reviewed acceptance contract:

Cover every integer width boundary, UINT64_MAX, INT64_MIN and -2^64.
Cover all 65,536 binary16 bit patterns through the raw-bit path, selected
binary32/64 edge patterns, signed zeros, infinities, quiet/signaling NaNs and
payload preservation. Typed conversions check range without undefined casts.
Profile normalization has separate expected bytes.

#### Scenario: Numeric exactness

- **WHEN** the inputs and operations described above are exercised
- **THEN** the observable values, failures, lifetimes and resource behavior SHALL match that contract

### Requirement: A14 Parser chunk boundaries

The implementation SHALL satisfy this reviewed acceptance contract:

For each bounded fixture, feed every two-part split, byte-at-a-time input and
selected multipart splits. Semantic events and final diagnostic offsets agree
with the unsplit run, allowing only transport-part events to differ.
Incomplete chunks produce need_input until finish declares EOF.
stop/resume neither duplicates nor loses an event.

#### Scenario: Parser chunk boundaries

- **WHEN** the inputs and operations described above are exercised
- **THEN** the observable values, failures, lifetimes and resource behavior SHALL match that contract

### Requirement: A15 DOM and codecs

The implementation SHALL satisfy this reviewed acceptance contract:

Roundtrip supported Boost.JSON and document values without intermediate JSON.
Exercise all unsupported mappings, duplicate keys, decimal precision, external
document capacity and custom storage. Diagnostic collection is cleared on
success and on early failed operations, and receives native diagnostics before
error-code reduction. Adapter composition order does not change semantics.

#### Scenario: DOM and codecs

- **WHEN** the inputs and operations described above are exercised
- **THEN** the observable values, failures, lifetimes and resource behavior SHALL match that contract

### Requirement: A16 Profile and semantic layers

The implementation SHALL satisfy this reviewed acceptance contract:

A structurally valid nonpreferred encoding is accepted generally and rejected
by a selected deterministic validator. Unknown tags survive views. Invalid
known-tag content fails only the corresponding semantic validation/conversion.
Profile key order is tested independently of decoded textual/numeric order.

#### Scenario: Profile and semantic layers

- **WHEN** the inputs and operations described above are exercised
- **THEN** the observable values, failures, lifetimes and resource behavior SHALL match that contract

### Requirement: A17 Embedded offsets and semantic depth

The implementation SHALL satisfy this reviewed acceptance contract:

Tag-24 payloads in definite and indefinite byte strings report physical offsets
in the original message, including a fault split across outer chunks.
Embedded EOF excludes an outer break. Nested embedded scalar chains consume
depth even without container nesting. Empty embedded input fails at the
defined outer content position. Parsing requires no concatenation allocation.

#### Scenario: Embedded offsets and semantic depth

- **WHEN** the inputs and operations described above are exercised
- **THEN** the observable values, failures, lifetimes and resource behavior SHALL match that contract

### Requirement: A18 Cross-surface agreement

The implementation SHALL satisfy this reviewed acceptance contract:

For complete valid inputs, parser events, cursor events, view traversal and
materialization agree on the applicable model. For errors, fully exercising
each surface agrees on error family and defined source location, allowing
documented timing differences between lazy and eager operations.

#### Scenario: Cross-surface agreement

- **WHEN** the inputs and operations described above are exercised
- **THEN** the observable values, failures, lifetimes and resource behavior SHALL match that contract
