# CBOR Reference Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox syntax for tracking.

**Goal:** Implement the complete approved native webcpp::cbor API and acceptance suite.

**Architecture:** One bounded wire engine supplies lazy borrowed views, event parsing and explicit-storage encoding. Checked indexes add standard range semantics; optional codecs and DOM adapters remain outside the core dependency graph.

**Tech Stack:** C++20, Boost.System/Core, webcpp::config, B2, Python verification tools; optional codecs, Boost.JSON and document.

**Spec:** [spec.md](spec.md), approved by the owner on 2026-12-06.

## Global Constraints

- Own header-only C++20 implementation under BSL-1.0; no external CBOR backend.
- All artifacts and comments in English, no em dash, no personal paths or credentials.
- Core includes no DOM/codecs headers; all view names in cbor::views, adapters in cbor::adapters.
- Fixed default capacities: depth 64, tags 64, diagnostic path 16. Runtime limits only tighten.
- No hidden allocation or recursive traversal; source spans are immutable and borrowed.
- All malformed-input/state/limit failures return owned diagnostics; encoder/cursor first error is sticky.
- Tests use Boost.Core lightweight_test with BDD comments and independent expectations.
- Required verification includes native/wasm32, exceptions on/off, headers alone and native sanitizers.
- Never edit generated fixtures or changelogs manually. No push/merge/publication is authorized.
- Work in the isolated checkout. Preserve unrelated source-checkout edits.

## Review Focus

1. Aliased/copied lazy views outliving temporary parents must retain no parent-state pointer (Tasks 3-5).
2. Nested maps used as deterministic keys must preserve every simultaneously live arena segment (Task 8).
3. Embedded tag-24 fragments must share work/depth limits and retain physical error locations (Task 9).
4. Callback stop on zero-byte/document-end events must neither duplicate nor lose events (Task 6).
5. Wrapper composition and early codecs errors must never leak a previous diagnostic (Task 10).

## Paths and verification

All production header paths below are relative to `reference/source/include/webcpp/cbor/`; other source paths are normalized explicitly in each task. Tests live in `reference/source/test/<name>_test.cpp`. The standalone development runner is `reference/source/tools/verify.py`: pass `--webcpp <superproject>` and the named test. B2 integration declares each test with webcpp.run and all four platform targets. The final matrix uses B2 from scratch, not a substituted mock build.

The initial runner is bootstrapped in Task 1; its purpose is compiling and executing actual C++ consumers. A missing first header is an expected initial RED only; later RED evidence must assert behavior against the real implementation.

## Dependency ledger

1 -> 2 -> 3 -> 4 -> 5; 1/2 -> 6 -> 7; 3/7 -> 8; 3/4/8 -> 9; 6/7/8 -> 10 -> 11/12; all -> 13 -> 14. Common diagnostics, traits and read limits must preserve exact types across every edge. Parser callbacks and cursor event payloads share one vocabulary. The codecs hook is a dependency patch, not a core-header dependency.


### Task 1: Library foundation and owned diagnostics

**Files:**
- Create: `source/include/webcpp/cbor/config.hpp`
- Create: `source/include/webcpp/cbor/types.hpp`
- Create: `source/include/webcpp/cbor/error.hpp`
- Create: `source/include/webcpp/cbor/diagnostic.hpp`
- Create: `source/include/webcpp/cbor/options.hpp`
- Test: `source/test/foundation_test.cpp`
- Create: `source/tools/verify.py`, library metadata/build/test scaffolding and license.

**Interfaces:**
- Consumes: webcpp::config and Boost.System's custom-error result contract.
- Produces: basic_result<T, Traits>, basic_diagnostic<Traits>, errc, read_options, encode_options.

- [ ] **Step 1: Write failing behavioral tests.**

A diagnostic copied out of a destroyed source retains code and offsets. Invalid runtime capacities fail before reading even empty input. A path of 18 components retains the first 16 and sets path_truncated. Header-only and exception-disabled consumers compile.

Expected values must be literal RFC bytes or hand-checked semantic fields, never computed by the production decoder. Each test names the regression it catches and returns after a failed prerequisite assertion.

- [ ] **Step 2: Observe RED.**

Run: `python3 source/tools/verify.py --webcpp <superproject> foundation`

Expected: nonzero for the missing behavior described above. Record the failing assertion and command in the task ledger.

- [ ] **Step 3: Implement the declared interfaces.**

Publish explicit error numbers and a Boost.System category, bounded diagnostic formatting into caller storage and ADL throwing-accessor integration. Configuration includes webcpp/config.hpp first; core dependencies exclude DOM/codecs. Exact public signatures and callback arguments are in spec.md; implementation freedom does not weaken its behavior. Add complete Doc Comments for public API and brief comments for detail symbols.

- [ ] **Step 4: Verify GREEN and regression coverage.**

Run: `python3 source/tools/verify.py --webcpp <superproject> foundation`

Expected: exit 0, every selected executable succeeds. Run the same named tests with `--no-exceptions`. Use B2 `-a libs/cbor/test//foundation` for task evidence after build integration. Broaden only for shared changes or newly discovered risks.

- [ ] **Step 5: Commit the verified deliverable.**

Stage explicit task paths and commit with subject `cbor: library foundation and owned diagnostics`, without trailers. Update tasks.md/STATUS.md only for committed work. Run task-done with the same successful verification command and retain its result in the ledger.

### Task 2: Wire headers, numeric representations and UTF-8

**Files:**
- Create: `source/include/webcpp/cbor/detail/header.hpp`
- Create: `source/include/webcpp/cbor/detail/numeric.hpp`
- Create: `source/include/webcpp/cbor/detail/utf8.hpp`
- Test: `source/test/wire_test.cpp`

**Interfaces:**
- Consumes: the earlier shared diagnostic, traits, resource-limit and wire contracts listed in the dependency ledger.
- Produces: detail::read_header<Traits>(bytes_view, size_t, read_options, traversal_state&) -> basic_result<header, Traits>; exact bit conversion helpers.

- [ ] **Step 1: Write failing behavioral tests.**

Table-driven RFC 8949 headers exercise each major type, all reserved additional-information values, every integer width boundary and truncated headers. -2^64 remains sign plus UINT64_MAX. All 65,536 binary16 patterns retain exact raw bits. UTF-8 rejects overlong forms, surrogate scalars and out-of-range values.

Expected values must be literal RFC bytes or hand-checked semantic fields, never computed by the production decoder. Each test names the regression it catches and returns after a failed prerequisite assertion.

- [ ] **Step 2: Observe RED.**

Run: `python3 source/tools/verify.py --webcpp <superproject> wire`

Expected: nonzero for the missing behavior described above. Record the failing assertion and command in the task ledger.

- [ ] **Step 3: Implement the declared interfaces.**

Use a single checked header decoder, integer-only raw float operations and incremental UTF-8 state. Never narrow wire lengths before checking SIZE_MAX; never load raw signaling NaNs for preservation. Exact public signatures and callback arguments are in spec.md; implementation freedom does not weaken its behavior. Add complete Doc Comments for public API and brief comments for detail symbols.

- [ ] **Step 4: Verify GREEN and regression coverage.**

Run: `python3 source/tools/verify.py --webcpp <superproject> wire`

Expected: exit 0, every selected executable succeeds. Run the same named tests with `--no-exceptions`. Use B2 `-a libs/cbor/test//wire` for task evidence after build integration. Broaden only for shared changes or newly discovered risks.

- [ ] **Step 5: Commit the verified deliverable.**

Stage explicit task paths and commit with subject `cbor: wire headers, numeric representations and utf-8`, without trailers. Update tasks.md/STATUS.md only for committed work. Run task-done with the same successful verification command and retain its result in the ledger.

### Task 3: Bounded structural scanner and lazy item entry

**Files:**
- Create: `source/include/webcpp/cbor/detail/scanner.hpp`
- Create: `source/include/webcpp/cbor/view.hpp`
- Create: `source/include/webcpp/cbor/validate.hpp`
- Test: `source/test/views_test.cpp`

**Interfaces:**
- Consumes: the earlier shared diagnostic, traits, resource-limit and wire contracts listed in the dependency ledger.
- Produces: views::read, views::read_item, basic_item_view<Traits>, basic_document_view<Traits>, basic_validated_item_view<Traits>.

- [ ] **Step 1: Write failing behavioral tests.**

A01, A02, A04, A07 and A10: 83010218 recognizes an array; full validation fails at offset 4/item 3. 828118 recognizes the child header but skipping fails at 3/item 2. 0102 exposes root 1 and rejects trailing data at 1. Root scalar is allowed at depth zero; containers are not.

Expected values must be literal RFC bytes or hand-checked semantic fields, never computed by the production decoder. Each test names the regression it catches and returns after a failed prerequisite assertion.

- [ ] **Step 2: Observe RED.**

Run: `python3 source/tools/verify.py --webcpp <superproject> views`

Expected: nonzero for the missing behavior described above. Record the failing assertion and command in the task ledger.

- [ ] **Step 3: Implement the declared interfaces.**

Use explicit fixed-capacity frames and one operation-local item budget. Recognize only leading tags and the root header at read. Keep structural extent separate from UTF-8/semantic validation. Descriptors retain original input, offset, inherited depth and read options, never parent-state pointers. Exact public signatures and callback arguments are in spec.md; implementation freedom does not weaken its behavior. Add complete Doc Comments for public API and brief comments for detail symbols.

- [ ] **Step 4: Verify GREEN and regression coverage.**

Run: `python3 source/tools/verify.py --webcpp <superproject> views`

Expected: exit 0, every selected executable succeeds. Run the same named tests with `--no-exceptions`. Use B2 `-a libs/cbor/test//views` for task evidence after build integration. Broaden only for shared changes or newly discovered risks.

- [ ] **Step 5: Commit the verified deliverable.**

Stage explicit task paths and commit with subject `cbor: bounded structural scanner and lazy item entry`, without trailers. Update tasks.md/STATUS.md only for committed work. Run task-done with the same successful verification command and retain its result in the ledger.

### Task 4: Error-aware container and string iteration

**Files:**
- Create: `source/include/webcpp/cbor/views/container.hpp`
- Create: `source/include/webcpp/cbor/views/string.hpp`
- Create: `source/include/webcpp/cbor/views/sequence.hpp`
- Create: `source/include/webcpp/cbor/view.hpp`
- Test: `source/test/iteration_test.cpp`

**Interfaces:**
- Consumes: the earlier shared diagnostic, traits, resource-limit and wire contracts listed in the dependency ledger.
- Produces: basic_array_view, basic_map_view, basic_entry_view, basic_sequence_view, basic_text_view, basic_byte_string_view and independent lazy iterators.

- [ ] **Step 1: Write failing behavioral tests.**

A01-A09: iteration yields values then one error then end; repeated dereference is stable; copies advance independently; missing map values identify map_value. Conversion errors do not poison traversal. Indefinite text contiguous reports non_contiguous even with one chunk. copy_to leaves output unchanged on invalid UTF-8 or short storage.

Expected values must be literal RFC bytes or hand-checked semantic fields, never computed by the production decoder. Each test names the regression it catches and returns after a failed prerequisite assertion.

- [ ] **Step 2: Observe RED.**

Run: `python3 source/tools/verify.py --webcpp <superproject> iteration`

Expected: nonzero for the missing behavior described above. Record the failing assertion and command in the task ledger.

- [ ] **Step 3: Implement the declared interfaces.**

Implement cached result dereference without advertising STL iterator categories. Structural skip errors become visible result elements. Maintain work budgets across increments. String iteration validates each encoded chunk independently; copies preflight before writing. Exact public signatures and callback arguments are in spec.md; implementation freedom does not weaken its behavior. Add complete Doc Comments for public API and brief comments for detail symbols.

- [ ] **Step 4: Verify GREEN and regression coverage.**

Run: `python3 source/tools/verify.py --webcpp <superproject> iteration`

Expected: exit 0, every selected executable succeeds. Run the same named tests with `--no-exceptions`. Use B2 `-a libs/cbor/test//iteration` for task evidence after build integration. Broaden only for shared changes or newly discovered risks.

- [ ] **Step 5: Commit the verified deliverable.**

Stage explicit task paths and commit with subject `cbor: error-aware container and string iteration`, without trailers. Update tasks.md/STATUS.md only for committed work. Run task-done with the same successful verification command and retain its result in the ledger.

### Task 5: Checked indexes and standard algorithms

**Files:**
- Create: `source/include/webcpp/cbor/views/index.hpp`
- Test: `source/test/index_test.cpp`

**Interfaces:**
- Consumes: the earlier shared diagnostic, traits, resource-limit and wire contracts listed in the dependency ledger.
- Produces: index_record, index_workspace, measure_index, indexed_array_view, indexed_map_view and forward iterators.

- [ ] **Step 1: Write failing behavioral tests.**

A08/A11: insufficient records return workspace_too_small, UTF-8 faults prevent publication, saved indexed children remain valid, std::ranges::find_if and lower_bound work on explicitly ordered fixtures. Compile assertions cover view/forward/common/borrowed/sized semantics; measured operations remain constant with large descendants.

Expected values must be literal RFC bytes or hand-checked semantic fields, never computed by the production decoder. Each test names the regression it catches and returns after a failed prerequisite assertion.

- [ ] **Step 2: Observe RED.**

Run: `python3 source/tools/verify.py --webcpp <superproject> index`

Expected: nonzero for the missing behavior described above. Record the failing assertion and command in the task ledger.

- [ ] **Step 3: Implement the declared interfaces.**

Store relative offsets, lengths and recognized header metadata in caller records. Build only after full structural/UTF-8 checks. Guard PTRDIFF_MAX and representability, preserve input/workspace lifetime constraints. Exact public signatures and callback arguments are in spec.md; implementation freedom does not weaken its behavior. Add complete Doc Comments for public API and brief comments for detail symbols.

- [ ] **Step 4: Verify GREEN and regression coverage.**

Run: `python3 source/tools/verify.py --webcpp <superproject> index`

Expected: exit 0, every selected executable succeeds. Run the same named tests with `--no-exceptions`. Use B2 `-a libs/cbor/test//index` for task evidence after build integration. Broaden only for shared changes or newly discovered risks.

- [ ] **Step 5: Commit the verified deliverable.**

Stage explicit task paths and commit with subject `cbor: checked indexes and standard algorithms`, without trailers. Update tasks.md/STATUS.md only for committed work. Run task-done with the same successful verification command and retain its result in the ledger.

### Task 6: Incremental event parser and cursor

**Files:**
- Create: `source/include/webcpp/cbor/events.hpp`
- Create: `source/include/webcpp/cbor/parser.hpp`
- Create: `source/include/webcpp/cbor/cursor.hpp`
- Create: `source/include/webcpp/cbor/adapters/handler.hpp`
- Test: `source/test/parser_test.cpp`

**Interfaces:**
- Consumes: the earlier shared diagnostic, traits, resource-limit and wire contracts listed in the dependency ledger.
- Produces: event_view, basic_parser<Handler,Traits>, basic_cursor<Traits>, adapters::event_handler.

- [ ] **Step 1: Write failing behavioral tests.**

A14/A18: each split of short scalar/container/string/tag fixtures and byte-at-a-time feeding has the same nontransport events and error offsets. Stop at every event, including document_end; resume never repeats an event. finish while stopped yields sticky invalid_state; incomplete finish yields EOF. Single cursor rejects trailing data; sequence cursor accepts empty input.

Expected values must be literal RFC bytes or hand-checked semantic fields, never computed by the production decoder. Each test names the regression it catches and returns after a failed prerequisite assertion.

- [ ] **Step 2: Observe RED.**

Run: `python3 source/tools/verify.py --webcpp <superproject> parser`

Expected: nonzero for the missing behavior described above. Record the failing assertion and command in the task ledger.

- [ ] **Step 3: Implement the declared interfaces.**

Implement bounded partial-header and UTF-8 state plus explicit frames. Dispatch all 24 required callbacks by value-owned Handler. Commit state before callbacks so stop means accepted event. Drain zero-byte events before need_input. Cursor wraps the same event engine and preserves first error. Exact public signatures and callback arguments are in spec.md; implementation freedom does not weaken its behavior. Add complete Doc Comments for public API and brief comments for detail symbols.

- [ ] **Step 4: Verify GREEN and regression coverage.**

Run: `python3 source/tools/verify.py --webcpp <superproject> parser`

Expected: exit 0, every selected executable succeeds. Run the same named tests with `--no-exceptions`. Use B2 `-a libs/cbor/test//parser` for task evidence after build integration. Broaden only for shared changes or newly discovered risks.

- [ ] **Step 5: Commit the verified deliverable.**

Stage explicit task paths and commit with subject `cbor: incremental event parser and cursor`, without trailers. Update tasks.md/STATUS.md only for committed work. Run task-done with the same successful verification command and retain its result in the ledger.

### Task 7: Span/counting sinks and streaming encoder

**Files:**
- Create: `source/include/webcpp/cbor/sink.hpp`
- Create: `source/include/webcpp/cbor/encoder.hpp`
- Test: `source/test/encoder_test.cpp`

**Interfaces:**
- Consumes: the earlier shared diagnostic, traits, resource-limit and wire contracts listed in the dependency ledger.
- Produces: span_sink, counting_sink, basic_encoder<Sink,Traits>, bytes_encoder and streaming string methods.

- [ ] **Step 1: Write failing behavioral tests.**

A12/A13: sticky output_too_small prevents every subsequent write; reset rebinds output and clears accounting. Container counts, dangling tags, mismatched closes and writes after finish fail. Definite streaming text permits UTF-8 split across parts; indefinite chunk boundaries do not. General raw float output preserves every binary16 pattern.

Expected values must be literal RFC bytes or hand-checked semantic fields, never computed by the production decoder. Each test names the regression it catches and returns after a failed prerequisite assertion.

- [ ] **Step 2: Observe RED.**

Run: `python3 source/tools/verify.py --webcpp <superproject> encoder`

Expected: nonzero for the missing behavior described above. Record the failing assertion and command in the task ledger.

- [ ] **Step 3: Implement the declared interfaces.**

Use fixed frames for containers/strings, counted root completion and checked sink writes. Share header and numeric rules with decoding; never infer successful truncation. Sink errors preserve original error_code. Exact public signatures and callback arguments are in spec.md; implementation freedom does not weaken its behavior. Add complete Doc Comments for public API and brief comments for detail symbols.

- [ ] **Step 4: Verify GREEN and regression coverage.**

Run: `python3 source/tools/verify.py --webcpp <superproject> encoder`

Expected: exit 0, every selected executable succeeds. Run the same named tests with `--no-exceptions`. Use B2 `-a libs/cbor/test//encoder` for task evidence after build integration. Broaden only for shared changes or newly discovered risks.

- [ ] **Step 5: Commit the verified deliverable.**

Stage explicit task paths and commit with subject `cbor: span/counting sinks and streaming encoder`, without trailers. Update tasks.md/STATUS.md only for committed work. Run task-done with the same successful verification command and retain its result in the ledger.

### Task 8: Deterministic profiles and key workspace

**Files:**
- Create: `source/include/webcpp/cbor/detail/profile.hpp`
- Create: `source/include/webcpp/cbor/encoder.hpp`
- Create: `source/include/webcpp/cbor/validate.hpp`
- Test: `source/test/profiles_test.cpp`

**Interfaces:**
- Consumes: the earlier shared diagnostic, traits, resource-limit and wire contracts listed in the dependency ledger.
- Produces: RFC core and length-first profile normalization, ordering checks and workspace accounting.

- [ ] **Step 1: Write failing behavioral tests.**

A13/A16: 64-bit 1.5 becomes f93e00, -0 remains f98000, NaNs become f97e00, integral floats stay float. General accepts nonpreferred integers; profiles reject them. Nested composite map keys need simultaneous arena storage; exhaustion is sticky. Core byte order and length-first order differ on selected keys.

Expected values must be literal RFC bytes or hand-checked semantic fields, never computed by the production decoder. Each test names the regression it catches and returns after a failed prerequisite assertion.

- [ ] **Step 2: Observe RED.**

Run: `python3 source/tools/verify.py --webcpp <superproject> profiles`

Expected: nonzero for the missing behavior described above. Record the failing assertion and command in the task ledger.

- [ ] **Step 3: Implement the declared interfaces.**

Normalize floats exactly with bit arithmetic. Low-level maps verify ordered encoded keys without sorting. Retain previous/current key encodings in caller arena across nested maps, reclaim at frame boundaries. Validation shares the profile comparison rules. Exact public signatures and callback arguments are in spec.md; implementation freedom does not weaken its behavior. Add complete Doc Comments for public API and brief comments for detail symbols.

- [ ] **Step 4: Verify GREEN and regression coverage.**

Run: `python3 source/tools/verify.py --webcpp <superproject> profiles`

Expected: exit 0, every selected executable succeeds. Run the same named tests with `--no-exceptions`. Use B2 `-a libs/cbor/test//profiles` for task evidence after build integration. Broaden only for shared changes or newly discovered risks.

- [ ] **Step 5: Commit the verified deliverable.**

Stage explicit task paths and commit with subject `cbor: deterministic profiles and key workspace`, without trailers. Update tasks.md/STATUS.md only for committed work. Run task-done with the same successful verification command and retain its result in the ledger.

### Task 9: Known tags, duplicate policies and embedded CBOR

**Files:**
- Create: `source/include/webcpp/cbor/views/semantic.hpp`
- Create: `source/include/webcpp/cbor/detail/fragment_reader.hpp`
- Create: `source/include/webcpp/cbor/validate.hpp`
- Test: `source/test/semantics_test.cpp`

**Interfaces:**
- Consumes: the earlier shared diagnostic, traits, resource-limit and wire contracts listed in the dependency ledger.
- Produces: known-tag validation, exact bignum/decimal component views, text and encoded key-equivalence checks.

- [ ] **Step 1: Write failing behavioral tests.**

A16/A17: wrong content for tags 0/1/2/3/4/5/24 fails only selected semantic checks; unknown tags survive. Fragmented tag-24 errors map to physical outer offsets; EOF excludes outer break. Empty embedded data points after outer header. Nested embedded scalars consume depth. Differently chunked equal text keys are duplicates; nontext keys fail text policy.

Expected values must be literal RFC bytes or hand-checked semantic fields, never computed by the production decoder. Each test names the regression it catches and returns after a failed prerequisite assertion.

- [ ] **Step 2: Observe RED.**

Run: `python3 source/tools/verify.py --webcpp <superproject> semantics`

Expected: nonzero for the missing behavior described above. Record the failing assertion and command in the task ledger.

- [ ] **Step 3: Implement the declared interfaces.**

Implement explicit bounded logical fragment reader and embedded frames sharing operation budget; no concatenation or recursive calls. Validate RFC3339 syntax and tag shapes. Duplicate comparison is explicit, bounded by the same work policy; document its quadratic worst-case cost. Exact public signatures and callback arguments are in spec.md; implementation freedom does not weaken its behavior. Add complete Doc Comments for public API and brief comments for detail symbols.

- [ ] **Step 4: Verify GREEN and regression coverage.**

Run: `python3 source/tools/verify.py --webcpp <superproject> semantics`

Expected: exit 0, every selected executable succeeds. Run the same named tests with `--no-exceptions`. Use B2 `-a libs/cbor/test//semantics` for task evidence after build integration. Broaden only for shared changes or newly discovered risks.

- [ ] **Step 5: Commit the verified deliverable.**

Stage explicit task paths and commit with subject `cbor: known tags, duplicate policies and embedded cbor`, without trailers. Update tasks.md/STATUS.md only for committed work. Run task-done with the same successful verification command and retain its result in the ledger.

### Task 10: Codecs value bridge, contexts and diagnostic entry hook

**Files:**
- Create: `source/include/webcpp/cbor/value_traits.hpp`
- Create: `source/include/webcpp/cbor/codecs.hpp`
- Create: `source/include/webcpp/cbor/adapters/context.hpp`
- Create: `source/include/webcpp/cbor/adapters/diagnostics.hpp`
- Test: `source/test/codecs_test.cpp`

**Interfaces:**
- Consumes: the earlier shared diagnostic, traits, resource-limit and wire contracts listed in the dependency ledger.
- Produces: basic_format<Context,Traits>, value_traits<T>, codecs::value_codec specializations, adapters::with_context/with_diagnostics; codecs operation-entry hook patch.

- [ ] **Step 1: Write failing behavioral tests.**

Custom value traits encode/decode through codecs only. Standalone encoded_size preserves collector; every public conversion clears it once before even short output/token rejection. Native failures preserve custom-traits path capacity. Nested adapters work in either order. Unsupported directions are constrained at compile time.

Expected values must be literal RFC bytes or hand-checked semantic fields, never computed by the production decoder. Each test names the regression it catches and returns after a failed prerequisite assertion.

- [ ] **Step 2: Observe RED.**

Run: `python3 source/tools/verify.py --webcpp <superproject> codecs`

Expected: nonzero for the missing behavior described above. Record the failing assertion and command in the task ledger.

- [ ] **Step 3: Implement the declared interfaces.**

Patch the codecs public operation boundary in an isolated dependency checkout, with a reference patch and exact base pin. Implement counting/writing passes through the existing value_codec contract. Keep output allocation separate from DOM context; wrappers forward entry exactly once. Exact public signatures and callback arguments are in spec.md; implementation freedom does not weaken its behavior. Add complete Doc Comments for public API and brief comments for detail symbols.

- [ ] **Step 4: Verify GREEN and regression coverage.**

Run: `python3 source/tools/verify.py --webcpp <superproject> codecs`

Expected: exit 0, every selected executable succeeds. Run the same named tests with `--no-exceptions`. Use B2 `-a libs/cbor/test//codecs` for task evidence after build integration. Broaden only for shared changes or newly discovered risks.

- [ ] **Step 5: Commit the verified deliverable.**

Stage explicit task paths and commit with subject `cbor: codecs value bridge, contexts and diagnostic entry hook`, without trailers. Update tasks.md/STATUS.md only for committed work. Run task-done with the same successful verification command and retain its result in the ledger.

### Task 11: Strict Boost.JSON adapter

**Files:**
- Create: `source/include/webcpp/cbor/adapters/boost_json.hpp`
- Test: `source/test/boost_json_test.cpp`

**Interfaces:**
- Consumes: the earlier shared diagnostic, traits, resource-limit and wire contracts listed in the dependency ledger.
- Produces: value_traits<boost::json::value/object/array>, boost_json_context with explicit storage_ptr.

- [ ] **Step 1: Write failing behavioral tests.**

A15: supported nested values roundtrip, nontext and duplicate keys fail, bytes/simple/undefined/unmapped tags fail without coercion. Empty/root object/array mismatches are explicit. Custom memory_resource receives all DOM allocations. Deterministic sorting uses explicit workspace/context.

Expected values must be literal RFC bytes or hand-checked semantic fields, never computed by the production decoder. Each test names the regression it catches and returns after a failed prerequisite assertion.

- [ ] **Step 2: Observe RED.**

Run: `python3 source/tools/verify.py --webcpp <superproject> boost_json`

Expected: nonzero for the missing behavior described above. Record the failing assertion and command in the task ledger.

- [ ] **Step 3: Implement the declared interfaces.**

Materialize directly from events with fixed traversal frames and caller storage_ptr. Publish only a complete validated root. Encode directly from JSON values without serialization intermediates, preserving signed zero where representable. Exact public signatures and callback arguments are in spec.md; implementation freedom does not weaken its behavior. Add complete Doc Comments for public API and brief comments for detail symbols.

- [ ] **Step 4: Verify GREEN and regression coverage.**

Run: `python3 source/tools/verify.py --webcpp <superproject> boost_json`

Expected: exit 0, every selected executable succeeds. Run the same named tests with `--no-exceptions`. Use B2 `-a libs/cbor/test//boost_json` for task evidence after build integration. Broaden only for shared changes or newly discovered risks.

- [ ] **Step 5: Commit the verified deliverable.**

Stage explicit task paths and commit with subject `cbor: strict boost.json adapter`, without trailers. Update tasks.md/STATUS.md only for committed work. Run task-done with the same successful verification command and retain its result in the ledger.

### Task 12: Exact document adapter and explicit dates

**Files:**
- Create: `source/include/webcpp/cbor/adapters/document.hpp`
- Test: `source/test/document_test.cpp`

**Interfaces:**
- Consumes: the earlier shared diagnostic, traits, resource-limit and wire contracts listed in the dependency ledger.
- Produces: document_context<Traits,Storage>, owned/external document mappings and readable-handle encoding.

- [ ] **Step 1: Write failing behavioral tests.**

A15: bytes remain native, decimal128 values beyond double precision retain exact coefficient/exponent, tag-4 bignums range-check, external insufficient capacity publishes no document. Date defaults reject; enabled tag0 preserves milliseconds, tag1 accepts only exact binary seconds and rejects fractional loss.

Expected values must be literal RFC bytes or hand-checked semantic fields, never computed by the production decoder. Each test names the regression it catches and returns after a failed prerequisite assertion.

- [ ] **Step 2: Observe RED.**

Run: `python3 source/tools/verify.py --webcpp <superproject> document`

Expected: nonzero for the missing behavior described above. Record the failing assertion and command in the task ledger.

- [ ] **Step 3: Implement the declared interfaces.**

Use public document construction/handle APIs and configured numeric traits. No intermediate double for decimals. Explicit owned capacity/external backing, no silent allocator fallback. Validate exact year/date range and unsupported leap seconds. Exact public signatures and callback arguments are in spec.md; implementation freedom does not weaken its behavior. Add complete Doc Comments for public API and brief comments for detail symbols.

- [ ] **Step 4: Verify GREEN and regression coverage.**

Run: `python3 source/tools/verify.py --webcpp <superproject> document`

Expected: exit 0, every selected executable succeeds. Run the same named tests with `--no-exceptions`. Use B2 `-a libs/cbor/test//document` for task evidence after build integration. Broaden only for shared changes or newly discovered risks.

- [ ] **Step 5: Commit the verified deliverable.**

Stage explicit task paths and commit with subject `cbor: exact document adapter and explicit dates`, without trailers. Update tasks.md/STATUS.md only for committed work. Run task-done with the same successful verification command and retain its result in the ledger.

### Task 13: Pinned corpus, robustness and cross-target acceptance

**Files:**
- Create: `source/include/webcpp/cbor/../../../research/corpus-manifest.json`
- Create: `source/include/webcpp/cbor/../test/corpus_test.cpp`
- Create: `source/include/webcpp/cbor/../test/allocation_test.cpp`
- Create: `source/include/webcpp/cbor/../test/fuzz.cpp`
- Create: `source/include/webcpp/cbor/../tools/verify.py`
- Test: `source/test/acceptance_test.cpp`

**Interfaces:**
- Consumes: the earlier shared diagnostic, traits, resource-limit and wire contracts listed in the dependency ledger.
- Produces: offline independent typed fixtures, reproducible corpus import and full acceptance runner.

- [ ] **Step 1: Write failing behavioral tests.**

A01-A18, all proper prefixes of complete fixtures, mutation generators, raw float edges, independent parser/cursor/views/DOM agreement, no allocation on core errors and maximum depth. Test native sanitizers, native/wasm32 and exceptions on/off; report only measured lanes.

Expected values must be literal RFC bytes or hand-checked semantic fields, never computed by the production decoder. Each test names the regression it catches and returns after a failed prerequisite assertion.

- [ ] **Step 2: Observe RED.**

Run: `python3 source/tools/verify.py --webcpp <superproject> acceptance`

Expected: nonzero for the missing behavior described above. Record the failing assertion and command in the task ledger.

- [ ] **Step 3: Implement the declared interfaces.**

Pin CBOR WG and QCBOR sources with notices under external test source layout. Generate typed expected values independently and never edit generated fixtures. Provide deterministic local tests and fuzz entry points; no external CBOR runtime dependency. Exact public signatures and callback arguments are in spec.md; implementation freedom does not weaken its behavior. Add complete Doc Comments for public API and brief comments for detail symbols.

- [ ] **Step 4: Verify GREEN and regression coverage.**

Run: `python3 source/tools/verify.py --webcpp <superproject> acceptance`

Expected: exit 0, every selected executable succeeds. Run the same named tests with `--no-exceptions`. Use B2 `-a libs/cbor/test//acceptance` for task evidence after build integration. Broaden only for shared changes or newly discovered risks.

- [ ] **Step 5: Commit the verified deliverable.**

Stage explicit task paths and commit with subject `cbor: pinned corpus, robustness and cross-target acceptance`, without trailers. Update tasks.md/STATUS.md only for committed work. Run task-done with the same successful verification command and retain its result in the ledger.

### Task 14: Examples, documentation, lint and final review

**Files:**
- Create: `source/include/webcpp/cbor/../example/inspect.cpp`
- Create: `source/include/webcpp/cbor/../example/events.cpp`
- Create: `source/include/webcpp/cbor/../example/codecs.cpp`
- Create: `source/include/webcpp/cbor/../doc/cbor.adoc`
- Create: `source/include/webcpp/cbor/../doc/Jamfile`
- Create: `source/include/webcpp/cbor/../README.md`
- Create: `source/include/webcpp/cbor/../meta/libraries.json`
- Test: `source/test/all_test.cpp`

**Interfaces:**
- Consumes: the earlier shared diagnostic, traits, resource-limit and wire contracts listed in the dependency ledger.
- Produces: complete reference source tree, public API reference, reproducible status and reviewed implementation.

- [ ] **Step 1: Write failing behavioral tests.**

Examples build and output matches captured expected files. Every public header compiles alone with and without exceptions. OpenSpec strict validation, proposal index checks, lint and full tests pass. Fresh reviewer assesses all contracts and ownership/workspace edge cases.

Expected values must be literal RFC bytes or hand-checked semantic fields, never computed by the production decoder. Each test names the regression it catches and returns after a failed prerequisite assertion.

- [ ] **Step 2: Observe RED.**

Run: `python3 source/tools/verify.py --webcpp <superproject> all`

Expected: nonzero for the missing behavior described above. Record the failing assertion and command in the task ledger.

- [ ] **Step 3: Implement the declared interfaces.**

Document allocation, complexity, lifetimes, profile narrowing, error stages, mapping and build recipes. Run reviewer after all tasks, reproduce and fix important findings, retain honest portability evidence. No push/merge or manual changelog edits. Exact public signatures and callback arguments are in spec.md; implementation freedom does not weaken its behavior. Add complete Doc Comments for public API and brief comments for detail symbols.

- [ ] **Step 4: Verify GREEN and regression coverage.**

Run: `python3 source/tools/verify.py --webcpp <superproject> all`

Expected: exit 0, every selected executable succeeds. Run the same named tests with `--no-exceptions`. Use B2 `-a libs/cbor/test//all` for task evidence after build integration. Broaden only for shared changes or newly discovered risks.

- [ ] **Step 5: Commit the verified deliverable.**

Stage explicit task paths and commit with subject `cbor: examples, documentation, lint and final review`, without trailers. Update tasks.md/STATUS.md only for committed work. Run task-done with the same successful verification command and retain its result in the ledger.
