## Why

WebCPP gains six data format libraries that share the Wire mapping library: bencode, cbor,
message_pack, bson, ubjson and csv. Users asked for one grouped spelling, for example
`webcpp::grammars::bencode`, so that the formats are easy to discover together. The current
rules forbid it: the top-level namespace and include root belong to libraries with a repository
of their own, a library does not re-export names, and moved or old names leave no alias. A
grouped spelling therefore needs an explicit organization decision.

## What Changes

- Allow one family library whose only content is namespace aliases, one per format library,
  each in its own header `<webcpp/<family>/<entry>.hpp>` that includes only that format.
- Keep every symbol's single owner: `webcpp::<library>`. Specializations, argument-dependent
  lookup, diagnostics, the API reference and the b2 targets name the owner.
- Give the family one b2 target per entry, so a program that uses one format links only that
  format. The family's convenience header includes no format, as codecs' does.
- Generate the family from a table, so a different family name or entry spelling is a
  regeneration, not an edit. The local reference uses the family `grammars`, pending the owner's
  decision, and the entry `ubjson` for Universal Binary JSON, as the owner decided on 2026-12-19.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `organization` gains the rule for a format family facade of namespace aliases.

## Impact

- **Kind:** organization. BSL-1.0, Copyright (c) 2026 WebCpp.org.
- **Implementation:** [reversible facade generator and generated tree](reference/source/), with
  tests of alias identity, specialization through the alias in two translation units, header
  isolation and the refusal to reopen an alias.
- **Status:** draft. Local only; the owner decides the family name and whether a family exists.
- **Dependencies:** one entry per format library; none on Wire.
