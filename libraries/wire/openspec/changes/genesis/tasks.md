## 1. Schema and ordering

- [x] 1.1 Name precedence, collisions, permutations and lookup (test schema).
- [x] 1.2 Bencode and CBOR write the renamed record in their correct orders (conformance milestone).

## 2. Destinations, traversal and projection

- [x] 2.1 Checked commits and insertions with the binding's error domain.
- [x] 2.2 One-operation output traversal; Bencode's suite unchanged.
- [x] 2.3 Projection from strict Bencode views and lazy CBOR views.

## 3. Events and streaming

- [x] 3.1 Event, cursor contract, pump with stop, resume and skip (test events).
- [x] 3.2 Typed input at every fragment split, closed records, overflow.
- [x] 3.3 Pull serializer engine with one-byte reads and reuse; bridge loss checks.

## 4. Formats and qualification

- [x] 4.1 Six formats through the conformance suite.
- [ ] 4.2 Lanes: Apple Clang, GCC 14 and Clang 18 on Linux, Emscripten, WASIp2, WASIp3, MSVC,
  browsers; both exception modes. The core tests and examples pass on every lane but MSVC and
  the browsers, which are pending.
- [x] 4.3 Guide, reference and examples: the documentation build passes.
- [ ] 4.4 Benchmarks.
