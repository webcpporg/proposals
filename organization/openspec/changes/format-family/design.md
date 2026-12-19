## Context

Six format libraries follow the organization's convention: namespace `webcpp::<name>`, header
`<webcpp/<name>.hpp>`, target `/webcpp/<name>//<name>`. The formats share the Wire library for
schema, ordering, mapping, events and incremental output. A grouped spelling was requested with
two settings: the family name and the spelling of the Universal Binary
JSON entry. A first run used `grammars` and `ubson` (read as UBJSON Draft 12, not BSON, not
BJData); on 2026-12-19 the owner chose the family `data_formats` and the entry `ubjson`.

## Goals and non-goals

Goals: one optional grouped spelling, one owner per symbol, independent includes and targets,
reversibility. Non-goals: moving any library, renaming any published package, creating
repositories, aliases for old names, an umbrella header that imports every format.

## Decisions

### D1. Single owner, aliases only

Each format keeps its namespace, headers, macros, error category and target. The family header
declares `namespace <entry> = ::webcpp::<library>;`. An alias adds no entity, so ODR, ADL and
template specializations are those of the owner. Rejected: moving the formats into
`webcpp::data_formats::<name>` (breaks the published `webcpp::cbor`, its macros and targets, and
makes every library a subnamespace of a library without a repository); using-declarations of
individual names (two spellings per name, the option the owner rejected in Codecs decision 31).

### D2. A family library, not per-format extension headers

The lint and the build accept public headers only under `include/webcpp/<name>/`. A header
`<webcpp/data_formats/bencode.hpp>` shipped by the bencode library would violate that rule and would
make six repositories write into one include directory. A small family library owns the
directory instead, with one target per entry. Rejected: per-format extension headers (layout
rule, shared ownership of a directory); a family header in Wire (would make Wire name concrete
formats).

### D3. No umbrella

`<webcpp/data_formats.hpp>` includes only the family's configuration, the recorded departure of
codecs' convenience header. Including one format never imports another; tests check every
other format's configuration guard.

### D4. Generated and reversible

`reference/tools/family.py --family <name> --ub-entry <spelling> <dir>` writes the tree and its
tests. The switches from `grammars` to `data_formats` and from `ubson` to `ubjson` were both
regenerations. Removing the family removes one library and changes no format.

## Naming comparison

| Candidate | Discovery and completion | ADL and specializations | B2, MrDocs, install | Compatibility | Assessment |
|---|---|---|---|---|---|
| `webcpp::bencode` | Good, the convention | Native | One target and page per library | Complete | The owner of every symbol |
| `webcpp::formats::bencode` | Groups the formats | Through the owner only | Family target per entry | Keeps the owners | Reads as std::format (the lexical precedent) and names codec format objects elsewhere |
| `webcpp::grammars::bencode` | Groups the formats | Through the owner only | Family target per entry | Keeps the owners | Narrower than the exported API; collides with lexical's and Boost.URL's grammar vocabulary |
| `webcpp::data_formats::bencode` | Groups the formats | Through the owner only | Family target per entry | Keeps the owners | Chosen by the owner |
| `webcpp::wire::formats::bencode` | Long | Blurs the dependency direction | Wire would name formats | Risky | Rejected |

## Risks

An alias can be reopened by mistake; the compiler rejects it and the documentation says to use
qualified specializations. Diagnostics and the reference show the owner's spelling. Two spellings
of the same entity exist by design; the owner may prefer documentation-only grouping.

## Migration and rollback

Nothing migrates. Rollback deletes the family library.

## Open questions

- O1. Resolved by the owner on 2026-12-19: a grouped C++ spelling is wanted.
- O2. Resolved by the owner on 2026-12-19: the family is `data_formats`. It is the term the
  standards and Serde use for these representations (RFC 8949 calls CBOR "a data format"), it
  covers reading, navigation, writing and mapping rather than recognition alone, and it collides
  with no WebCPP, Boost or standard name: `grammar` is already lexical's and Boost.URL's parsing
  vocabulary, and `formats` reads as std::format and names the codec format objects of codecs,
  crypto and hash.
- O3. Resolved by the owner on 2026-12-19: the Universal Binary JSON entry is spelled `ubjson`,
  the format's name.
