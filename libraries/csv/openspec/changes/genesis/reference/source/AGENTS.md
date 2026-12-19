# Working on csv

Read the superproject's [AGENTS.md](../../AGENTS.md) and [CODING-GUIDELINES.md](../../CODING-GUIDELINES.md). This is an own, header-only C++23 implementation of RFC 4180 with explicit dialects, not a port or a backend wrapper.

- Keep one recognizer, `detail/machine.hpp`: every reader steps it, and any split of the input gives the same events and the same failure at the same offset.
- Keep every dialect choice a field of `csv::dialect`, strict by default; never sniff, trim, type or rewrite a field.
- Keep the recognizer, the parser, the cursor and the views free of writers and adapters, and the core free of Codecs; `meta/include-boundaries.json` lists the boundaries.
- Present tables to Wire as rows of text: columns are never keys outside the typed mapping of described records.
- Report shared Wire conditions through `adapters::detail::wire_binding::error` so the documented `csv::errc` codes stay.
- Test every split point and truncation of the fixtures, and run both exception modes.
