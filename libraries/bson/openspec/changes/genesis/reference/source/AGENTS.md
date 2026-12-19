# Working on bson

Read the superproject's [AGENTS.md](../../AGENTS.md) and [CODING-GUIDELINES.md](../../CODING-GUIDELINES.md). This is an own, header-only C++23 implementation of BSON 1.1 on WebCPP Wire, not a port or a backend wrapper.

- Keep one recognizer, `detail/machine.hpp`: the parser, the cursor and the view index step it; never add a second parser.
- Keep readers free of encoders, the serializer and adapters, and the core free of Boost.JSON and Codecs (see `meta/include-boundaries.json`).
- Never recurse over document nesting, allocate from a declared length, or read past a declared boundary.
- Keep format rules and policies apart: MongoDB server limits are opt-in values of `limits`.
- Never commit MongoDB corpus data: it is CC BY-NC-SA and only an optional oracle read through `WEBCPP_BSON_CORPUS`.
- Preserve field order, repeated names, raw double and decimal128 bits, and every binary subtype.
