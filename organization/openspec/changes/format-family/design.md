## Context

Six format libraries follow the organization's convention: namespace `webcpp::<name>`, header
`<webcpp/<name>.hpp>`, target `/webcpp/<name>//<name>`. The formats share the Wire library for
schema, ordering, mapping, events and incremental output. A grouped spelling was requested with
two settings: the family name (`grammars` for this run) and the spelling of the Universal Binary
JSON entry. A first run used `ubson`, read as UBJSON Draft 12 (not BSON, not BJData); the owner
then chose `ubjson` (2026-12-19).

## Goals and non-goals

Goals: one optional grouped spelling, one owner per symbol, independent includes and targets,
reversibility. Non-goals: moving any library, renaming any published package, creating
repositories, aliases for old names, an umbrella header that imports every format.

## Decisions

### D1. Single owner, aliases only

Each format keeps its namespace, headers, macros, error category and target. The family header
declares `namespace <entry> = ::webcpp::<library>;`. An alias adds no entity, so ODR, ADL and
template specializations are those of the owner. Rejected: moving the formats into
`webcpp::grammars::<name>` (breaks the published `webcpp::cbor`, its macros and targets, and
makes every library a subnamespace of a library without a repository); using-declarations of
individual names (two spellings per name, the option the owner rejected in Codecs decision 31).

### D2. A family library, not per-format extension headers

The lint and the build accept public headers only under `include/webcpp/<name>/`. A header
`<webcpp/grammars/bencode.hpp>` shipped by the bencode library would violate that rule and would
make six repositories write into one include directory. A small family library owns the
directory instead, with one target per entry. Rejected: per-format extension headers (layout
rule, shared ownership of a directory); a family header in Wire (would make Wire name concrete
formats).

### D3. No umbrella

`<webcpp/grammars.hpp>` includes only the family's configuration, the recorded departure of
codecs' convenience header. Including one format never imports another; tests check every
other format's configuration guard.

### D4. Generated and reversible

`reference/tools/family.py --family <name> --ub-entry <spelling> <dir>` writes the tree and its
tests. Choosing `formats` instead of `grammars` is a regeneration; the switch from `ubson` to
`ubjson` was one. Removing the family removes one library and changes no format.

## Naming comparison

| Candidate | Discovery and completion | ADL and specializations | B2, MrDocs, install | Compatibility | Assessment |
|---|---|---|---|---|---|
| `webcpp::bencode` | Good, the convention | Native | One target and page per library | Complete | The owner of every symbol |
| `webcpp::formats::bencode` | Groups the formats | Through the owner only | Family target per entry | Keeps the owners | Best family name: the API is more than a grammar; the lexical precedent rejected `formats` as a library name, not as a family |
| `webcpp::grammars::bencode` | Groups the formats | Through the owner only | Family target per entry | Keeps the owners | Narrower than the exported API (views, writers, mapping); selected for this run |
| `webcpp::wire::formats::bencode` | Long | Blurs the dependency direction | Wire would name formats | Risky | Rejected |

## Risks

An alias can be reopened by mistake; the compiler rejects it and the documentation says to use
qualified specializations. Diagnostics and the reference show the owner's spelling. Two spellings
of the same entity exist by design; the owner may prefer documentation-only grouping.

## Migration and rollback

Nothing migrates. Rollback deletes the family library.

## Open questions

- O1. Does the owner want a grouped C++ spelling, or documentation-only grouping?
- O2. Which family name: `formats` (recommended) or `grammars`?
- O3. Resolved by the owner on 2026-12-19: the Universal Binary JSON entry is spelled `ubjson`,
  the format's name.
