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
- [x] 3.4 Check bounded output groups without writing or counting their bytes.

## 4. Formats and qualification

- [x] 4.1 Six formats through the conformance suite.
- [x] 4.2 Qualify the final Wire and unified component revisions on all lanes in both modes.
- [x] 4.3 Regenerate the strict reference and check the guide and compiled examples.
- [ ] 4.4 Benchmarks.
- [ ] 4.5 Repeat the release checks after any further source changes.
