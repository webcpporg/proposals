## 1. Recognizer and readers

- [x] 1.1 One resumable recognizer with bounds before content, fragments and an explicit stack (test grammar, streaming).
- [x] 1.2 Push parser with named callbacks, size callbacks, sticky errors, fail and reset; reset notifies a handler with on_reset (test streaming).
- [x] 1.3 Cursor with single and sequence framing, skip and sticky failures; wire_cursor for Wire (test cursor).
- [x] 1.4 Views over PMR and caller storage with exact intervals and lifetime refusals (test views, negative tests).

## 2. Writers

- [x] 2.1 Validating push encoder over seekable sinks; forward-only sinks refused at compile time (test encoder).
- [x] 2.2 Pull encoder with a checked sizing plan and the serializer on wire::basic_serializer (test serializer).

## 3. Wire binding

- [x] 3.1 Binding, structural writer, typed parsing through the parser, projection and serialize; parser_for reusable after any failure; compile-time exclusions (tests mapping, concepts, negative tests).
- [x] 3.2 Event writer with integer(negative, argument, subtype), adapters::forward and lossless copies of canonical input through adapters::forward and plain wire::forward (test bridge).
- [x] 3.3 Typed properties over random values with recorded seeds (tests property, differential).
- [x] 3.4 Optional Codecs adapter and target `//codecs` (test codecs).

## 4. Conformance and quality

- [x] 4.1 Own fixtures for every rule (test grammar); the MongoDB corpus committed with its licence and provenance in test/external/bson-corpus and read on every lane (test corpus).
- [x] 4.2 Fuzz entries with deterministic smoke runs, encoder misuse included (fuzz_smoke, fuzz_encoder_smoke).
- [x] 4.3 Examples with transcripts, guide and reference pages, README, AGENTS and changelog.
- [x] 4.4 Native release benchmarks on Apple Clang (bench).
- [x] 4.5 Lanes: Apple Clang, GCC 14 on Linux, WASIp2, WASIp3 and Emscripten, both exception modes.
- [x] 4.6 Lane: Clang 18 on Linux, both exception modes (passes since Wire fixed the compiler crash).
- [ ] 4.7 Lanes: MSVC, Chrome and Firefox.
- [ ] 4.8 Cross-format conformance suite with the other Wire formats (owned by the Wire lead).
- [ ] 4.9 Owner rulings on the open questions O2 to O6 (Wire resolved O1).
- [x] 4.10 The lint: clang-format, clang-tidy with and without exceptions and the pattern rules report nothing in this library's files (see status).
