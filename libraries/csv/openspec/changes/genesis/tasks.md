## 1. Recognizer and readers

- [x] 1.1 Dialect, limits, errors and the resumable recognizer (test grammar).
- [x] 1.2 Push parser at every split and truncation, pause and failures (test streaming).
- [x] 1.3 Pull cursor and the Wire cursor (test cursor).
- [x] 1.4 Borrowed views with memory resources and caller storage (test views).

## 2. Writers

- [x] 2.1 Validating encoder with exact quoting and budgets (test encoder).
- [x] 2.2 Pull serializer on wire::basic_serializer and serialize (test serializer).
- [x] 2.3 Event writer and lossless forwarding (test bridge).

## 3. Wire binding and typed tables

- [x] 3.1 Binding, shapes, columns by name and by position, leaves (test mapping).
- [x] 3.2 parse_into, project, Codecs agree on every fixture (tests mapping, codecs).
- [x] 3.3 Differential and property tests with a recorded seed (test differential).
- [x] 3.4 Media type and RFC 7111 helpers (test interop).

## 4. Qualification

- [x] 4.1 Apple Clang, GCC 14 and Clang 18 on Linux, WASIp2, WASIp3 and Emscripten; both
  exception modes; examples with transcripts.
- [x] 4.2 Guide, examples and release measurements on Apple Clang.
- [x] 4.3 Fixes of the independent review with regression tests; every lane, a sanitizer lane
  and a libFuzzer session run again.
- [ ] 4.4 MSVC and browser lanes; the MrDocs reference.
- [ ] 4.5 Owner decisions O1 to O8.
