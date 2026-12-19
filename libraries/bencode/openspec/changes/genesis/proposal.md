## Why

> **Migration input.** The [unified Data Formats proposal](../../../../data_formats/openspec/changes/genesis/proposal.md)
> now owns this component. This record preserves the standalone prototype, its
> original API and its qualification history. New consumers use
> `webcpp::data_formats::bencode` and the optional Codecs adapter.

Torrent identity depends on the exact bytes of the encoded `info` field. A consumer
may only need that field, a navigable document or a stream of application records.
Requiring an editable tree for these tasks adds storage and a second set of container
and allocator contracts. A typed publisher also needs reproducible output.

## What Changes

- Share Bencode syntax across event callbacks and immutable views. Keep
  `basic_parser<Handler>`, `parser_for<T>` and `parse_into`. Remove the owning
  `parser`, `stream_parser` and `release()` model from the proposed API.
- Read caller-owned bytes, allocate the navigation index with a caller-selected
  standard memory resource and support explicit fixed storage. Preserve exact
  signed decimal text directly on `views::value_view`. Check the wire kind,
  borrow the spelling with `get_integer()` and request conversion only when needed.
- Convert application types automatically in both directions. The first release
  supports nested Boost.Describe records, member-specific wire names, sequences
  and unique maps with binary string keys. Use the same schema for incremental
  input, indexed projection, canonical output and Codecs. See the
  [compiled manifest example](reference/source/example/mapping.cpp).
  Applications may still consume events directly.
- Expose canonical push and pull writers and a typed optional Codecs format.
  Ask maintainers to review the narrow naming choice in [D9](design.md#d9-complete-operations).

## Capabilities

### New Capabilities

- `bencode` specifies grammar, source preservation, application-owned destinations,
  conversion, diagnostics and canonical output with explicit budgets.

### Modified Capabilities

None. The optional Codecs adapter uses its existing public extension point.

## Impact

- **Kind:** own. BSL-1.0, Copyright (c) 2026 WebCpp.org.
- **Implementation:** [current reference implementation](reference/source/).
  The [original owning reference](reference/baseline/source/) remains available for
  regression comparisons. The intended repository is webcpporg/bencode.
- **Status:** proposed. This local revision awaits review. See
  [status and qualification limits](reference/STATUS.md).
- **Dependencies:** C++23, Boost 1.93 or newer, WebCPP Config and WebCPP Wire
  (schema, ordering, traversal and projection, see D10). Numeric access
  uses Boost.Charconv and Boost.System. The typed adapters use Boost.Describe,
  Boost.Mp11, Boost.Variant2 and Boost.Container. Only the optional adapter needs WebCPP Codecs.
- **Targets:** native, Emscripten, WASIp2 and WASIp3. The change neither
  registers a released submodule nor publishes a test matrix.
