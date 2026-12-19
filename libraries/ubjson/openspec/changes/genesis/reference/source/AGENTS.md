# Working on ubjson

Read the superproject's [AGENTS.md](../../AGENTS.md) and [CODING-GUIDELINES.md](../../CODING-GUIDELINES.md). This is an own, header-only C++23 implementation of Universal Binary JSON Draft 12, not a port or a backend wrapper.

- One token recognizer: `detail/machine.hpp`. The parser, the cursor, the index builder and typed parsing step it; never add a second grammar.
- Outcomes never depend on fragmentation: the same input split anywhere gives the parser the same complete events (string, key and number fragments concatenated), error, offset and consumed count, and typed parsing the same value or error and offset. `test/streaming.cpp` and `test/mapping.cpp` check every split.
- Budgets count logical values, never payload bytes: optimized arrays of Z, T and F have no payload. Check limits before advancing or allocating.
- Optimized fixed-size scalar arrays have one index slot; their elements are addressed arithmetically. Every other slot covers at least one input byte.
- Keep BJData and Draft 8 markers out of the grammar.
- The encoder refuses misuse without repairing it and writes nothing for a refused call. Lend only caller payload to a borrowing sink; copy transient text.
- The Wire mapping lives in `adapters/`; parse_into, the cursor with the typed reader and view projection must accept the same inputs and convert to the same values.
- Keep core headers free of Codecs: only `codecs.hpp` includes it (`meta/include-boundaries.json`).
