## 1. Grammar and readers

- [x] 1.1 One resumable recognizer: every marker and width, `c1`, timestamps, budgets from heads (plan Task 1).
- [x] 1.2 Push parser, cursor and views over the recognizer, with agreement on acceptance, events and offsets (plan Task 1).

## 2. Encoder and timestamps

- [x] 2.1 Validating encoder: counts, misuse, sticky failures, minimal and requested widths, compatibility mode, UTF-8 check (plan Task 2).
- [x] 2.2 Deterministic profile as a library policy (plan Task 2).
- [x] 2.3 Timestamp layouts, checked nanoseconds, floor semantics and time point conversions (plan Task 2).

## 3. Wire mapping

- [x] 3.1 Binding, structural writer, parse_into, parser_for, projection and typed reader with closed records, exact numbers and text policy (plan Task 3).
- [x] 3.2 Pull serializer, serialize, the event writer for wire::forward and the optional Codecs format (plan Task 3).
- [x] 3.3 Shared file_entry and manifest fixtures, Boost.Container and Boost.MultiIndex destinations, property tests (plan Task 3).

## 4. Qualification and publication

- [x] 4.1 Examples with transcripts, guide, mapping, conformance pages and MrDocs reference built locally (plan Task 4).
- [x] 4.2 Lanes: Apple Clang, GCC 14 on Linux, WASIp2 and Emscripten, both exception modes (plan Task 4).
- [ ] 4.3 Clang 18 on Linux, blocked by a Wire crash (design O8); it passes with the one-line Wire change (plan Task 4).
- [ ] 4.4 Lanes not run: WASIp3, MSVC, browsers; the CI lint with the pinned wasi-sdk tools (plan Task 4).
- [ ] 4.5 Owner review of D1 to D15 and O1 to O8, Wire changes for O1 to O3 and O8, repository creation and CI (plan Task 5).
