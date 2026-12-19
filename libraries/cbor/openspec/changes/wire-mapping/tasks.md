## 1. Binding and conversions

- [ ] 1.1 Binding, push writer and exact leaves. the headers compile alone with the Wire target.
- [ ] 1.2 Verify Codecs diagnostics, limits, context policy and the absence of a local conversion verb.
- [ ] 1.3 Lazy projection with tags, floats, chunked and malformed keys, closed records.

## 2. Events and output

- [ ] 2.1 Shared event translation, push handler with exact stop and resume, cursor.
- [ ] 2.2 Event writer for `wire::forward`. pull serializer at buffer sizes 1, 2, 3, 7, 4096.
- [ ] 2.3 `basic_encoder::done()` and borrowing sinks.

## 3. Qualification

- [ ] 3.1 Differential and fuzz smoke tests: cursor, handler, typed parsing, projection and
  Codecs agree, failures included on well-formed input.
- [ ] 3.2 Exercise the 64 KiB stack canary on all Wasm targets.
- [ ] 3.3 Guide page, compiled example, changelog.
- [ ] 3.4 Wire conformance milestone on `codecs::encode` with `/webcpp/data_formats//cbor_codecs` (Wire tree).
- [ ] 3.5 Verify the final matrix, including Clang 18 on aarch64.

## 4. Breaking migration

- [ ] 4.1 Move definitions, nested includes, macros and B2 targets into data_formats.
- [ ] 4.2 Exercise direct decoding, allocator retention and collector entry on both CBOR lines.
- [ ] 4.3 Verify the published grammar and diagnostics and record source and ABI impacts.
