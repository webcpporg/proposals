## Why

WebCPP's Bencode reference already maps described application records to its format through
views, direct events, canonical output and Codecs. CBOR maps the same kind of data with a
different, hand-written traversal. Four more formats are requested: MessagePack, BSON, Universal
Binary JSON and CSV. Without a shared layer each format would repeat field discovery, renaming,
collision checks, key ordering, destination checks, output traversal, projection, cursors and
pull serializers, and each repetition would drift. Applications would describe a type once per
format.

## What Changes

- Add `webcpp::wire`, a header-only library with no concrete format. It discovers the public
  members of Boost.Describe records once, resolves each key with a fixed precedence (format
  override, shared `wire::field_name`, identifier), rejects collisions after renaming, and
  precomputes every supported key order so a run-time profile selects a permutation.
- Share checked destination operations (clear a root collection, insert entries, report refused
  insertions), a resumable output traversal that submits one writer operation per step, and a
  projection from any format's views driven by a small binding.
- Share a small generic event that projects each format's native events, a cursor contract with
  priming, lifetime and sticky failure rules, a pump that treats a voluntary stop as a consumed
  event, a typed reader that fills an application destination directly from events, a pull
  serializer that holds one encoder operation at a time, byte sinks and a loss-checked bridge
  from events to an encoder.
- Keep every grammar native: token recognition, framing, lengths, escaping, canonical rules,
  native views, native events and exact error categories stay in each format component.

## Capabilities

### New Capabilities

- `wire` specifies the shared schema, ordering, destination, traversal, projection, event,
  cursor, typed input, serializer, sink and bridge contracts.

### Modified Capabilities

None in this root. The Data Formats genesis adopts Wire for six components. The CBOR change
covers the migration of its published API and the Codecs change specifies direct decoding.

## Impact

- **Kind:** own. BSL-1.0, Copyright (c) 2026 WebCpp.org.
- **Implementation:** [reference implementation](reference/source/). The target repository is
  [webcpporg/wire](https://github.com/webcpporg/wire).
- **Status:** draft. Local reference with tests on native, WASIp2 and Emscripten. See
  [status](reference/STATUS.md).
- **Dependencies:** C++23, Boost 1.93 or newer (Describe, Mp11, Variant2, Container, System,
  Charconv through `/webcpp//boost_charconv`) and WebCPP Config. No format, no DOM, no JSON
  storage, no transport, no runtime.
- **Targets:** native, Emscripten, WASIp2 and WASIp3.
