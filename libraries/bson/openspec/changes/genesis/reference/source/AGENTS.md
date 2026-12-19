# Working on bson

Read the superproject's [AGENTS.md](../../AGENTS.md) and [CODING-GUIDELINES.md](../../CODING-GUIDELINES.md). This is an own, header-only C++23 implementation of BSON 1.1 on WebCPP Wire, not a port or a backend wrapper.

- Keep one recognizer, `detail/machine.hpp`: the parser, the cursor and the view index step it; never add a second parser.
- Keep readers free of encoders, the serializer and adapters, and the core free of Boost.JSON and Codecs (see `meta/include-boundaries.json`).
- Never recurse over document nesting, allocate from a declared length, or read past a declared boundary.
- Keep format rules and policies apart: MongoDB server limits are opt-in values of `limits`.
- Keep the MongoDB corpus in `test/external/bson-corpus` byte for byte as imported (CC BY-NC-SA 3.0 US, owner's decision of 2026-12-19): update it only by importing a newer upstream commit whole and recording it in its README; never copy its data into other files.
- Preserve field order, repeated names, raw double and decimal128 bits, and every binary subtype.
