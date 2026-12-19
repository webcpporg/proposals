# Working on message_pack

Read the superproject's [AGENTS.md](../../AGENTS.md) and [CODING-GUIDELINES.md](../../CODING-GUIDELINES.md). This is an own, header-only C++23 implementation of the MessagePack specification at msgpack/msgpack commit 8aa09e2, built on webcpp::wire.

- Keep one recognizer: the parser, the cursor and the view index all step `detail/machine.hpp`; never add a second grammar.
- Keep native events, views and the encoder able to express every legal value, raw str bytes, non-minimal widths and any key type included; diagnose the destination, never the input.
- Check every count and length from the head with overflow-safe arithmetic before allocating or advancing; never scan a payload.
- Keep core headers free of Codecs, documents, transports and other formats; `meta/include-boundaries.json` lists them.
- Preserve exact float bits and signed extension types; the deterministic profile is a library policy, not the specification.
