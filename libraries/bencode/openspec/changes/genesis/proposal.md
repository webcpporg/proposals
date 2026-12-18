## Why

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
- Use one description of a record for incremental input, projection from an
  existing subtree and canonical output. Permit custom event handlers independently.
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
- **Dependencies:** C++23, Boost 1.93 or newer and WebCPP Config. Numeric access
  uses Boost.Charconv and Boost.System. Only the optional adapter needs WebCPP Codecs.
- **Targets:** native, Emscripten, WASIp2 and WASIp3. The change neither
  registers a released submodule nor publishes a test matrix.
