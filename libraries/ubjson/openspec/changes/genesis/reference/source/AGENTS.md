# Working on ubjson

Read the superproject's [AGENTS.md](../../AGENTS.md) and [CODING-GUIDELINES.md](../../CODING-GUIDELINES.md). This is an own, header-only C++23 implementation of Universal Binary JSON Draft 12, not a port or a backend wrapper.

- One token recognizer: `detail/machine.hpp`. The parser, the cursor and the index builder step it; never add a second grammar.
- Outcomes never depend on fragmentation: the same input split anywhere gives the same events, error, offset and consumed count. `test/streaming.cpp` checks every split.
- Budgets count logical values, never payload bytes: optimized arrays of Z, T and F have no payload. Check limits before advancing or allocating.
- Optimized fixed-size scalar arrays have one index slot; their elements are addressed arithmetically. Every other slot covers at least one input byte.
- Keep BJData and Draft 8 markers out of the grammar.
- The encoder refuses misuse without repairing it and writes nothing for a refused call.
