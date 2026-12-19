## 1. Grammar and readers

- [x] 1.1 One resumable token machine for every Draft 12 marker, with budgets checked before advancing (tests `grammar`, `streaming`).
- [x] 1.2 Push parser, pull cursor with single and sequence framing, and the index of borrowed views (tests `streaming`, `cursor`, `views`, `allocation`).
- [x] 1.3 Every vector of the checklist, the no-op matrix and the jsoncons 1.10.0 differences pinned (test `grammar`).

## 2. Writers

- [x] 2.1 Validating push encoder with minimal markers, counted and optimized containers and the non-finite policy (tests `encoder`, `fuzz_encoder`).
- [x] 2.2 Pull serializer on the Wire engine, equal to the complete output for every buffer size (test `serializer`).

## 3. Wire mapping

- [x] 3.1 Binding, typed parsing through the parser, the cursor and view projection, with the shared file entry and manifest (test `mapping`).
- [x] 3.2 Generic events of the parser and the cursor, the event writer and the bridge (test `bridge`).
- [x] 3.3 Typed property and differential tests over deterministic random values (tests `property`, `differential`, `fuzz_smoke`).
- [x] 3.4 Optional Codecs adapter (test `codecs`).

## 4. Documentation and qualification

- [x] 4.1 Guide, mapping, errors, limits, specification status, compiled examples with transcripts and the MrDocs reference (`b2 libs/ubjson/doc`).
- [x] 4.2 Apple Clang, GCC 14 on Linux, WASIp2 and Emscripten, both exception modes (see reference/STATUS.md).
- [x] 4.3 Release benchmark on Apple Clang (bench/README.md).
- [ ] 4.4 WASIp3, MSVC, browsers and Linux benchmarks.
- [ ] 4.5 Repository creation, superproject registration, CI and lint after approval.
- [ ] 4.6 Clang 18 on Linux arm64 without the Wire change of O3: the compiler crashes on six source files (four tests, two examples).
